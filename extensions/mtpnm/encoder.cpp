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

#include <mtimgcodec.h>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "encoder.h"
#include "error_handling.h"
#include "log.h"

namespace mtpnm {

struct EncodeState
{
    struct Sample
    {
        mtimgcodecCodeStreamDesc_t* code_stream;
        mtimgcodecImageDesc_t* image;
        const mtimgcodecEncodeParams_t* params;
    };
    const char* plugin_id_;
    const mtimgcodecFrameworkDesc_t* framework_;
    std::vector<Sample> samples_;
};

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

    mtimgcodecStatus_t encode(
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image, const mtimgcodecEncodeParams_t* params, int thread_idx);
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
    const mtimgcodecFrameworkDesc_t* framework_;
    std::unique_ptr<EncodeState> encode_state_batch_;
    const mtimgcodecExecutionParams_t* exec_params_;
    std::string options_;
};

template <typename D, int SAMPLE_FORMAT = MTIMGCODEC_SAMPLEFORMAT_P_RGB>
static int write_pnm(mtimgcodecIoStreamDesc_t* io_stream, const D* chanR, size_t pitchR, const D* chanG, size_t pitchG, const D* chanB,
    size_t pitchB, const D* chanA, size_t pitchA, size_t width, size_t height, int num_components, uint8_t precision)
{
    size_t written_size;
    int red = 0;
    int green = 0;
    int blue = 0;
    int alpha = 0;
    std::stringstream ss{};
    if (num_components == 4) {
        ss << "P7\n";
        ss << "#mtImageCodec\n";
        ss << "WIDTH " << width << "\n";
        ss << "HEIGHT " << height << "\n";
        ss << "DEPTH " << num_components << "\n";
        ss << "MAXVAL " << (1 << precision) - 1 << "\n";
        ss << "TUPLTYPE RGB_ALPHA\n";
        ss << "ENDHDR\n";
    } else if (num_components == 1) {
        ss << "P5\n";
        ss << "#mtImageCodec\n";
        ss << width << " " << height << "\n";
        ss << (1 << precision) - 1 << "\n";
    } else {
        ss << "P6\n";
        ss << "#mtImageCodec\n";
        ss << width << " " << height << "\n";
        ss << (1 << precision) - 1 << "\n";
    }
    std::string header = ss.str();
    size_t length = header.size() + (precision / 8) * num_components * height * width;
    io_stream->reserve(io_stream->instance, length);
    io_stream->write(io_stream->instance, &written_size, static_cast<void*>(header.data()), header.size());

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            if (SAMPLE_FORMAT == MTIMGCODEC_SAMPLEFORMAT_P_RGB) {
                red = chanR[y * pitchR + x];
                if (num_components > 1) {
                    green = chanG[y * pitchG + x];
                    blue = chanB[y * pitchB + x];
                    if (num_components == 4) {
                        alpha = chanA[y * pitchA + x];
                    }
                }
            } else if (SAMPLE_FORMAT == MTIMGCODEC_SAMPLEFORMAT_I_RGB) {
                red = chanR[(y * pitchR + 3 * x)];
                if (num_components > 1) {
                    green = chanR[(y * pitchR + 3 * x) + 1];
                    blue = chanR[(y * pitchR + 3 * x) + 2];
                    if (num_components == 4) {
                        alpha = chanR[y * pitchR + x];
                    }
                }
            }
            if (precision == 8) {
                io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(red));
                if (num_components > 1) {
                    io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(green));
                    io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(blue));
                    if (num_components == 4) {
                        io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(alpha));
                    }
                }
            } else {
                io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(red >> 8));
                io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(red & 0xFF));
                if (num_components > 1) {
                    io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(green >> 8));
                    io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(green & 0xFF));
                    io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(blue >> 8));
                    io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(blue & 0xFF));
                    if (num_components == 4) {
                        io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(alpha >> 8));
                        io_stream->putc(io_stream->instance, &written_size, static_cast<unsigned char>(alpha & 0xFF));
                    }
                }
            }
        }
    }
    io_stream->flush(io_stream->instance);
    return 0;
}

MtPnmEncoderPlugin::MtPnmEncoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : encoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_ENCODER_DESC, sizeof(mtimgcodecEncoderDesc_t), NULL, this, plugin_id_, "pnm",
          MTIMGCODEC_BACKEND_KIND_CPU_ONLY, static_create, EncoderImpl::static_destroy, EncoderImpl::static_can_encode,
          EncoderImpl::static_encode_sample}
    , framework_(framework)
{
}

mtimgcodecEncoderDesc_t* MtPnmEncoderPlugin::getEncoderDesc()
{
    return &encoder_desc_;
}

mtimgcodecStatus_t MtPnmEncoderPlugin::create(
    mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "pnm_create_encoder");
        XM_CHECK_NULL(encoder);
        XM_CHECK_NULL(exec_params);
        *encoder = reinterpret_cast<mtimgcodecEncoder_t>(new EncoderImpl(plugin_id_, framework_, exec_params, options));
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create pnm encoder - " << e.what());
        return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    }
}

mtimgcodecStatus_t MtPnmEncoderPlugin::static_create(
    void* instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    auto handle = reinterpret_cast<MtPnmEncoderPlugin*>(instance);
    return handle->create(encoder, exec_params, options);
}

mtimgcodecStatus_t EncoderImpl::static_destroy(mtimgcodecEncoder_t encoder)
{
    try {
        XM_CHECK_NULL(encoder);
        auto handle = reinterpret_cast<EncoderImpl*>(encoder);
        delete handle;
    } catch (const std::runtime_error& e) {
        return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

EncoderImpl::EncoderImpl(
    const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : plugin_id_(plugin_id)
    , framework_(framework)
    , exec_params_(exec_params)
    , options_(options)
{
    encode_state_batch_ = std::make_unique<EncodeState>();
    encode_state_batch_->plugin_id_ = plugin_id_;
    encode_state_batch_->framework_ = framework_;
}

EncoderImpl::~EncoderImpl()
{
    MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "pnm_destroy_encoder");
}

mtimgcodecProcessingStatus_t EncoderImpl::canEncode(const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecImageDesc_t* image, const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;

    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "pnm_can_encode");
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        mtimgcodecImageInfo_t out_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        code_stream->getImageInfo(code_stream->instance, &out_image_info);

        if (strcmp(out_image_info.codec_name, "pnm") != 0) {
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "cannot encode because it is not pnm codec but " << out_image_info.codec_name);
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }

        if (image_info.color_spec != MTIMGCODEC_COLORSPEC_SRGB) {
            status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
        }
        if (image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_NONE) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }
        if (out_image_info.chroma_subsampling != MTIMGCODEC_SAMPLING_NONE) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }
        if ((image_info.sample_format != MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.sample_format != MTIMGCODEC_SAMPLEFORMAT_I_RGB)) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
        }
        if (((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.num_planes != 3)) ||
            ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_RGB) && (image_info.num_planes != 1))) {
            status |= MTIMGCODEC_PROCESSING_STATUS_NUM_PLANES_UNSUPPORTED;
        }

        for (uint32_t p = 0; p < image_info.num_planes; ++p) {
            if (image_info.plane_info[p].sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8 &&
                (image_info.plane_info[p].sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16)) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            }

            if (((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.plane_info[p].num_channels != 1)) ||
                ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_RGB) && (image_info.plane_info[p].num_channels != 3))) {
                status |= MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED;
            }
        }
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if pnm can encode - " << e.what());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
    return status;
}

mtimgcodecStatus_t EncoderImpl::encode(const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecImageDesc_t* image, const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "pnm_encode");
        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return ret;
        }
        
        unsigned char* host_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

        if (MTIMGCODEC_SAMPLEFORMAT_I_RGB == image_info.sample_format) {
            write_pnm<unsigned char, MTIMGCODEC_SAMPLEFORMAT_I_RGB>(code_stream->io_stream, host_buffer,
                image_info.plane_info[0].row_stride, NULL, 0, NULL, 0, NULL, 0, image_info.plane_info[0].width,
                image_info.plane_info[0].height, image_info.plane_info[0].num_channels,
                image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8 ? 8 : 16);
        } else if (MTIMGCODEC_SAMPLEFORMAT_P_RGB == image_info.sample_format) {
            write_pnm<unsigned char>(code_stream->io_stream, host_buffer, image_info.plane_info[0].row_stride,
                host_buffer + (size_t)image_info.plane_info[0].row_stride * (size_t)image_info.plane_info[0].height,
                image_info.plane_info[1].row_stride,
                host_buffer + (size_t)image_info.plane_info[0].row_stride * (size_t)image_info.plane_info[0].height +
                    image_info.plane_info[1].row_stride * image_info.plane_info[0].height,
                image_info.plane_info[2].row_stride, NULL, 0, image_info.plane_info[0].width, image_info.plane_info[0].height,
                image_info.num_planes, image_info.plane_info[0].sample_type == MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8 ? 8 : 16);
        } else {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED | MTIMGCODEC_PROCESSING_STATUS_FAIL);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not encode pnm code stream - " << e.what());
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

} // namespace mtpnm
