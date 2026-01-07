/*
 * SPDX-FileCopyrightText: Copyright (c) 2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#define NOMINMAX
#include "cuda_encoder.h"
#include <mtjpeg2k.h>
#include <mtjpeg2k_version.h>
#include <cmath>
#include <cstring>
#include <future>
#include <iostream>
#include <nvtx3/nvtx3.hpp>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "error_handling.h"
#include "log.h"
#include "mtimgcodec.h"
#include "mtimgcodec_type_utils.h"
#include "imgproc/device_buffer.h"
#include "imgproc/pinned_buffer.h"

using mtimgcodec::PinnedBuffer;

namespace mtjpeg2k {

struct EncoderImpl
{
    EncoderImpl(
        const char* id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options);
    ~EncoderImpl();

    static mtimgcodecStatus_t static_destroy(mtimgcodecEncoder_t encoder);

    mtimgcodecProcessingStatus_t canEncode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image,
        const mtimgcodecEncodeParams_t* params, int thread_idx);
    static mtimgcodecProcessingStatus_t static_can_encode(mtimgcodecEncoder_t encoder, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecImageDesc_t* image, const mtimgcodecEncodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(encoder);
            auto handle = reinterpret_cast<EncoderImpl*>(encoder);
            return handle->canEncode(code_stream, image, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_PROCESSING_STATUS_FAIL;
        }
    }

    mtimgcodecStatus_t encode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image,
        const mtimgcodecEncodeParams_t* params, int thread_idx);
    static mtimgcodecStatus_t static_encode_sample(mtimgcodecEncoder_t encoder, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecImageDesc_t* image, const mtimgcodecEncodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(encoder);
            auto handle = reinterpret_cast<EncoderImpl*>(encoder);
            return handle->encode(code_stream, image, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
    }

    const char* plugin_id_;
    mtjpeg2kEncoder_t handle_;
    const mtimgcodecFrameworkDesc_t* framework_;

    mtimgcodecDeviceAllocator_t* device_allocator_;
    mtimgcodecPinnedAllocator_t* pinned_allocator_;
    int device_id_;

    struct PerThreadResources
    {
        const mtimgcodecFrameworkDesc_t* framework_;
        const char* plugin_id_;
        mtjpeg2kEncoder_t handle_;
        const mtimgcodecExecutionParams_t* exec_params_;

        PinnedBuffer pinned_buffer_;
        musaEvent_t event_;
        mtjpeg2kEncodeState_t state_;

        PerThreadResources(const mtimgcodecFrameworkDesc_t* framework, const char* plugin_id, mtjpeg2kEncoder_t handle,
            const mtimgcodecExecutionParams_t* exec_params)
            : framework_(framework)
            , plugin_id_(plugin_id)
            , handle_(handle)
            , exec_params_(exec_params)
            , pinned_buffer_(exec_params_)
        {
            XM_CHECK_CUDA(musaEventCreate(&event_));
            XM_CHECK_MTJPEG2K(mtjpeg2kEncodeStateCreate(handle_, &state_));
        }

        ~PerThreadResources() {
            if (state_) {
                XM_MTJPEG2K_LOG_DESTROY(mtjpeg2kEncodeStateDestroy(state_));
            }
            if (event_) {
                XM_CUDA_LOG_DESTROY(musaEventDestroy(event_));
            }
        }
    };

    struct Sample
    {
        mtimgcodecCodeStreamDesc_t* code_stream;
        mtimgcodecImageDesc_t* image;
        const mtimgcodecEncodeParams_t* params;
    };

    std::vector<PerThreadResources> per_thread_;
    std::vector<Sample> samples_;

    const mtimgcodecExecutionParams_t* exec_params_;
    std::string options_;
};

MtJpeg2kEncoderPlugin::MtJpeg2kEncoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : encoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_ENCODER_DESC, sizeof(mtimgcodecEncoderDesc_t), NULL, this, plugin_id_, "jpeg2k",
          MTIMGCODEC_BACKEND_KIND_GPU_ONLY, static_create, EncoderImpl::static_destroy, EncoderImpl::static_can_encode,
          EncoderImpl::static_encode_sample}
    , framework_(framework)
{
}

mtimgcodecEncoderDesc_t* MtJpeg2kEncoderPlugin::getEncoderDesc()
{
    return &encoder_desc_;
}

mtimgcodecProcessingStatus_t EncoderImpl::canEncode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image,
    const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg2k_can_encode");
        XM_CHECK_NULL(status);
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        mtimgcodecImageInfo_t out_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        code_stream->getImageInfo(code_stream->instance, &out_image_info);

        if (strcmp(out_image_info.codec_name, "jpeg2k") != 0) {
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }

        mtimgcodecJpeg2kEncodeParams_t* j2k_encode_params = static_cast<mtimgcodecJpeg2kEncodeParams_t*>(params->struct_next);
        while (j2k_encode_params && j2k_encode_params->struct_type != MTIMGCODEC_STRUCTURE_TYPE_JPEG2K_ENCODE_PARAMS)
            j2k_encode_params = static_cast<mtimgcodecJpeg2kEncodeParams_t*>(j2k_encode_params->struct_next);
        if (j2k_encode_params) {
            if ((j2k_encode_params->code_block_w != 32 || j2k_encode_params->code_block_h != 32) &&
                (j2k_encode_params->code_block_w != 64 || j2k_encode_params->code_block_h != 64)) {
                status = MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED;
                MTIMGCODEC_LOG_WARNING(framework_, plugin_id_,
                    "Unsupported block size: " << j2k_encode_params->code_block_w << "x" << j2k_encode_params->code_block_h
                                               << "(Valid values: 32, 64)");
            }
            if (j2k_encode_params->num_resolutions > MTJPEG2K_MAXRES) {
                MTIMGCODEC_LOG_WARNING(framework_, plugin_id_,
                    "Unsupported number of resolutions: " << j2k_encode_params->num_resolutions << " (max = " << MTJPEG2K_MAXRES << ") ");
                status = MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED;
            }
        }

        static const std::set<mtimgcodecColorSpec_t> supported_color_space{
            MTIMGCODEC_COLORSPEC_UNKNOWN, MTIMGCODEC_COLORSPEC_SRGB, MTIMGCODEC_COLORSPEC_GRAY, MTIMGCODEC_COLORSPEC_SYCC};
        if (supported_color_space.find(image_info.color_spec) == supported_color_space.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
        }
        static const std::set<mtimgcodecChromaSubsampling_t> supported_css{
            MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_GRAY};
        if (supported_css.find(image_info.chroma_subsampling) == supported_css.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }
        if (out_image_info.chroma_subsampling != image_info.chroma_subsampling) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }

        static const std::set<mtimgcodecSampleFormat_t> supported_sample_format{
            MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_Y,
            MTIMGCODEC_SAMPLEFORMAT_P_YUV,
        };
        if (supported_sample_format.find(image_info.sample_format) == supported_sample_format.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
        }

        if (image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_Y) {
            if ((image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_GRAY) ||
                (out_image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_GRAY)) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
            }
            if (image_info.color_spec != MTIMGCODEC_COLORSPEC_GRAY) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
                status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
            }
        }

        static const std::set<mtimgcodecSampleDataType_t> supported_sample_type{
            MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16};
        for (uint32_t p = 0; p < image_info.num_planes; ++p) {
            auto sample_type = image_info.plane_info[p].sample_type;
            if (supported_sample_type.find(sample_type) == supported_sample_type.end()) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            }
        }
    } catch (const MtJpeg2kException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if mtjpeg2k can encode - " << e.info());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
    return status;
}

EncoderImpl::EncoderImpl(
    const char* id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : plugin_id_(id)
    , framework_(framework)
    , exec_params_(exec_params)
    , options_(options)
{
    XM_CHECK_MTJPEG2K(mtjpeg2kEncoderCreateSimple(&handle_));

    auto executor = exec_params->executor;
    int num_threads = executor->getNumThreads(executor->instance);

    per_thread_.reserve(num_threads);
    while (per_thread_.size() < static_cast<size_t>(num_threads)) {
        per_thread_.emplace_back(framework_, plugin_id_, handle_, exec_params_);
    }
}

mtimgcodecStatus_t MtJpeg2kEncoderPlugin::create(
    mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg2k_create_encoder");
        XM_CHECK_NULL(encoder);
        XM_CHECK_NULL(exec_params);
        if (exec_params->device_id == MTIMGCODEC_DEVICE_CPU_ONLY)
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;

        *encoder = reinterpret_cast<mtimgcodecEncoder_t>(new EncoderImpl(plugin_id_, framework_, exec_params, options));
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpeg2kException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtjpeg2k encoder - " << e.info());
        return e.mtimgcodecStatus();
    }
}

mtimgcodecStatus_t MtJpeg2kEncoderPlugin::static_create(
    void* instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    auto handle = reinterpret_cast<MtJpeg2kEncoderPlugin*>(instance);
    return handle->create(encoder, exec_params, options);
}

EncoderImpl::~EncoderImpl()
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg2k_destroy_encoder");
        per_thread_.clear();
        if (handle_)
            XM_CHECK_MTJPEG2K(mtjpeg2kEncoderDestroy(handle_));
    } catch (const MtJpeg2kException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not properly destroy mtjpeg2k decoder - " << e.info());
    }
}

mtimgcodecStatus_t EncoderImpl::static_destroy(mtimgcodecEncoder_t encoder)
{
    try {
        XM_CHECK_NULL(encoder);
        auto handle = reinterpret_cast<EncoderImpl*>(encoder);
        delete handle;
    } catch (const MtJpeg2kException& e) {
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

static void fill_encode_config(
    mtjpeg2kEncodeConfig_t* encode_config, const mtimgcodecEncodeParams_t* params, uint32_t height, uint32_t width)
{
    mtimgcodecJpeg2kEncodeParams_t* j2k_encode_params = static_cast<mtimgcodecJpeg2kEncodeParams_t*>(params->struct_next);
    while (j2k_encode_params && j2k_encode_params->struct_type != MTIMGCODEC_STRUCTURE_TYPE_JPEG2K_ENCODE_PARAMS)
        j2k_encode_params = static_cast<mtimgcodecJpeg2kEncodeParams_t*>(j2k_encode_params->struct_next);
    if (j2k_encode_params) {
        encode_config->stream_type = static_cast<mtjpeg2kBitstreamType>(j2k_encode_params->stream_type);
        encode_config->code_block_w = j2k_encode_params->code_block_w;
        encode_config->code_block_h = j2k_encode_params->code_block_h;
        encode_config->irreversible = j2k_encode_params->irreversible;
        encode_config->prog_order = static_cast<mtjpeg2kProgOrder>(j2k_encode_params->prog_order);
        encode_config->num_resolutions = j2k_encode_params->num_resolutions;
    }
    uint32_t max_num_resolutions = static_cast<uint32_t>(log2(static_cast<float>(std::min(height, width)))) + 1;
    encode_config->num_resolutions = std::min(encode_config->num_resolutions, max_num_resolutions);
}

static mtjpeg2kColorSpace_t mtimgcodec_to_mtjpeg2k_color_spec(mtimgcodecColorSpec_t mtimgcodec_color_spec)
{
    switch (mtimgcodec_color_spec) {
    case MTIMGCODEC_COLORSPEC_UNKNOWN:
        return MTJPEG2K_COLORSPACE_UNKNOWN;
    case MTIMGCODEC_COLORSPEC_SRGB:
        return MTJPEG2K_COLORSPACE_SRGB;
    case MTIMGCODEC_COLORSPEC_GRAY:
        return MTJPEG2K_COLORSPACE_GRAY;
    case MTIMGCODEC_COLORSPEC_SYCC:
        return MTJPEG2K_COLORSPACE_SYCC;
    case MTIMGCODEC_COLORSPEC_CMYK:
        return MTJPEG2K_COLORSPACE_NOT_SUPPORTED;
    case MTIMGCODEC_COLORSPEC_YCCK:
        return MTJPEG2K_COLORSPACE_NOT_SUPPORTED;
    case MTIMGCODEC_COLORSPEC_UNSUPPORTED:
        return MTJPEG2K_COLORSPACE_NOT_SUPPORTED;
    default:
        return MTJPEG2K_COLORSPACE_UNKNOWN;
    }
}

static mtjpeg2kImageType_t to_mtjpeg2k_sample_type(mtimgcodecSampleDataType_t sample_type)
{
    switch (sample_type) {
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8:
        return MTJPEG2K_UINT8;
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT16:
        return MTJPEG2K_INT16;
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16:
        return MTJPEG2K_UINT16;
    default:
        throw MtJpeg2kException::FromMtJpeg2kError(MTJPEG2K_STATUS_INVALID_PARAMETER, "data type check");
    }
}

mtimgcodecStatus_t EncoderImpl::encode(const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecImageDesc_t* image, const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    auto& t = per_thread_[thread_idx];
    auto state_handle = t.state_;

    try {
        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return ret;
        }

        unsigned char* device_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

        mtjpeg2kEncodeParams_t encode_params_;
        XM_CHECK_MTJPEG2K(mtjpeg2kEncodeParamsCreate(&encode_params_));
        std::unique_ptr<std::remove_pointer<mtjpeg2kEncodeParams_t>::type, decltype(&mtjpeg2kEncodeParamsDestroy)> encode_params(
            encode_params_, &mtjpeg2kEncodeParamsDestroy);

        auto sample_type = image_info.plane_info[0].sample_type;
        mtjpeg2kImageType_t mtjpeg2k_sample_type = to_mtjpeg2k_sample_type(sample_type);
        size_t num_components = std::max(image_info.num_planes, image_info.plane_info[0].num_channels);
        std::vector<mtjpeg2kImageComponentInfo_t> image_comp_info(num_components);

        uint32_t width = image_info.plane_info[0].width;
        uint32_t height = image_info.plane_info[0].height;
        std::vector<unsigned char*> encode_input(image_info.num_planes);
        std::vector<size_t> pitch_in_bytes(image_info.num_planes);
        size_t plane_start = 0;
        for (uint32_t c = 0; c < image_info.num_planes; ++c) {
            encode_input[c] = device_buffer + plane_start;
            pitch_in_bytes[c] = image_info.plane_info[c].row_stride;
            plane_start += image_info.plane_info[c].height * image_info.plane_info[c].row_stride;
        }

        uint8_t sgn = (sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_INT8 || sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_INT16);
        uint8_t precision =
            (sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16 || sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_INT16) ? 16 : 8;
        for (uint32_t c = 0; c < num_components; c++) {
            image_comp_info[c].component_width = width;
            image_comp_info[c].component_height = height;
            image_comp_info[c].precision = precision;
            image_comp_info[c].sgn = sgn;
        }

        mtimgcodecTileGeometryInfo_t tile_geometry_info{MTIMGCODEC_STRUCTURE_TYPE_TILE_GEOMETRY_INFO, sizeof(mtimgcodecTileGeometryInfo_t), 0};
        mtimgcodecImageInfo_t out_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), &tile_geometry_info};
        if (code_stream->getImageInfo(code_stream->instance, &out_image_info) != MTIMGCODEC_STATUS_SUCCESS) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Failed to get output image info from code stream");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        mtjpeg2kEncodeConfig_t encode_config;
        memset(&encode_config, 0, sizeof(encode_config));
        if (num_components == 1)
            encode_config.color_space = MTJPEG2K_COLORSPACE_GRAY;
        else
            encode_config.color_space = mtimgcodec_to_mtjpeg2k_color_spec(image_info.color_spec);

        encode_config.image_width = width;
        encode_config.image_height = height;
        encode_config.num_components = num_components;
        encode_config.image_comp_info = image_comp_info.data();

        encode_config.mct_mode =
            ((out_image_info.color_spec == MTIMGCODEC_COLORSPEC_SYCC) || (out_image_info.color_spec == MTIMGCODEC_COLORSPEC_GRAY)) &&
            (image_info.color_spec != MTIMGCODEC_COLORSPEC_SYCC) && (image_info.color_spec != MTIMGCODEC_COLORSPEC_GRAY);
        if (encode_config.color_space == MTIMGCODEC_COLORSPEC_SRGB)
            encode_config.mct_mode = 1;

        //Defaults
        encode_config.stream_type = MTJPEG2K_STREAM_JP2; // the bitstream will be in JP2 container format
        encode_config.code_block_w = 64;
        encode_config.code_block_h = 64;
        encode_config.irreversible = 0;
        encode_config.prog_order = MTJPEG2K_LRCP;
        encode_config.num_resolutions = 6;
        encode_config.num_layers = 1;
        encode_config.enable_tiling = 0;
        encode_config.enable_SOP_marker = 0;
        encode_config.enable_EPH_marker = 0;
        encode_config.encode_modes = 0;
        encode_config.num_precincts_init = 0;

        fill_encode_config(&encode_config, params, height, width);

        XM_CHECK_MTJPEG2K(mtjpeg2kEncodeParamsSetEncodeConfig(encode_params.get(), &encode_config));
        if (encode_config.irreversible) {
            XM_CHECK_MTJPEG2K(mtjpeg2kEncodeParamsSetQuality(encode_params.get(), params->target_psnr));
        }

        if (params->quality != 95 && params->quality != 0) {
            MTIMGCODEC_LOG_WARNING(
                framework_, plugin_id_,
                "mtimgcodecEncodeParams_t.quality is not applicable to mtJPEG2K encoder, set it to 95 or 0"
                "to disable this warning. Use mtimgcodecEncodeParams_t.target_psnr instead."
            );
        }

        mtjpeg2kImage_t input_image;
        input_image.num_components = num_components;
        input_image.pixel_data = reinterpret_cast<void**>(&encode_input[0]);
        input_image.pitch_in_bytes = pitch_in_bytes.data();
        input_image.pixel_type = mtjpeg2k_sample_type;

        mtjpeg2kImageFormat_t format = image_info.num_planes == 1 ? MTJPEG2K_FORMAT_INTERLEAVED : MTJPEG2K_FORMAT_PLANAR;
        XM_CHECK_MTJPEG2K(mtjpeg2kEncodeParamsSetInputFormat(encode_params.get(), format));

        XM_CHECK_MTJPEG2K(mtjpeg2kEncode(handle_, state_handle, encode_params.get(), &input_image, image_info.cuda_stream));
        XM_CHECK_CUDA(musaEventRecord(t.event_, image_info.cuda_stream));
        XM_CHECK_CUDA(musaEventSynchronize(t.event_));

        size_t length;
        XM_CHECK_MTJPEG2K(mtjpeg2kEncodeRetrieveBitstream(handle_, state_handle, NULL, &length, image_info.cuda_stream));
        t.pinned_buffer_.resize(length, image_info.cuda_stream);
        XM_CHECK_MTJPEG2K(mtjpeg2kEncodeRetrieveBitstream(
            handle_, state_handle, static_cast<uint8_t*>(t.pinned_buffer_.data), &length, image_info.cuda_stream));

        XM_CHECK_CUDA(musaStreamSynchronize(image_info.cuda_stream));

        mtimgcodecIoStreamDesc_t* io_stream = code_stream->io_stream;
        size_t output_size;
        io_stream->reserve(io_stream->instance, length);
        io_stream->seek(io_stream->instance, 0, SEEK_SET);
        io_stream->write(io_stream->instance, &output_size, t.pinned_buffer_.data, t.pinned_buffer_.size);
        io_stream->flush(io_stream->instance);
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpeg2kException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not encode jpeg2k code stream - " << e.info());
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}


} // namespace mtjpeg2k
