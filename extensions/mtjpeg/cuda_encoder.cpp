/*
 * SPDX-FileCopyrightText: Copyright (c) 2022-2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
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
#include <mtimgcodec.h>
#include <mtjpeg.h>
#include <cassert>
#include <cstring>
#include <future>
#include <iostream>
#include <nvtx3/nvtx3.hpp>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "errors_handling.h"
#include "log.h"
#include "imgproc/pinned_buffer.h"
#include "mtjpeg_utils.h"
#include "type_convert.h"

using mtimgcodec::PinnedBuffer;

namespace mtjpeg {

struct EncoderImpl
{
    EncoderImpl(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params,
        const char* options);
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

    struct PerThreadResources
    {
        const mtimgcodecFrameworkDesc_t* framework_;
        const char* plugin_id_;
        mtjpegHandle_t handle_;
        const mtimgcodecExecutionParams_t* exec_params_;
        PinnedBuffer pinned_buffer_;

        musaEvent_t event_;
        mtjpegEncoderState_t state_;
        std::optional<musaStream_t> stream_;

        PerThreadResources(const mtimgcodecFrameworkDesc_t* framework, const char* plugin_id, mtjpegHandle_t handle,
            const mtimgcodecExecutionParams_t* exec_params)
            : framework_(framework)
            , plugin_id_(plugin_id)
            , handle_(handle)
            , exec_params_(exec_params)
            , pinned_buffer_(exec_params_)

        {
            XM_CHECK_CUDA(musaEventCreate(&event_));
        }

        mtjpegEncoderState_t& state(musaStream_t cuda_stream) {
            if (stream_ != cuda_stream) {
                if (stream_) {  // should not really happen but just in case
                    XM_CHECK_CUDA(musaStreamSynchronize(stream_.value()));
                    XM_MTJPEG_LOG_DESTROY(mtjpegEncoderStateDestroy(state_));
                }
                XM_CHECK_MTJPEG(mtjpegEncoderStateCreate(handle_, &state_, cuda_stream));
                stream_ = cuda_stream;
            }
            return state_;
        }

        ~PerThreadResources()
        {
            if (stream_) {
                XM_MTJPEG_LOG_DESTROY(mtjpegEncoderStateDestroy(state_));
            }
            if (event_) {
                XM_CUDA_LOG_DESTROY(musaEventDestroy(event_));
            }
        }
    };

    struct Sample
    {
        mtimgcodecCodeStreamDesc_t* code_stream_;
        mtimgcodecImageDesc_t* image_;
        const mtimgcodecEncodeParams_t* params;
    };

    const mtimgcodecFrameworkDesc_t* framework_;
    const char* plugin_id_;

    mtjpegHandle_t handle_;
    mtjpegDevAllocatorV2_t device_allocator_;
    mtjpegPinnedAllocatorV2_t pinned_allocator_;

    std::vector<PerThreadResources> per_thread_;
    std::vector<Sample> samples_;

    const mtimgcodecExecutionParams_t* exec_params_;
    std::string options_;
};

MtJpegCudaEncoderPlugin::MtJpegCudaEncoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : encoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_ENCODER_DESC, sizeof(mtimgcodecEncoderDesc_t), NULL, this, plugin_id_, "jpeg",
          MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU, static_create, EncoderImpl::static_destroy, EncoderImpl::static_can_encode,
          EncoderImpl::static_encode_sample}
    , framework_(framework)
{
}

mtimgcodecEncoderDesc_t* MtJpegCudaEncoderPlugin::getEncoderDesc()
{
    return &encoder_desc_;
}

mtimgcodecProcessingStatus_t EncoderImpl::canEncode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image,
    const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "jpeg_can_encode");
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(status);
        XM_CHECK_NULL(params);

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        mtimgcodecJpegImageInfo_t out_jpeg_image_info{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
        mtimgcodecImageInfo_t out_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), &out_jpeg_image_info};
        code_stream->getImageInfo(code_stream->instance, &out_image_info);

        if (strcmp(out_image_info.codec_name, "jpeg") != 0) {
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }

        if (out_jpeg_image_info.encoding) {
            static const std::set<mtimgcodecJpegEncoding_t> supported_encoding{
                MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT, MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN};
            if (supported_encoding.find(out_jpeg_image_info.encoding) == supported_encoding.end()) {
                return MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED;
            }
        }

        static const std::set<mtimgcodecColorSpec_t> supported_color_space{
            MTIMGCODEC_COLORSPEC_UNCHANGED, MTIMGCODEC_COLORSPEC_SRGB, MTIMGCODEC_COLORSPEC_GRAY, MTIMGCODEC_COLORSPEC_SYCC};
        if (supported_color_space.find(image_info.color_spec) == supported_color_space.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
        }
        static const std::set<mtimgcodecChromaSubsampling_t> supported_css{MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_422,
            MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY};
        if (supported_css.find(image_info.chroma_subsampling) == supported_css.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }
        if (supported_css.find(out_image_info.chroma_subsampling) == supported_css.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }

        static const std::set<mtimgcodecSampleFormat_t> supported_sample_format{
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_BGR,
            MTIMGCODEC_SAMPLEFORMAT_I_BGR,
            MTIMGCODEC_SAMPLEFORMAT_P_YUV,
            MTIMGCODEC_SAMPLEFORMAT_P_Y,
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
            if ((image_info.color_spec != MTIMGCODEC_COLORSPEC_GRAY) && (image_info.color_spec != MTIMGCODEC_COLORSPEC_SYCC)) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
                status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
            }
        }

        for (uint32_t p = 0; p < image_info.num_planes; ++p) {
            auto sample_type = image_info.plane_info[p].sample_type;
            if (sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            }
        }
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if nvjpge can encode - " << e.info());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
    return status;
}

EncoderImpl::EncoderImpl(
    const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : framework_(framework)
    , plugin_id_(plugin_id)
    , device_allocator_{nullptr, nullptr, nullptr}
    , pinned_allocator_{nullptr, nullptr, nullptr}
    , exec_params_(exec_params)
    , options_(options)
{
    if (exec_params->device_allocator && exec_params->device_allocator->device_malloc && exec_params->device_allocator->device_free) {
        device_allocator_.dev_ctx = exec_params->device_allocator->device_ctx;
        device_allocator_.dev_malloc = exec_params->device_allocator->device_malloc;
        device_allocator_.dev_free = exec_params->device_allocator->device_free;
    }

    if (exec_params->pinned_allocator && exec_params->pinned_allocator->pinned_malloc && exec_params->pinned_allocator->pinned_free) {
        pinned_allocator_.pinned_ctx = exec_params->pinned_allocator->pinned_ctx;
        pinned_allocator_.pinned_malloc = exec_params->pinned_allocator->pinned_malloc;
        pinned_allocator_.pinned_free = exec_params->pinned_allocator->pinned_free;
    }

    if (device_allocator_.dev_malloc && device_allocator_.dev_free && pinned_allocator_.pinned_malloc && pinned_allocator_.pinned_free) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        XM_CHECK_MTJPEG(mtjpegCreateExV2(MTJPEG_BACKEND_DEFAULT, &device_allocator_, &pinned_allocator_, 0, &handle_));
#endif
    } else {
        XM_CHECK_MTJPEG(mtjpegCreateEx(MTJPEG_BACKEND_DEFAULT, nullptr, nullptr, 0, &handle_));
    }

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
    if (exec_params->device_allocator && (exec_params->device_allocator->device_mem_padding != 0)) {
        XM_CHECK_MTJPEG(mtjpegSetDeviceMemoryPadding(exec_params->device_allocator->device_mem_padding, handle_));
    }
    if (exec_params->pinned_allocator && (exec_params->pinned_allocator->pinned_mem_padding != 0)) {
        XM_CHECK_MTJPEG(mtjpegSetPinnedMemoryPadding(exec_params->pinned_allocator->pinned_mem_padding, handle_));
    }
#endif

    auto executor = exec_params_->executor;
    int num_threads = executor->getNumThreads(executor->instance);

    per_thread_.reserve(num_threads);
    while (per_thread_.size() < static_cast<size_t>(num_threads)) {
        per_thread_.emplace_back(framework, plugin_id_, handle_, exec_params_);
    }
}

mtimgcodecStatus_t MtJpegCudaEncoderPlugin::create(
    mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "jpeg_create_encoder");
        XM_CHECK_NULL(encoder);
        XM_CHECK_NULL(exec_params);
        if (exec_params->device_id == MTIMGCODEC_DEVICE_CPU_ONLY)
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;

        *encoder = reinterpret_cast<mtimgcodecEncoder_t>(new EncoderImpl(plugin_id_, framework_, exec_params, options));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtjpeg encoder - " << e.info());
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t MtJpegCudaEncoderPlugin::static_create(
    void* instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    MtJpegCudaEncoderPlugin* handle = reinterpret_cast<MtJpegCudaEncoderPlugin*>(instance);
    return handle->create(encoder, exec_params, options);
}

EncoderImpl::~EncoderImpl()
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "jpeg_destroy_encoder");
        per_thread_.clear();
        if (handle_)
            XM_MTJPEG_LOG_DESTROY(mtjpegDestroy(handle_));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not properly destroy mtjpeg encoder - " << e.info());
    }
}

mtimgcodecStatus_t EncoderImpl::static_destroy(mtimgcodecEncoder_t encoder)
{
    try {
        XM_CHECK_NULL(encoder);
        EncoderImpl* impl = reinterpret_cast<EncoderImpl*>(encoder);
        delete impl;
    } catch (const MtJpegException& e) {
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t EncoderImpl::encode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image,
    const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    try {
        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return ret;
        }

        auto& t = per_thread_[thread_idx];

        mtimgcodecJpegImageInfo_t out_jpeg_image_info{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
        mtimgcodecImageInfo_t out_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), &out_jpeg_image_info};
        code_stream->getImageInfo(code_stream->instance, &out_image_info);

        if (image_info.plane_info[0].sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Unsupported sample data type. Only UINT8 is supported.");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        unsigned char* device_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

        auto& state = t.state(image_info.cuda_stream);

        mtjpegEncoderParams_t encode_params_;
        XM_CHECK_MTJPEG(mtjpegEncoderParamsCreate(handle_, &encode_params_, image_info.cuda_stream));
        std::unique_ptr<std::remove_pointer<mtjpegEncoderParams_t>::type, decltype(&mtjpegEncoderParamsDestroy)> encode_params(
            encode_params_, &mtjpegEncoderParamsDestroy);

        int num_channels = std::max(image_info.num_planes, image_info.plane_info[0].num_channels);
        auto sample_format = image_info.sample_format;
        auto color_spec = image_info.color_spec;
        mtimgcodecChromaSubsampling_t chroma_subsampling = image_info.chroma_subsampling;
        if (num_channels == 1) {
            sample_format = MTIMGCODEC_SAMPLEFORMAT_P_Y;
            color_spec = MTIMGCODEC_COLORSPEC_GRAY;
            chroma_subsampling = MTIMGCODEC_SAMPLING_GRAY;
        }
        auto mtjpeg_format = mtimgcodec_to_mtjpeg_format(image_info.sample_format);
        if (mtjpeg_format < MTJPEG_OUTPUT_UNCHANGED || mtjpeg_format > MTJPEG_OUTPUT_FORMAT_MAX) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Unsupported sample format.");
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }

        mtjpegImage_t input_image;
        unsigned char* ptr = device_buffer;
        for (uint32_t p = 0; p < image_info.num_planes; ++p) {
            input_image.channel[p] = ptr;
            input_image.pitch[p] = image_info.plane_info[p].row_stride;
            ptr += input_image.pitch[p] * image_info.plane_info[p].height;
        }

        XM_CHECK_MTJPEG(mtjpegEncoderParamsSetQuality(encode_params.get(), static_cast<int>(params->quality), image_info.cuda_stream));
        MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, " - quality: " << static_cast<int>(params->quality));

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_PATCH >= 3)
        if (out_jpeg_image_info.encoding != MTIMGCODEC_JPEG_ENCODING_UNKNOWN) {
            mtjpegJpegEncoding_t encoding = mtimgcodec_to_mtjpeg_encoding(out_jpeg_image_info.encoding);
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, " - encoding: " << encoding);
            XM_CHECK_MTJPEG(mtjpegEncoderParamsSetEncoding(encode_params.get(), encoding, image_info.cuda_stream));
        }
#endif

        auto jpeg_encode_params = static_cast<mtimgcodecJpegEncodeParams_t*>(params->struct_next);
        while (jpeg_encode_params && jpeg_encode_params->struct_type != MTIMGCODEC_STRUCTURE_TYPE_JPEG_ENCODE_PARAMS)
            jpeg_encode_params = static_cast<mtimgcodecJpegEncodeParams_t*>(jpeg_encode_params->struct_next);
        if (jpeg_encode_params) {
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, " - optimized huffman: " << jpeg_encode_params->optimized_huffman);
            XM_CHECK_MTJPEG(mtjpegEncoderParamsSetOptimizedHuffman(encode_params.get(), jpeg_encode_params->optimized_huffman, image_info.cuda_stream));
        } else {
            XM_CHECK_MTJPEG(mtjpegEncoderParamsSetOptimizedHuffman(encode_params.get(), 0, image_info.cuda_stream));
        }
        auto out_chroma_subsampling_mtimgcodec = num_channels == 1 ? MTIMGCODEC_SAMPLING_GRAY : out_image_info.chroma_subsampling;
        mtjpegChromaSubsampling_t out_chroma_subsampling = mtimgcodec_to_mtjpeg_css(out_chroma_subsampling_mtimgcodec);
        if (out_chroma_subsampling != MTJPEG_CSS_UNKNOWN) {
            XM_CHECK_MTJPEG(mtjpegEncoderParamsSetSamplingFactors(encode_params.get(), out_chroma_subsampling, NULL));
        }
        if (((color_spec == MTIMGCODEC_COLORSPEC_SYCC) &&
                ((sample_format == MTIMGCODEC_SAMPLEFORMAT_P_YUV) || (sample_format == MTIMGCODEC_SAMPLEFORMAT_P_Y))) ||
            ((color_spec == MTIMGCODEC_COLORSPEC_GRAY) && (sample_format == MTIMGCODEC_SAMPLEFORMAT_P_Y))) {
            mtjpegChromaSubsampling_t input_chroma_subsampling = mtimgcodec_to_mtjpeg_css(chroma_subsampling);
            XM_CHECK_MTJPEG(mtjpegEncodeYUV(handle_, state, encode_params.get(), &input_image, input_chroma_subsampling,
                image_info.plane_info[0].width, image_info.plane_info[0].height, image_info.cuda_stream));
        } else {
            mtjpegInputFormat_t input_format = static_cast<mtjpegInputFormat_t>(mtjpeg_format);
            assert(input_format >= MTJPEG_INPUT_RGB && input_format <= MTJPEG_INPUT_BGRI);
            XM_CHECK_MTJPEG(mtjpegEncodeImage(handle_, state, encode_params.get(), &input_image, input_format,
                image_info.plane_info[0].width, image_info.plane_info[0].height, image_info.cuda_stream));
        }

        XM_CHECK_CUDA(musaEventRecord(t.event_, image_info.cuda_stream));
        XM_CHECK_CUDA(musaEventSynchronize(t.event_));

        size_t length;
        XM_CHECK_MTJPEG(mtjpegEncodeRetrieveBitstream(handle_, state, NULL, &length, image_info.cuda_stream));

        t.pinned_buffer_.resize(length, image_info.cuda_stream);
        XM_CHECK_MTJPEG(mtjpegEncodeRetrieveBitstream(
            handle_, state, static_cast<uint8_t*>(t.pinned_buffer_.data), &length, image_info.cuda_stream));

        XM_CHECK_CUDA(musaStreamSynchronize(image_info.cuda_stream));

        mtimgcodecIoStreamDesc_t* io_stream = code_stream->io_stream;
        size_t output_size;
        io_stream->reserve(io_stream->instance, length);
        io_stream->seek(io_stream->instance, 0, SEEK_SET);
        io_stream->write(io_stream->instance, &output_size, t.pinned_buffer_.data, t.pinned_buffer_.size);
        io_stream->flush(io_stream->instance);
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not encode jpeg code stream - " << e.info());
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

} // namespace mtjpeg
