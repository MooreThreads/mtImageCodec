/*
 * SPDX-FileCopyrightText: Copyright (c) 2024 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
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
#include "cuda_decoder.h"

#include <library_types.h>
#include <mtimgcodec.h>
#include <mtjpeg.h>
#include <nvtiff.h>
#include <array>
#include <cstring>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <nvtx3/nvtx3.hpp>
#include <optional>
#include <set>
#include <vector>
#include "error_handling.h"
#include "imgproc/convert_kernel_gpu.h"
#include "imgproc/device_buffer.h"
#include "imgproc/device_guard.h"
#include "imgproc/sample_format_utils.h"
#include "imgproc/stream_device.h"
#include "imgproc/type_utils.h"
#include "log.h"

namespace nvtiff {

struct Decoder
{
    Decoder(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params,
        const char* options = nullptr);
    ~Decoder();

    static mtimgcodecStatus_t static_destroy(mtimgcodecDecoder_t decoder);
    mtimgcodecProcessingStatus_t canDecode(
        const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecProcessingStatus_t static_can_decode(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<Decoder*>(decoder);
            return handle->canDecode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_PROCESSING_STATUS_FAIL;
        }
    }

    mtimgcodecStatus_t decode(
        const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecStatus_t static_decode_sample(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<Decoder*>(decoder);
            return handle->decode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;;
        }
    }

    const char* plugin_id_;
    const mtimgcodecFrameworkDesc_t* framework_;
    const mtimgcodecExecutionParams_t* exec_params_;

    struct PerThreadResources
    {
        const mtimgcodecFrameworkDesc_t* framework_;
        const char* plugin_id_;

        nvtiffStream_t nvtiff_stream_;
        nvtiffDecodeParams_t decode_params_;
        nvtiffDecoder_t decoder_;
        nvtiffImageInfo_t iinfo_;
        musaEvent_t event_;
        mtimgcodec::DeviceBuffer device_buffer_;
        std::optional<musaStream_t> cuda_stream_;
        nvtiffDeviceAllocator_t device_allocator_;
        nvtiffPinnedAllocator_t pinned_allocator_;
        nvtiffDeviceAllocator_t* device_allocator_ptr_ = nullptr;
        nvtiffPinnedAllocator_t* pinned_allocator_ptr_ = nullptr;

        PerThreadResources(const mtimgcodecFrameworkDesc_t* framework, const char* plugin_id,
            const mtimgcodecExecutionParams_t* exec_params)
            : framework_(framework)
            , plugin_id_(plugin_id)
            , device_buffer_(exec_params)
        {
            XM_CHECK_NVTIFF(nvtiffStreamCreate(&nvtiff_stream_));
            XM_CHECK_NVTIFF(nvtiffDecodeParamsCreate(&decode_params_));
            XM_CHECK_CUDA(musaEventCreate(&event_));

            if (exec_params->device_allocator) {
                device_allocator_ = {
                    exec_params->device_allocator->device_malloc,
                    exec_params->device_allocator->device_free,
                    exec_params->device_allocator->device_ctx
                };
                device_allocator_ptr_ = &device_allocator_;
            } else {
                device_allocator_ptr_ = nullptr;
            }

            if (exec_params->pinned_allocator) {
                pinned_allocator_ = {
                    exec_params->pinned_allocator->pinned_malloc,
                    exec_params->pinned_allocator->pinned_free,
                    exec_params->pinned_allocator->pinned_ctx
                };
                pinned_allocator_ptr_ = &pinned_allocator_;
            } else {
                pinned_allocator_ptr_ = nullptr;
            }
        }

        ~PerThreadResources() {
            XM_CUDA_LOG_DESTROY(musaEventDestroy(event_));
            XM_NVTIFF_LOG_DESTROY(nvtiffDecodeParamsDestroy(decode_params_));
            if (cuda_stream_) {
                XM_CUDA_LOG_DESTROY(musaStreamSynchronize(cuda_stream_.value()));
                XM_NVTIFF_LOG_DESTROY(nvtiffDecoderDestroy(decoder_, cuda_stream_.value()));
            }
            XM_NVTIFF_LOG_DESTROY(nvtiffStreamDestroy(nvtiff_stream_));
        }

        nvtiffDecoder_t& decoder(musaStream_t cuda_stream) {
            if (cuda_stream_ != cuda_stream) {
                if (cuda_stream_) {  // should not really happen but just in case
                    MTIMGCODEC_LOG_WARNING(framework_, plugin_id_, "Recreating nvtiff decoder instance");
                    XM_CHECK_CUDA(musaStreamSynchronize(cuda_stream_.value()));
                    XM_CHECK_NVTIFF(nvtiffDecoderDestroy(decoder_, cuda_stream_.value()));
                }
                XM_CHECK_NVTIFF(nvtiffDecoderCreate(&decoder_, device_allocator_ptr_, pinned_allocator_ptr_, cuda_stream));
                cuda_stream_ = cuda_stream;
            }
            return decoder_;
        }
    };

    std::vector<PerThreadResources> per_thread_;
};


NvTiffCudaDecoderPlugin::NvTiffCudaDecoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : decoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC, sizeof(mtimgcodecDecoderDesc_t), NULL, this, plugin_id_, "tiff", MTIMGCODEC_BACKEND_KIND_GPU_ONLY,
          static_create, Decoder::static_destroy, Decoder::static_can_decode, Decoder::static_decode_sample, nullptr, nullptr}
    , framework_(framework)
{}

mtimgcodecDecoderDesc_t* NvTiffCudaDecoderPlugin::getDecoderDesc()
{
    return &decoder_desc_;
}

mtimgcodecStatus_t NvTiffCudaDecoderPlugin::create(
    mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "nvtiff_create");
        XM_CHECK_NULL(decoder);
        XM_CHECK_NULL(exec_params);
        *decoder = reinterpret_cast<mtimgcodecDecoder_t>(new Decoder(plugin_id_, framework_, exec_params, options));
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create nvtiff decoder:" << e.what());
        return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t NvTiffCudaDecoderPlugin::static_create(
    void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    NvTiffCudaDecoderPlugin* handle = reinterpret_cast<NvTiffCudaDecoderPlugin*>(instance);
    return handle->create(decoder, exec_params, options);
}

Decoder::Decoder(
    const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : plugin_id_(plugin_id)
    , framework_(framework)
    , exec_params_(exec_params)
{
    auto executor = exec_params_->executor;
    int num_threads = executor->getNumThreads(executor->instance);

    per_thread_.reserve(num_threads);
    while (per_thread_.size() < static_cast<size_t>(num_threads)) {
        per_thread_.emplace_back(framework_, plugin_id_, exec_params_);
    }
}

Decoder::~Decoder()
{
}

mtimgcodecStatus_t Decoder::static_destroy(mtimgcodecDecoder_t decoder)
{
    try {
        XM_CHECK_NULL(decoder);
        Decoder* handle = reinterpret_cast<Decoder*>(decoder);
        delete handle;
    } catch (const std::runtime_error& e) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecProcessingStatus_t Decoder::canDecode(
    const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    (void) thread_idx;
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "can_decode");

        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        mtimgcodecImageInfo_t cs_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        code_stream->getImageInfo(code_stream->instance, &cs_image_info);

        bool is_tiff = strcmp(cs_image_info.codec_name, "tiff") == 0;
        if (!is_tiff) {
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }

        switch(cs_image_info.plane_info[0].precision) {
        case 8:
        case 16:
        case 32:
            break; // supported
        default:
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "nvTIFF extension can only decode 8, 16 or 32 bit input.");
            break;
        }

        switch (image_info.sample_format) {
        case MTIMGCODEC_SAMPLEFORMAT_I_BGR:
        case MTIMGCODEC_SAMPLEFORMAT_I_RGB:
        case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
        case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
        case MTIMGCODEC_SAMPLEFORMAT_P_Y:
        case MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED:
            break; // supported

        default:
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
            break;
        }

        // TODO: Do we care about this for decoding? I would argue that subsampling is used during encoding.
        // nvTIFF support decoding the same type of subsampled images as mtJPEG (as nvtTIFF uses it under the hood)
        // but I think this value should be MTIMGCODEC_SAMPLING_NONE even if we are decoding subsampled image.
        if (image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_NONE) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }

        // This codec doesn't apply EXIF orientation
        if (params->apply_exif_orientation &&
            (image_info.orientation.flip_x || image_info.orientation.flip_y || image_info.orientation.rotated != 0)) {
            status |= MTIMGCODEC_PROCESSING_STATUS_ORIENTATION_UNSUPPORTED;
        }

        if (image_info.color_spec != MTIMGCODEC_COLORSPEC_SRGB &&
            image_info.color_spec != MTIMGCODEC_COLORSPEC_GRAY &&
            image_info.color_spec != MTIMGCODEC_COLORSPEC_UNKNOWN) {
            status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
        }
        return status;
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if nvTIFF can decode - " << e.what());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
}

void setOutputFormatToUINT8RGB(mtimgcodecImageInfo_t& info, nvtiffDecodeParams_t decode_params) {
    info.plane_info[0].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8;
    info.plane_info[0].precision = 8;
    info.plane_info[0].num_channels = 3;
    info.sample_format = MTIMGCODEC_SAMPLEFORMAT_I_RGB;
    XM_CHECK_NVTIFF(nvtiffDecodeParamsSetOutputFormat(decode_params, NVTIFF_OUTPUT_RGB_I_UINT8));
}

void setOutputFormatToUINT16RGB(mtimgcodecImageInfo_t& info, nvtiffDecodeParams_t decode_params) {
    info.plane_info[0].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16;
    info.plane_info[0].precision = 16;
    info.plane_info[0].num_channels = 3;
    info.sample_format = MTIMGCODEC_SAMPLEFORMAT_I_RGB;
    XM_CHECK_NVTIFF(nvtiffDecodeParamsSetOutputFormat(decode_params, NVTIFF_OUTPUT_RGB_I_UINT16));
}

mtimgcodecStatus_t Decoder::decode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    try {
        assert(code_stream->io_stream);
        void* encoded_stream_data = nullptr;
        size_t encoded_stream_data_size = 0;
        if (code_stream->io_stream->size(code_stream->io_stream->instance, &encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
        if (code_stream->io_stream->map(code_stream->io_stream->instance, &encoded_stream_data, 0, encoded_stream_data_size) !=
            MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
        assert(encoded_stream_data != nullptr);
        assert(encoded_stream_data_size > 0);
        auto& resources = per_thread_[thread_idx];

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return ret;
        }

        mtimgcodecImageInfo_t cs_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        code_stream->getImageInfo(code_stream->instance, &cs_image_info);

        if (image_info.buffer_kind != MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_DEVICE) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Unexpected buffer kind");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        if (mtimgcodec::IsPlanar(image_info.sample_format)) {
            for (uint32_t p = 0; p < image_info.num_planes; ++p) {
                if (image_info.plane_info[p].num_channels != 1) {
                    MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "In planar format, each plane should have single channel");
                    image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED);
                    return MTIMGCODEC_STATUS_EXECUTION_FAILED;
                }
            }
        } else {
            if (image_info.num_planes != 1) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "In non planar format, image should have a single plane");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_NUM_PLANES_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
        }

        size_t out_bytes_per_sample = static_cast<unsigned int>(image_info.plane_info[0].sample_type) >> (8 + 3);

        for (size_t p = 1; p < image_info.num_planes; p++) {
            if (image_info.plane_info[p].sample_type != image_info.plane_info[0].sample_type) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "All components are expected to have the same data type");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
            if (image_info.plane_info[p].precision != image_info.plane_info[0].precision) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "All components are expected to have the same precision");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }

            if (image_info.plane_info[p].width != image_info.plane_info[0].width ||
                image_info.plane_info[p].height != image_info.plane_info[0].height) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "All components are expected to have the same dimension");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }

            if (image_info.plane_info[p].row_stride != image_info.plane_info[p].width * out_bytes_per_sample) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Unexpected row_stride");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
        }

        if (!params->enable_roi && image_info.region.ndim > 0) {
            MTIMGCODEC_LOG_WARNING(framework_, plugin_id_, "ROI is present, but enable_roi is set to false. ROI will be ignored");
        }

        if (params->enable_roi && image_info.region.ndim > 0) {
            if (image_info.region.ndim != 2) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "ROI should have 2 dimensions.");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_ROI_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
            uint32_t roi_height = static_cast<uint32_t>(image_info.region.end[0] - image_info.region.start[0]);
            uint32_t roi_width = static_cast<uint32_t>(image_info.region.end[1] - image_info.region.start[1]);
            if (image_info.plane_info[0].width != roi_width || image_info.plane_info[0].height != roi_height) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "ROI size must match decoded image size.");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_ROI_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }

        } else if (image_info.plane_info[0].width != cs_image_info.plane_info[0].width ||
                   image_info.plane_info[0].height != cs_image_info.plane_info[0].height) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "To decode fragment of image you should set ROI.");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        const size_t output_image_size = image_info.plane_info[0].height * image_info.plane_info[0].row_stride * image_info.num_planes;

        if (image_info.buffer_size < output_image_size) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Buffer is too small");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        mtimgcodecImageInfo_t dec_image_info = cs_image_info;
        // nvTIFF decoded to interleaved, but our parser assumes planar
        if (dec_image_info.num_planes == 1) {
            dec_image_info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_Y;
        } else {
            dec_image_info.sample_format = MTIMGCODEC_SAMPLEFORMAT_I_RGB;
        }
        dec_image_info.plane_info[0].num_channels = dec_image_info.num_planes;
        dec_image_info.num_planes = 1;

        if (mtimgcodec::NumberOfChannels(dec_image_info) < mtimgcodec::NumberOfChannels(image_info)) {
            if (dec_image_info.sample_format != MTIMGCODEC_SAMPLEFORMAT_P_Y) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "When increasing number of channels, can convert only from P_Y");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
            if (!mtimgcodec::IsRgb(image_info.sample_format) && !mtimgcodec::IsBgr(image_info.sample_format)) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "When increasing number of channels, can convert only to RGB or BGR");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
        }

        // All plane_info should be the same, so it is enough to check with only the first one
        if (image_info.plane_info[0].precision == 0) {
            image_info.plane_info[0].precision = image_info.plane_info[0].sample_type >> 8;
        }

        // Waits for GPU stage from previous iteration (on this thread)
        XM_CHECK_CUDA(musaEventSynchronize(resources.event_));

        try {
            // read data into nvtiff stream
            XM_CHECK_NVTIFF(
                nvtiffStreamParse(static_cast<const uint8_t*>(encoded_stream_data), encoded_stream_data_size, resources.nvtiff_stream_));
            XM_CHECK_NVTIFF(nvtiffStreamGetImageInfo(resources.nvtiff_stream_, 0, &resources.iinfo_));
        } catch (const std::runtime_error& e) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not parse tiff data - " << e.what());
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        if (resources.iinfo_.photometric_int == NVTIFF_PHOTOMETRIC_MASK) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "NVTIFF_PHOTOMETRIC_MASK is not supported");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        uint32_t num_images;
        XM_CHECK_NVTIFF(nvtiffStreamGetNumImages(resources.nvtiff_stream_, &num_images));
        if (num_images != 1) {
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "This tiff file have multiple images, this decoder can only decode the first one.");
        }

        if (resources.iinfo_.compression == NVTIFF_COMPRESSION_JPEG) {
            int mtjpeg_major = -1, mtjpeg_minor = -1;
            if (MTJPEG_STATUS_SUCCESS != mtjpegGetProperty(MAJOR_VERSION, &mtjpeg_major) ||
                MTJPEG_STATUS_SUCCESS != mtjpegGetProperty(MINOR_VERSION, &mtjpeg_minor) ||
                mtjpeg_major * 1000 + mtjpeg_minor * 10 < 11060) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "JPEG compression is only supported from musa 11.6.");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
        }

        if (resources.iinfo_.photometric_int == NVTIFF_PHOTOMETRIC_PALETTE) {
            setOutputFormatToUINT16RGB(dec_image_info, resources.decode_params_);
        } else if (resources.iinfo_.photometric_int == NVTIFF_PHOTOMETRIC_YCBCR) {
            if (resources.iinfo_.compression != NVTIFF_COMPRESSION_JPEG) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "nvTIFF support YCbCr only with JPEG compression.");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }
            //mtJPEG supports only 8 bit images
            setOutputFormatToUINT8RGB(dec_image_info, resources.decode_params_);
        } else if ((mtimgcodec::IsRgb(image_info.sample_format) || mtimgcodec::IsBgr(image_info.sample_format)) &&
                   image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8) {
            setOutputFormatToUINT8RGB(dec_image_info, resources.decode_params_);
        } else if ((mtimgcodec::IsRgb(image_info.sample_format) || mtimgcodec::IsBgr(image_info.sample_format)) &&
                   image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16) {
            setOutputFormatToUINT16RGB(dec_image_info, resources.decode_params_);
        } else if (resources.iinfo_.photometric_int == NVTIFF_PHOTOMETRIC_RGB && resources.iinfo_.compression == NVTIFF_COMPRESSION_JPEG) {
            // For now nvTIFF doesn't support unchanged interleaved in that case
            setOutputFormatToUINT8RGB(dec_image_info, resources.decode_params_);
        } else {
            XM_CHECK_NVTIFF(nvtiffDecodeParamsSetOutputFormat(resources.decode_params_, NVTIFF_OUTPUT_UNCHANGED_I));
        }

        if (params->enable_roi && image_info.region.ndim > 0) {
            XM_CHECK_NVTIFF(nvtiffDecodeParamsSetROI(resources.decode_params_, image_info.region.start[1], image_info.region.start[0],
                image_info.region.end[1] - image_info.region.start[1], image_info.region.end[0] - image_info.region.start[0]));
        }

        auto& nvtiff_decoder = resources.decoder(image_info.cuda_stream);
        nvtiffStatus_t decode_check_ret = nvtiffDecodeCheckSupported(resources.nvtiff_stream_, nvtiff_decoder, resources.decode_params_, 0);
        if (decode_check_ret != NVTIFF_STATUS_SUCCESS) {
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "nvtiffDecodeCheckSupported returned error code: " << decode_check_ret);
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_CODESTREAM_UNSUPPORTED);
            return MTIMGCODEC_STATUS_CODESTREAM_UNSUPPORTED;
        }

        bool need_conversion =
            (dec_image_info.sample_format != image_info.sample_format && image_info.sample_format != MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED) ||
            mtimgcodec::NumberOfChannels(dec_image_info) != mtimgcodec::NumberOfChannels(image_info) ||
            dec_image_info.plane_info[0].precision != image_info.plane_info[0].precision ||
            dec_image_info.plane_info[0].sample_type != image_info.plane_info[0].sample_type;


        if (need_conversion) {
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "nvtiffDecode with conversion");

            //TODO: Make FP work with conversion
            if (dec_image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT32 ||
                image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT32) {
                MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "FP32 conversion is not supported");
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_CODESTREAM_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }

            // Palette photometric image is converted to RBG color space with uint16_t used for each chanel data
            const int BPP = dec_image_info.plane_info[0].sample_type >> 8;
            dec_image_info.buffer_size = resources.iinfo_.image_width * resources.iinfo_.image_height * BPP;
            resources.device_buffer_.resize(dec_image_info.buffer_size, image_info.cuda_stream);
            dec_image_info.buffer = resources.device_buffer_.data;

            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "nvtiffDecode");
            XM_CHECK_NVTIFF(nvtiffDecodeImage(
                resources.nvtiff_stream_, nvtiff_decoder, resources.decode_params_, 0, dec_image_info.buffer, image_info.cuda_stream));

            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "LaunchConvertNormKernel");
            mtimgcodec::LaunchConvertNormKernel(image_info, dec_image_info, image_info.cuda_stream);

            // Record event on user stream to synchronize on next iteration
            XM_CHECK_CUDA(musaEventRecord(resources.event_, image_info.cuda_stream));

            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
            return MTIMGCODEC_STATUS_SUCCESS;
        } else {
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "Direct nvtiffDecode");
            uint8_t* output_ptr = static_cast<uint8_t*>(image_info.buffer);

            XM_CHECK_NVTIFF(nvtiffDecodeImage(
                resources.nvtiff_stream_, nvtiff_decoder, resources.decode_params_, 0, output_ptr, image_info.cuda_stream));

            // Record event on user stream to synchronize on next iteration
            XM_CHECK_CUDA(musaEventRecord(resources.event_, image_info.cuda_stream));

            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
            return MTIMGCODEC_STATUS_SUCCESS;
        }

    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Failed to decode with nvTIFF - " << e.what());
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

} // namespace nvtiff
