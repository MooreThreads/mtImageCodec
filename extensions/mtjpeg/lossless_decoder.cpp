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

#include "lossless_decoder.h"
#include <library_types.h>
#include <mtimgcodec.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <memory>
#include <numeric>
#include <nvtx3/nvtx3.hpp>
#include <set>
#include <vector>
#include "errors_handling.h"
#include "log.h"
#include "mtjpeg_utils.h"
#include "type_convert.h"

#if WITH_DYNAMIC_MTJPEG_ENABLED
    #include "dynlink/dynlink_mtjpeg.h"
#else
    #define mtjpegIsSymbolAvailable(T) (true)
#endif

namespace mtjpeg {

namespace {

struct DecoderImpl
{
    DecoderImpl(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params,
        const char* options = nullptr);
    ~DecoderImpl();

    mtimgcodecProcessingStatus_t canDecode(
        const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecProcessingStatus_t static_can_decode(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<DecoderImpl*>(decoder);
            return handle->canDecode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_PROCESSING_STATUS_FAIL;
        }
    }

    mtimgcodecStatus_t decodeBatch(const mtimgcodecImageDesc_t** images, const mtimgcodecCodeStreamDesc_t** code_streams, int batch_size,
        const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecStatus_t static_decode_batch(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t** images,
        const mtimgcodecCodeStreamDesc_t** code_streams, int batch_size, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<DecoderImpl*>(decoder);
            return handle->decodeBatch(images, code_streams, batch_size, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INTERNAL_ERROR;
        }
    }

    static mtimgcodecStatus_t static_destroy(mtimgcodecDecoder_t decoder);

    const char* plugin_id_;
    mtjpegHandle_t handle_;
    mtjpegDevAllocatorV2_t device_allocator_;
    mtjpegPinnedAllocatorV2_t pinned_allocator_;
    const mtimgcodecFrameworkDesc_t* framework_;

    mtjpegJpegState_t state_;
    musaEvent_t event_;
    std::vector<mtjpegJpegStream_t> mtjpeg_streams_;
    const mtimgcodecExecutionParams_t* exec_params_;
};


} // namespace

MtJpegLosslessDecoderPlugin::MtJpegLosslessDecoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : decoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC, sizeof(mtimgcodecDecoderDesc_t), NULL, this, plugin_id_, "jpeg",
          MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU, static_create, DecoderImpl::static_destroy, DecoderImpl::static_can_decode, nullptr,
          DecoderImpl::static_decode_batch, nullptr}
    , framework_(framework)
{
}

bool MtJpegLosslessDecoderPlugin::isPlatformSupported()
{
    return true;
}

mtimgcodecDecoderDesc_t* MtJpegLosslessDecoderPlugin::getDecoderDesc()
{
    return &decoder_desc_;
}


mtimgcodecProcessingStatus_t DecoderImpl::canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    assert(thread_idx < static_cast<int>(mtjpeg_streams_.size()));
    auto& mtjpeg_stream = mtjpeg_streams_[thread_idx];
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_UNKNOWN;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "can_decode ");
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        mtimgcodecJpegImageInfo_t jpeg_info{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), nullptr};
        mtimgcodecImageInfo_t cs_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), static_cast<void*>(&jpeg_info)};

        code_stream->getImageInfo(code_stream->instance, &cs_image_info);
        bool is_jpeg = strcmp(cs_image_info.codec_name, "jpeg") == 0;
        bool is_lossless_huffman = jpeg_info.encoding == MTIMGCODEC_JPEG_ENCODING_LOSSLESS_HUFFMAN;
        if (!is_jpeg) {
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        } else if (!is_lossless_huffman) {
            return MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED;
        }

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;

        if (image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_444 && image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_GRAY)
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;

        bool is_unchanged = image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED && image_info.num_planes <= 2;
        bool is_y = image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_Y && image_info.num_planes == 1;
        if (!(is_unchanged || is_y))
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;

        if (image_info.plane_info[0].sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16)
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;

        if (status != MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
            return status;

        XM_CHECK_NULL(code_stream);
        auto* io_stream = code_stream->io_stream;
        XM_CHECK_NULL(io_stream);

        void* encoded_stream_data = nullptr;
        size_t encoded_stream_data_size = 0;
        if (io_stream->size(io_stream->instance, &encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
            return MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED;
        }
        if (io_stream->map(io_stream->instance, &encoded_stream_data, 0, encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
            return MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED;
        }
        assert(encoded_stream_data != nullptr);
        assert(encoded_stream_data_size > 0);

        XM_CHECK_MTJPEG(mtjpegJpegStreamParse(
            handle_, static_cast<const unsigned char*>(encoded_stream_data), encoded_stream_data_size, 0, 0, mtjpeg_stream));
        int isSupported = -1;
        XM_CHECK_MTJPEG(mtjpegDecodeBatchedSupported(handle_, mtjpeg_stream, &isSupported));
        if (isSupported == 0) {
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "decoding this lossless jpeg image is supported");
            return MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
        } else {
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "decoding this lossless jpeg image is NOT supported");
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if lossless mtjpeg can decode - " << e.info());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
}

DecoderImpl::DecoderImpl(
    const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : plugin_id_(plugin_id)
    , device_allocator_{nullptr, nullptr, nullptr}
    , pinned_allocator_{nullptr, nullptr, nullptr}
    , framework_(framework)
    , exec_params_(exec_params)
{
    bool use_mtjpeg_create_ex_v2 = false;
    if (mtjpegIsSymbolAvailable("mtjpegCreateExV2")) {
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
        use_mtjpeg_create_ex_v2 =
            device_allocator_.dev_malloc && device_allocator_.dev_free && pinned_allocator_.pinned_malloc && pinned_allocator_.pinned_free;
    }

    unsigned int mtjpeg_flags = get_mtjpeg_flags("mtjpeg_lossless_decoder", options);
    if (use_mtjpeg_create_ex_v2) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        XM_CHECK_MTJPEG(mtjpegCreateExV2(MTJPEG_BACKEND_LOSSLESS_JPEG, &device_allocator_, &pinned_allocator_, mtjpeg_flags, &handle_));
#endif
    } else {
        XM_CHECK_MTJPEG(mtjpegCreateEx(MTJPEG_BACKEND_LOSSLESS_JPEG, nullptr, nullptr, mtjpeg_flags, &handle_));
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

    XM_CHECK_MTJPEG(mtjpegJpegStateCreate(handle_, &state_));
    XM_CHECK_CUDA(musaEventCreate(&event_));

    mtjpeg_streams_.resize(num_threads + 1);
    for (auto& mtjpeg_stream : mtjpeg_streams_) {
        XM_CHECK_MTJPEG(mtjpegJpegStreamCreate(handle_, &mtjpeg_stream));
    }
}

mtimgcodecStatus_t MtJpegLosslessDecoderPlugin::create(
    mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_lossless_create");
        XM_CHECK_NULL(decoder);
        XM_CHECK_NULL(exec_params);
        if (exec_params->device_id == MTIMGCODEC_DEVICE_CPU_ONLY)
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        *decoder =
            reinterpret_cast<mtimgcodecDecoder_t>(new DecoderImpl(plugin_id_, framework_, exec_params, options));
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpegException& e) {
        if (e.mtimgcodecStatus() == MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER) {
            // invalid parameter, probably MTJPEG_BACKEND_LOSSLESS_JPEG not available, only info message
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "Could not create mtjpeg lossless decoder: " << e.info());
        } else {
            // unexpected error
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtjpeg lossless decoder: " << e.info());
        }
        return e.mtimgcodecStatus();
    }
}

mtimgcodecStatus_t MtJpegLosslessDecoderPlugin::static_create(
    void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    MtJpegLosslessDecoderPlugin* handle = reinterpret_cast<MtJpegLosslessDecoderPlugin*>(instance);
    return handle->create(decoder, exec_params, options);
}

DecoderImpl::~DecoderImpl()
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_lossless_destroy");

        for (auto& mtjpeg_stream : mtjpeg_streams_)
            XM_MTJPEG_LOG_DESTROY(mtjpegJpegStreamDestroy(mtjpeg_stream));

        if (event_)
            XM_CUDA_LOG_DESTROY(musaEventDestroy(event_));
        if (state_)
            XM_MTJPEG_LOG_DESTROY(mtjpegJpegStateDestroy(state_));

        if (handle_)
            XM_MTJPEG_LOG_DESTROY(mtjpegDestroy(handle_));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not properly destroy mtjpeg lossless decoder - " << e.info());
    }
}

mtimgcodecStatus_t DecoderImpl::static_destroy(mtimgcodecDecoder_t decoder)
{
    try {
        XM_CHECK_NULL(decoder);
        DecoderImpl* handle = reinterpret_cast<DecoderImpl*>(decoder);
        delete handle;
    } catch (const MtJpegException& e) {
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t DecoderImpl::decodeBatch(const mtimgcodecImageDesc_t** images, const mtimgcodecCodeStreamDesc_t** code_streams,
    int batch_size, const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    if (thread_idx != 0) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Logic error: Implementation not multithreaded");
        return MTIMGCODEC_STATUS_INTERNAL_ERROR;
    }
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_lossless_decode_batch, " << batch_size << " samples");
        XM_CHECK_NULL(code_streams);
        XM_CHECK_NULL(images)
        XM_CHECK_NULL(params)
        if (batch_size < 1) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Batch size lower than 1");
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }

        std::vector<const unsigned char*> batched_bitstreams;
        std::vector<size_t> batched_bitstreams_size;
        std::vector<mtjpegImage_t> batched_output;
        std::vector<const mtimgcodecImageDesc_t*> batched_images;

        mtjpegOutputFormat_t mtjpeg_format;
        musaStream_t stream;

        for (int sample_idx = 0; sample_idx < batch_size; sample_idx++) {
            auto* image = images[sample_idx];
            XM_CHECK_NULL(image);

            mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
            auto ret = image->getImageInfo(image->instance, &image_info);
            if (ret != MTIMGCODEC_STATUS_SUCCESS) {
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                continue;
            }

            unsigned char* device_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

            if (sample_idx == 0) {
                mtjpeg_format = mtimgcodec_to_mtjpeg_format(image_info.sample_format);
                stream = image_info.cuda_stream;
            } else {
                if (stream != image_info.cuda_stream) {
                    throw std::logic_error("Expected the same CUDA stream for all the samples in the minibatch");
                }
                if (mtjpeg_format != mtimgcodec_to_mtjpeg_format(image_info.sample_format)) {
                    throw std::logic_error("Expected the same format for all the samples in the minibatch");
                }
            }

            auto* code_stream = code_streams[sample_idx];
            XM_CHECK_NULL(code_stream);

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

            mtjpegImage_t mtjpeg_image;
            unsigned char* ptr = device_buffer;
            for (uint32_t c = 0; c < image_info.num_planes; ++c) {
                mtjpeg_image.channel[c] = ptr;
                mtjpeg_image.pitch[c] = image_info.plane_info[c].row_stride;
                ptr += mtjpeg_image.pitch[c] * image_info.plane_info[c].height;
            }

            if ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED ||
                    (image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_Y && image_info.num_planes == 1)) &&
                image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16) {
                mtjpeg_format = MTJPEG_OUTPUT_UNCHANGEDI_U16;
                batched_bitstreams.push_back(static_cast<const unsigned char*>(encoded_stream_data));
                batched_bitstreams_size.push_back(encoded_stream_data_size);
                batched_output.push_back(mtjpeg_image);
                batched_images.push_back(image);
            } else {
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
            }
        }

        if (batched_bitstreams.size() > 0) {
            // Synchronize with previous iteration
            XM_CHECK_CUDA(musaEventSynchronize(event_));

            XM_CHECK_MTJPEG(mtjpegDecodeBatchedInitialize(handle_, state_, batched_bitstreams.size(), 1, mtjpeg_format));

            XM_CHECK_MTJPEG(mtjpegDecodeBatched(handle_, state_, batched_bitstreams.data(), batched_bitstreams_size.data(),
                batched_output.data(), stream));

            XM_CHECK_CUDA(musaEventRecord(event_, stream));
        }

        for (auto* image : batched_images) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not decode lossless jpeg batch - " << e.info());
        for (int i = 0; i < batch_size; ++i) {
            images[i]->imageReady(images[i]->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        }
        return e.mtimgcodecStatus();
    }
}

} // namespace mtjpeg
