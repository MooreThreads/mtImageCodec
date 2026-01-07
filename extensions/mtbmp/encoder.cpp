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
#include <string>
#include <vector>

#include <nvtx3/nvtx3.hpp>

#include "error_handling.h"
#include "log.h"
#include "encoder.h"

namespace mtbmp {

template <typename D, int SAMPLE_FORMAT = MTIMGCODEC_SAMPLEFORMAT_P_RGB>
int writeBMP(const mtimgcodecFrameworkDesc_t* framework, const char* plugin_id, mtimgcodecIoStreamDesc_t* io_stream, const D* chanR,
    size_t pitchR, const D* chanG, size_t pitchG, const D* chanB, size_t pitchB, int width, int height, uint8_t precision, bool verbose)
{

    unsigned int headers[13];
    int extrabytes;
    int paddedsize;
    int x;
    int y;
    int n;
    int red, green, blue;

    extrabytes = 4 - ((width * 3) % 4); // How many bytes of padding to add to each
    // horizontal line - the size of which must
    // be a multiple of 4 bytes.
    if (extrabytes == 4)
        extrabytes = 0;

    paddedsize = ((width * 3) + extrabytes) * height;

    headers[0] = paddedsize + 54; // bfSize (whole file size)
    headers[1] = 0;               // bfReserved (both)
    headers[2] = 54;              // bfOffbits
    headers[3] = 40;              // biSize
    headers[4] = width;           // biWidth
    headers[5] = height;          // biHeight

    headers[7] = 0;               // biCompression
    headers[8] = paddedsize;      // biSizeImage
    headers[9] = 0;               // biXPelsPerMeter
    headers[10] = 0;              // biYPelsPerMeter
    headers[11] = 0;              // biClrUsed
    headers[12] = 0;              // biClrImportant

    size_t written_size;
    std::string bm("BM");
    size_t length = 2 /*BM*/ + sizeof(headers) + paddedsize;
    io_stream->reserve(io_stream->instance, length);

    io_stream->write(io_stream->instance, &written_size, static_cast<void*>(bm.data()), 2);

    for (n = 0; n <= 5; n++) {
        io_stream->putc(io_stream->instance, &written_size, headers[n] & 0x000000FF);
        io_stream->putc(io_stream->instance, &written_size, (headers[n] & 0x0000FF00) >> 8);
        io_stream->putc(io_stream->instance, &written_size, (headers[n] & 0x00FF0000) >> 16);
        io_stream->putc(io_stream->instance, &written_size, (headers[n] & (unsigned int)0xFF000000) >> 24);
    }

    // These next 4 characters are for the biPlanes and biBitCount fields.
    io_stream->putc(io_stream->instance, &written_size, 1);
    io_stream->putc(io_stream->instance, &written_size, 0);
    io_stream->putc(io_stream->instance, &written_size, 24);
    io_stream->putc(io_stream->instance, &written_size, 0);

    for (n = 7; n <= 12; n++) {
        io_stream->putc(io_stream->instance, &written_size, headers[n] & 0x000000FF);
        io_stream->putc(io_stream->instance, &written_size, (headers[n] & 0x0000FF00) >> 8);
        io_stream->putc(io_stream->instance, &written_size, (headers[n] & 0x00FF0000) >> 16);
        io_stream->putc(io_stream->instance, &written_size, (headers[n] & (unsigned int)0xFF000000) >> 24);
    }

    if (verbose && precision > 8) {
        MTIMGCODEC_LOG_WARNING(framework, plugin_id, "BMP write - truncating " << (int)precision << " bit data to 8 bit");
    }

    //
    // Headers done, now write the data...
    //
    for (y = height - 1; y >= 0; y--) // BMP image format is written from bottom to top...
    {
        for (x = 0; x <= width - 1; x++) {

            if (SAMPLE_FORMAT == MTIMGCODEC_SAMPLEFORMAT_P_RGB) {
                red = chanR[y * pitchR + x];
                green = chanG[y * pitchG + x];
                blue = chanB[y * pitchB + x];
            } else if (SAMPLE_FORMAT == MTIMGCODEC_SAMPLEFORMAT_I_RGB) {
                red = chanR[(y * pitchR + 3 * x)];
                green = chanR[(y * pitchR + 3 * x) + 1];
                blue = chanR[(y * pitchR + 3 * x) + 2];
            }
            int scale = precision - 8;
            if (scale > 0) {
                red = ((red >> scale) + ((red >> (scale - 1)) % 2));
                green = ((green >> scale) + ((green >> (scale - 1)) % 2));
                blue = ((blue >> scale) + ((blue >> (scale - 1)) % 2));
            }

            if (red > 255)
                red = 255;
            if (red < 0)
                red = 0;
            if (green > 255)
                green = 255;
            if (green < 0)
                green = 0;
            if (blue > 255)
                blue = 255;
            if (blue < 0)
                blue = 0;
            // Also, it's written in (b,g,r) format...

            io_stream->putc(io_stream->instance, &written_size, blue);
            io_stream->putc(io_stream->instance, &written_size, green);
            io_stream->putc(io_stream->instance, &written_size, red);
        }
        if (extrabytes) // See above - BMP lines must be of lengths divisible by 4.
        {
            for (n = 1; n <= extrabytes; n++) {
                io_stream->putc(io_stream->instance, &written_size, 0);
            }
        }
    }
    io_stream->flush(io_stream->instance);
    return 0;
}

struct EncodeState
{
    EncodeState(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework)
        : plugin_id_(plugin_id)
        , framework_(framework)
    {
    }
    ~EncodeState() = default;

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
        const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params);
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
    const mtimgcodecFrameworkDesc_t* framework_;
    const mtimgcodecExecutionParams_t* exec_params_;
    std::unique_ptr<EncodeState> encode_state_batch_;
};

MtBmpEncoderPlugin::MtBmpEncoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : encoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_ENCODER_DESC, sizeof(mtimgcodecEncoderDesc_t), NULL, this, plugin_id_, "bmp",
          MTIMGCODEC_BACKEND_KIND_CPU_ONLY, static_create, EncoderImpl::static_destroy, EncoderImpl::static_can_encode,
          EncoderImpl::static_encode_sample}
    , framework_(framework)
{
}

mtimgcodecEncoderDesc_t* MtBmpEncoderPlugin::getEncoderDesc()
{
    return &encoder_desc_;
}

mtimgcodecProcessingStatus_t EncoderImpl::canEncode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image, 
    const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtbmp_can_encode");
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

        if (strcmp(out_image_info.codec_name, "bmp") != 0) {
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
            if (image_info.plane_info[p].sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            }

            if (((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_RGB) && (image_info.plane_info[p].num_channels != 1)) ||
                ((image_info.sample_format == MTIMGCODEC_SAMPLEFORMAT_I_RGB) && (image_info.plane_info[p].num_channels != 3))) {
                status |= MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED;
            }
        }
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if mtbmp can encode - " << e.what());
        return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    }
    return status;
}

EncoderImpl::EncoderImpl(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params)
    : plugin_id_(plugin_id)
    , framework_(framework)
    , exec_params_(exec_params)
{
    encode_state_batch_ = std::make_unique<EncodeState>(plugin_id_, framework_);
}

mtimgcodecStatus_t MtBmpEncoderPlugin::create(
    mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtbmp_create");
        XM_CHECK_NULL(encoder);
        XM_CHECK_NULL(exec_params);
        *encoder = reinterpret_cast<mtimgcodecEncoder_t>(new EncoderImpl(plugin_id_, framework_, exec_params));
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtbmp encoder - " << e.what());
        return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t MtBmpEncoderPlugin::static_create(
    void* instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    auto handle = reinterpret_cast<MtBmpEncoderPlugin*>(instance);
    return handle->create(encoder, exec_params, options);
}

EncoderImpl::~EncoderImpl()
{
    MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtbmp_destroy");
}

mtimgcodecStatus_t EncoderImpl::static_destroy(mtimgcodecEncoder_t encoder)
{
    try {
        auto handle = reinterpret_cast<EncoderImpl*>(encoder);
        delete handle;
    } catch (const std::runtime_error& e) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t EncoderImpl::encode(const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecImageDesc_t* image,
    const mtimgcodecEncodeParams_t* params, int thread_idx)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtbmp_encoder_encode");

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return ret;
        }

        unsigned char* host_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

        if (MTIMGCODEC_SAMPLEFORMAT_I_RGB == image_info.sample_format) {
            writeBMP<unsigned char, MTIMGCODEC_SAMPLEFORMAT_I_RGB>(framework_, plugin_id_, code_stream->io_stream, host_buffer,
                image_info.plane_info[0].row_stride, NULL, 0, NULL, 0, image_info.plane_info[0].width, image_info.plane_info[0].height, 8,
                true);
        } else {
            writeBMP<unsigned char>(framework_, plugin_id_, code_stream->io_stream, host_buffer, image_info.plane_info[0].row_stride,
                host_buffer + image_info.plane_info[0].row_stride * image_info.plane_info[0].height, image_info.plane_info[1].row_stride,
                host_buffer + +image_info.plane_info[0].row_stride * image_info.plane_info[0].height +
                    image_info.plane_info[1].row_stride * image_info.plane_info[0].height,
                image_info.plane_info[2].row_stride, image_info.plane_info[0].width, image_info.plane_info[0].height, 8, true);
        }
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const std::runtime_error& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not encode bmp code stream - " << e.what());
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

} // namespace mtbmp
