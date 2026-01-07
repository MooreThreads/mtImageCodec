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

#include "decoder.h"
#include <musa_runtime_api.h>
#include <mtimgcodec.h>
#include <cassert>
#include <cstring>
#include <memory>
#include <nvtx3/nvtx3.hpp>
#include <vector>
#include "error_handling.h"
#include "log.h"

namespace mtbmp {

struct DecoderImpl
{
    DecoderImpl(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params);
    ~DecoderImpl();

    static mtimgcodecStatus_t static_destroy(mtimgcodecDecoder_t decoder);

    mtimgcodecProcessingStatus_t canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecDecodeParams_t* params, int thread_idx);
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

    mtimgcodecStatus_t decode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecStatus_t static_decode_sample(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<DecoderImpl*>(decoder);
            return handle->decode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            ;
        }
    }

    const char* plugin_id_;
    const mtimgcodecFrameworkDesc_t* framework_;
    const mtimgcodecExecutionParams_t* exec_params_;
};

MtBmpDecoderPlugin::MtBmpDecoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : decoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC, sizeof(mtimgcodecDecoderDesc_t), NULL, this, plugin_id_, "bmp",
          MTIMGCODEC_BACKEND_KIND_CPU_ONLY, static_create, DecoderImpl::static_destroy, DecoderImpl::static_can_decode,
          DecoderImpl::static_decode_sample, nullptr, nullptr}
    , framework_(framework)
{
}

mtimgcodecDecoderDesc_t* MtBmpDecoderPlugin::getDecoderDesc()
{
    return &decoder_desc_;
}

mtimgcodecProcessingStatus_t DecoderImpl::canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    (void)thread_idx;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "can_decode ");
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        mtimgcodecImageInfo_t cs_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        code_stream->getImageInfo(code_stream->instance, &cs_image_info);

        bool is_bmp = strcmp(cs_image_info.codec_name, "bmp") == 0;
        if (!is_bmp)
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;

        mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;

        if (params->enable_roi)
            status |= MTIMGCODEC_PROCESSING_STATUS_ROI_UNSUPPORTED;

        if (image_info.color_spec != MTIMGCODEC_COLORSPEC_SRGB) {
            status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
        }
        if (image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_NONE) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }
        if ((image_info.sample_format != MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.sample_format != MTIMGCODEC_SAMPLEFORMAT_I_RGB)) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
        }
        if ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.num_planes != 3)) {
            status |= MTIMGCODEC_PROCESSING_STATUS_NUM_PLANES_UNSUPPORTED;
        }

        if ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_RGB) && (image_info.num_planes != 1)) {
            status |= MTIMGCODEC_PROCESSING_STATUS_NUM_PLANES_UNSUPPORTED;
        }

        for (uint32_t p = 0; p < image_info.num_planes; ++p) {
            if (image_info.plane_info[p].sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            }

            if ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.plane_info[p].num_channels != 1)) {
                status |= MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED;
            }

            if ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_RGB) && (image_info.plane_info[p].num_channels != 3)) {
                status |= MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED;
            }
        }
        return status;
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if mtbmp can decode - " << e.what());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
}

DecoderImpl::DecoderImpl(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params)
    : plugin_id_(plugin_id)
    , framework_(framework)
    , exec_params_(exec_params)
{
}

mtimgcodecStatus_t MtBmpDecoderPlugin::create(
    mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtbmp_create");
        XM_CHECK_NULL(decoder);
        XM_CHECK_NULL(exec_params);
        *decoder = reinterpret_cast<mtimgcodecDecoder_t>(new DecoderImpl(plugin_id_, framework_, exec_params));
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtbmp decoder - " << e.what());
        return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t MtBmpDecoderPlugin::static_create(
    void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    auto handle = reinterpret_cast<MtBmpDecoderPlugin*>(instance);
    return handle->create(decoder, exec_params, options);
}

DecoderImpl::~DecoderImpl()
{
    MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtbmp_destroy");
}

mtimgcodecStatus_t DecoderImpl::static_destroy(mtimgcodecDecoder_t decoder)
{
    try {
        auto handle = reinterpret_cast<DecoderImpl*>(decoder);
        delete handle;
    } catch (const std::runtime_error& e) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t DecoderImpl::decode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    (void)thread_idx;

    assert(code_stream->io_stream);
    void* encoded_stream_data_raw = nullptr;
    uint8_t* encoded_stream_data = nullptr;
    size_t encoded_stream_data_size = 0;
    if (code_stream->io_stream->size(code_stream->io_stream->instance, &encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
    if (code_stream->io_stream->map(code_stream->io_stream->instance, &encoded_stream_data_raw, 0, encoded_stream_data_size) !=
        MTIMGCODEC_STATUS_SUCCESS) {
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
    encoded_stream_data = static_cast<uint8_t*>(encoded_stream_data_raw);
    assert(encoded_stream_data != nullptr);
    assert(encoded_stream_data_size > 0);

    static constexpr int kHeaderStart = 14;
    code_stream->io_stream->seek(code_stream->io_stream->instance, kHeaderStart, SEEK_SET);
    assert(encoded_stream_data_size >= kHeaderStart + sizeof(uint32_t));
    uint32_t header_size = *reinterpret_cast<const uint32_t*>(encoded_stream_data + kHeaderStart);

    try {
        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return ret;
        }

        unsigned char* host_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

        if (image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_RGB) {
            for (size_t p = 0; p < image_info.num_planes; p++) {
                for (size_t y = 0; y < image_info.plane_info[p].height; y++) {
                    for (size_t x = 0; x < image_info.plane_info[p].width; x++) {
                        host_buffer[(image_info.num_planes - p - 1) * image_info.plane_info[p].height * image_info.plane_info[p].width +
                                    (image_info.plane_info[p].height - y - 1) * image_info.plane_info[p].width + x] =
                            encoded_stream_data[kHeaderStart + header_size +
                                                     image_info.num_planes * (y * image_info.plane_info[p].width + x) + p];
                    }
                }
            }
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
            return MTIMGCODEC_STATUS_SUCCESS;
        } else if (image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_RGB) {
            for (size_t c = 0; c < image_info.plane_info[0].num_channels; c++) {
                for (size_t y = 0; y < image_info.plane_info[0].height; y++) {
                    for (size_t x = 0; x < image_info.plane_info[0].width; x++) {
                        auto src_idx = kHeaderStart + header_size +
                                       image_info.plane_info[0].num_channels * (y * image_info.plane_info[0].width + x) + c;
                        auto dst_idx = (image_info.plane_info[0].height - y - 1) * image_info.plane_info[0].width *
                                           image_info.plane_info[0].num_channels +
                                       x * image_info.plane_info[0].num_channels + (image_info.plane_info[0].num_channels - c - 1);
                        host_buffer[dst_idx] = encoded_stream_data[src_idx];
                    }
                }
            }
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
            return MTIMGCODEC_STATUS_SUCCESS;
        } else {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not decode bmp code stream - " << e.what());
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

} // namespace mtbmp
