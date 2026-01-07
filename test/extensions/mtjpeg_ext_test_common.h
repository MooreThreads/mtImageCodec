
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

#pragma once

#include <fstream>

#include <gtest/gtest.h>

#include <extensions/mtjpeg/mtjpeg_ext.h>
#include <mtjpeg.h>
#include "common.h"
#include "parsers/jpeg.h"

namespace mtimgcodec { namespace test {

class MtJpegExtTestBase : public ExtensionTestBase
{
  public:
    virtual ~MtJpegExtTestBase() = default;

    virtual void SetUp()
    {
        ExtensionTestBase::SetUp();
        mtjpeg_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        mtjpeg_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        mtjpeg_extension_desc_.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_mtjpeg_extension_desc(&mtjpeg_extension_desc_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &mtjpeg_extension_, &mtjpeg_extension_desc_));

        mtimgcodecExtensionDesc_t jpeg_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_jpeg_parser_extension_desc(&jpeg_parser_extension_desc));
        mtimgcodecExtensionCreate(instance_, &jpeg_parser_extension_, &jpeg_parser_extension_desc);

        image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        jpeg_info_ = {MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
        image_info_.struct_next = &jpeg_info_;
    }

    virtual void TearDown()
    {
        TearDownCodecResources();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(jpeg_parser_extension_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(mtjpeg_extension_));
        ExtensionTestBase::TearDown();
    }

    mtimgcodecExtensionDesc_t mtjpeg_extension_desc_{};
    mtimgcodecExtension_t mtjpeg_extension_;
    mtimgcodecExtension_t jpeg_parser_extension_;
    mtimgcodecJpegImageInfo_t jpeg_info_;

};

constexpr bool is_interleaved(mtjpegOutputFormat_t format)
{
    if (format == MTJPEG_OUTPUT_RGBI || format == MTJPEG_OUTPUT_BGRI)
        return true;
    else
        return false;
}

constexpr bool is_planerRGB(mtjpegOutputFormat_t format)
{
    if (format == MTJPEG_OUTPUT_RGB || format == MTJPEG_OUTPUT_BGR)
        return true;
    else
        return false;
}

constexpr int format_to_num_components(mtjpegOutputFormat_t format, int num_planes)
{
    switch (format) {
    case MTJPEG_OUTPUT_RGBI:
    case MTJPEG_OUTPUT_BGRI:
    case MTJPEG_OUTPUT_BGR:
    case MTJPEG_OUTPUT_RGB:
    case MTJPEG_OUTPUT_YUV:
        return 3;
    case MTJPEG_OUTPUT_UNCHANGED:
        return num_planes;
    case MTJPEG_OUTPUT_Y:
        return 1;
    default:
        return 3;
    }
}

constexpr int format_to_num_planes(mtjpegOutputFormat_t format, int num_planes)
{
    switch (format) {
    case MTJPEG_OUTPUT_BGR:
    case MTJPEG_OUTPUT_RGB:
    case MTJPEG_OUTPUT_YUV:
        return 3;
    case MTJPEG_OUTPUT_UNCHANGED:
        return num_planes;
    case MTJPEG_OUTPUT_RGBI:
    case MTJPEG_OUTPUT_BGRI:
    case MTJPEG_OUTPUT_Y:
        return 1;
    default:
        return 3;
    }
}

class MtJpegTestBase
{
  public:
    virtual ~MtJpegTestBase() = default;

    virtual void SetUp()
    {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegCreateSimple(&mtjpeg_handle_));
#else
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegCreate(MTJPEG_BACKEND_DEFAULT, nullptr, &mtjpeg_handle_));
#endif
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecoderCreate(mtjpeg_handle_, backend_, &mtjpeg_decoder_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecoderStateCreate(mtjpeg_handle_, mtjpeg_decoder_, &mtjpeg_decode_state_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegBufferPinnedCreate(mtjpeg_handle_, NULL, &mtjpeg_pinned_buffer_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegBufferDeviceCreate(mtjpeg_handle_, NULL, &mtjpeg_device_buffer_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamCreate(mtjpeg_handle_, &mtjpeg_jpeg_stream_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecodeParamsCreate(mtjpeg_handle_, &mtjpeg_decode_params_));

        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegStateAttachPinnedBuffer(mtjpeg_decode_state_, mtjpeg_pinned_buffer_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegStateAttachDeviceBuffer(mtjpeg_decode_state_, mtjpeg_device_buffer_));

        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncoderStateCreate(mtjpeg_handle_, &mtjpeg_encode_state_, NULL));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncoderParamsCreate(mtjpeg_handle_, &mtjpeg_encode_params_, NULL));
    }

    virtual void TearDown()
    {
        if (mtjpeg_encode_params_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncoderParamsDestroy(mtjpeg_encode_params_));
            mtjpeg_encode_params_ = nullptr;
        }
        if (mtjpeg_encode_state_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncoderStateDestroy(mtjpeg_encode_state_));
            mtjpeg_encode_state_ = nullptr;
        }

        if (mtjpeg_decode_params_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecodeParamsDestroy(mtjpeg_decode_params_));
            mtjpeg_decode_params_ = nullptr;
        }
        if (mtjpeg_jpeg_stream_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamDestroy(mtjpeg_jpeg_stream_));
            mtjpeg_jpeg_stream_ = nullptr;
        }
        if (mtjpeg_pinned_buffer_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegBufferPinnedDestroy(mtjpeg_pinned_buffer_));
            mtjpeg_pinned_buffer_ = nullptr;
        }
        if (mtjpeg_device_buffer_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegBufferDeviceDestroy(mtjpeg_device_buffer_));
            mtjpeg_device_buffer_ = nullptr;
        }
        if (mtjpeg_decode_state_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStateDestroy(mtjpeg_decode_state_));
            mtjpeg_decode_state_ = nullptr;
        }
        if (mtjpeg_decoder_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecoderDestroy(mtjpeg_decoder_));
            mtjpeg_decoder_ = nullptr;
        }
        if (mtjpeg_handle_) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDestroy(mtjpeg_handle_));
            mtjpeg_handle_ = nullptr;
        }
    };

    inline static mtjpegHandle_t static_dummy_handle = nullptr;
    inline static mtjpegJpegState_t static_dummy_state = nullptr;

    static void SetUpTestSuite()
    {
        // instantiate dummy mtjpeg handles as a work around so that they initialize nvdecstilldecoder
        // this helps with the perf drop seen when DestroyDecoder is called for the last available HW decoder instance
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegCreateSimple(&static_dummy_handle));
#else
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegCreate(MTJPEG_BACKEND_DEFAULT, nullptr, &static_dummy_handle));
#endif
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStateCreate(static_dummy_handle, &static_dummy_state));
    }

    static void TearDownTestSuite()
    {
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStateDestroy(static_dummy_state));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDestroy(static_dummy_handle));
    }

    virtual void DecodeReference(const std::string& resources_dir, const std::string& file_name, mtimgcodecSampleFormat_t output_format,
        bool allow_cmyk, mtimgcodecImageInfo_t* cs_image_info = nullptr)
    {
        std::string file_path(resources_dir + '/' + file_name);
        auto mtimgcodec_to_mtjpeg_format = [](mtimgcodecSampleFormat_t mtimgcodec_format) -> mtjpegOutputFormat_t {
            switch (mtimgcodec_format) {
            case MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED:
                return MTJPEG_OUTPUT_UNCHANGED;
            case MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED:
                return MTJPEG_OUTPUT_UNCHANGED;
            case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
                return MTJPEG_OUTPUT_RGB;
            case MTIMGCODEC_SAMPLEFORMAT_I_RGB:
                return MTJPEG_OUTPUT_RGBI;
            case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
                return MTJPEG_OUTPUT_BGR;
            case MTIMGCODEC_SAMPLEFORMAT_I_BGR:
                return MTJPEG_OUTPUT_BGRI;
            case MTIMGCODEC_SAMPLEFORMAT_P_Y:
                return MTJPEG_OUTPUT_Y;
            case MTIMGCODEC_SAMPLEFORMAT_P_YUV:
                return MTJPEG_OUTPUT_YUV;
            default:
                return MTJPEG_OUTPUT_UNCHANGED;
            }
        };

        mtjpegOutputFormat_t jpeg_output_format = mtimgcodec_to_mtjpeg_format(output_format);
        std::ifstream input_stream(file_path.c_str(), std::ios::in | std::ios::binary | std::ios::ate);
        ASSERT_EQ(true, input_stream.is_open());
        std::streamsize file_size = input_stream.tellg();
        input_stream.seekg(0, std::ios::beg);
        std::vector<unsigned char> compressed_buffer(file_size);
        input_stream.read(reinterpret_cast<char*>(compressed_buffer.data()), file_size);
        ASSERT_EQ(true, input_stream.good());
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS,
            mtjpegJpegStreamParse(mtjpeg_handle_, compressed_buffer.data(), static_cast<size_t>(file_size), 0, 0, mtjpeg_jpeg_stream_));

        unsigned int nComponent = 0;
        mtjpegChromaSubsampling_t subsampling;
        unsigned int frame_width, frame_height;
        unsigned int widths[MTJPEG_MAX_COMPONENT];
        unsigned int heights[MTJPEG_MAX_COMPONENT];

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamGetFrameDimensions(mtjpeg_jpeg_stream_, &frame_width, &frame_height));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamGetComponentsNum(mtjpeg_jpeg_stream_, &nComponent));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamGetChromaSubsampling(mtjpeg_jpeg_stream_, &subsampling));
        for (unsigned int i = 0; i < nComponent; i++) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamGetComponentDimensions(mtjpeg_jpeg_stream_, i, &widths[i], &heights[i]));
        }

        mtjpegExifOrientation_t orientation_flag = MTJPEG_ORIENTATION_UNKNOWN;
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegJpegStreamGetExifOrientation(mtjpeg_jpeg_stream_, &orientation_flag));

        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecodeParamsSetExifOrientation(mtjpeg_decode_params_, orientation_flag));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecodeParamsSetOutputFormat(mtjpeg_decode_params_, jpeg_output_format));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecodeParamsSetAllowCMYK(mtjpeg_decode_params_, allow_cmyk));

        if (orientation_flag >= MTJPEG_ORIENTATION_TRANSPOSE) {
            std::swap(frame_width, frame_height);
        }
#else
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegDecodeParamsSetOutputFormat(mtjpeg_decode_params_, jpeg_output_format));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegGetImageInfo(mtjpeg_handle_, compressed_buffer.data(), file_size, (int*)&nComponent, &subsampling, (int*)widths, (int*)heights));
        frame_width = widths[0];
        frame_height = heights[0];
#endif

        unsigned int output_format_num_components = format_to_num_components(jpeg_output_format, nComponent);
        if (cs_image_info) {
            cs_image_info->num_planes = format_to_num_planes(jpeg_output_format, nComponent);
            for (unsigned int i = 0; i < cs_image_info->num_planes; i++) {
                cs_image_info->plane_info[i].width = widths[i];
                cs_image_info->plane_info[i].height = heights[i];
                cs_image_info->plane_info[i].row_stride = widths[i];
            }
        }

        float output_format_size = 1.0f;
        if (jpeg_output_format == MTJPEG_OUTPUT_YUV || jpeg_output_format == MTJPEG_OUTPUT_Y || jpeg_output_format == MTJPEG_OUTPUT_UNCHANGED)
        {
            switch (subsampling)
            {
            case 1:
            case 3:
                output_format_size = 2.0f / 3.0f;
                break;
            case 2:
                output_format_size = 0.5f;
                break;
            case 6:
                output_format_size = 1.0f / 3.0f;
                break;
            default:
                break;
            }
        }

        output_format_size = (output_format_num_components == 1) ? 1.0f : output_format_size;

        unsigned char* pBuffer = NULL;
        size_t buffer_size = frame_width * frame_height * output_format_num_components * output_format_size;
        ASSERT_EQ(musaSuccess, musaMalloc(reinterpret_cast<void**>(&pBuffer), buffer_size));
        std::unique_ptr<std::remove_pointer<void*>::type, decltype(&musaFree)> pBuffer_raii(
                        pBuffer, &musaFree);
        mtjpegImage_t imgdesc;
        auto plane_buf = pBuffer;
        for (unsigned int i = 0; i < output_format_num_components; i++) {
            imgdesc.channel[i] = plane_buf;
            imgdesc.pitch[i] = (unsigned int)(is_interleaved(jpeg_output_format) ? frame_width * 3 : is_planerRGB(jpeg_output_format) ? widths[0] : widths[i]);
            plane_buf += is_planerRGB(jpeg_output_format) ? widths[0] * heights[0] : widths[i] * heights[i];
        }

        musaDeviceSynchronize();
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS,
            mtjpegDecodeJpegHost(mtjpeg_handle_, mtjpeg_decoder_, mtjpeg_decode_state_, mtjpeg_decode_params_, mtjpeg_jpeg_stream_));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS,
            mtjpegDecodeJpegTransferToDevice(mtjpeg_handle_, mtjpeg_decoder_, mtjpeg_decode_state_, mtjpeg_jpeg_stream_, NULL));
        mtjpegDecodeJpegDevice(mtjpeg_handle_, mtjpeg_decoder_, mtjpeg_decode_state_, &imgdesc, NULL);
        musaDeviceSynchronize();

        ref_buffer_.resize(buffer_size);
        ASSERT_EQ(musaSuccess, musaMemcpy(reinterpret_cast<void*>(ref_buffer_.data()), reinterpret_cast<void*>(pBuffer), buffer_size,
                                   ::musaMemcpyDeviceToHost));
    }

    virtual void EncodeReference(const mtimgcodecImageInfo_t& input_image_info, const mtimgcodecEncodeParams_t& params,
        const mtimgcodecJpegEncodeParams_t& jpeg_enc_params, const mtimgcodecImageInfo_t& output_image_info,
        const mtimgcodecJpegImageInfo_t& out_jpeg_image_info, std::vector<unsigned char>* out_buffer)
    {
        auto assert_cudaFree = [](void *devPtr) {
            ASSERT_EQ(musaSuccess, musaFree(devPtr));
        };

        auto mtimgcodec2mtjpeg_css = [](mtimgcodecChromaSubsampling_t mtimgcodec_css) -> mtjpegChromaSubsampling_t {
            switch (mtimgcodec_css) {
            case MTIMGCODEC_SAMPLING_UNSUPPORTED:
                return MTJPEG_CSS_UNKNOWN;
            case MTIMGCODEC_SAMPLING_444:
                return MTJPEG_CSS_444;
            case MTIMGCODEC_SAMPLING_422:
                return MTJPEG_CSS_422;
            case MTIMGCODEC_SAMPLING_420:
                return MTJPEG_CSS_420;
            case MTIMGCODEC_SAMPLING_440:
                return MTJPEG_CSS_440;
            case MTIMGCODEC_SAMPLING_411:
                return MTJPEG_CSS_411;
            case MTIMGCODEC_SAMPLING_410:
                return MTJPEG_CSS_410;
            case MTIMGCODEC_SAMPLING_GRAY:
                return MTJPEG_CSS_GRAY;
            case MTIMGCODEC_SAMPLING_410V:
                return MTJPEG_CSS_410V;
            default:
                return MTJPEG_CSS_UNKNOWN;
            }
        };

        auto mtimgcodec2mtjpeg_encoding = [](mtimgcodecJpegEncoding_t mtimgcodec_encoding) -> mtjpegJpegEncoding_t {
            switch (mtimgcodec_encoding) {
            case MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT:
                return MTJPEG_ENCODING_BASELINE_DCT;
            case MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN:
                return MTJPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN;
            case MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN:
                return MTJPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN;
            default:
                return MTJPEG_ENCODING_UNKNOWN;
            }
        };

        auto mtimgcodec2mtjpeg_format = [](mtimgcodecSampleFormat_t mtimgcodec_format) -> mtjpegInputFormat_t {
            switch (mtimgcodec_format) {
            case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
                return MTJPEG_INPUT_RGB;
            case MTIMGCODEC_SAMPLEFORMAT_I_RGB:
                return MTJPEG_INPUT_RGBI;
            case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
                return MTJPEG_INPUT_BGR;
            case MTIMGCODEC_SAMPLEFORMAT_I_BGR:
                return MTJPEG_INPUT_BGRI;
            default:
                return MTJPEG_INPUT_RGB;
            }
        };

        auto is_interleaved = [](mtjpegInputFormat_t format) -> bool {
            return format == MTJPEG_INPUT_RGBI || format == MTJPEG_INPUT_BGRI;
        };

        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncoderParamsSetQuality(mtjpeg_encode_params_, params.quality, NULL));
        ASSERT_EQ(
            MTJPEG_STATUS_SUCCESS, mtjpegEncoderParamsSetOptimizedHuffman(mtjpeg_encode_params_, jpeg_enc_params.optimized_huffman, NULL));
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS,
            mtjpegEncoderParamsSetSamplingFactors(mtjpeg_encode_params_, mtimgcodec2mtjpeg_css(output_image_info.chroma_subsampling), NULL));
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_PATCH >= 3)
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS,
            mtjpegEncoderParamsSetEncoding(mtjpeg_encode_params_, mtimgcodec2mtjpeg_encoding(out_jpeg_image_info.encoding), NULL));
#endif
        auto input_format = mtimgcodec2mtjpeg_format(input_image_info.sample_format);

        unsigned char* dev_buffer = nullptr;
        ASSERT_EQ(musaSuccess, musaMalloc((void**)&dev_buffer, input_image_info.buffer_size));
        std::unique_ptr<std::remove_pointer<void*>::type, decltype(assert_cudaFree)> dev_buffer_raii(
                        dev_buffer, assert_cudaFree);
        ASSERT_EQ(musaSuccess, musaMemcpy(dev_buffer, input_image_info.buffer, input_image_info.buffer_size, musaMemcpyHostToDevice));

        mtjpegImage_t img_desc;
        auto plane_buf = dev_buffer;
        for (unsigned int i = 0; i < input_image_info.num_planes; i++) {
            img_desc.channel[i] = plane_buf;
            img_desc.pitch[i] = (unsigned int)(is_interleaved(input_format) ? input_image_info.plane_info[0].width * 3 : input_image_info.plane_info[i].width);
            plane_buf += input_image_info.plane_info[i].width * input_image_info.plane_info[i].height;
        }

        if (MTIMGCODEC_SAMPLEFORMAT_P_Y == input_image_info.sample_format || MTIMGCODEC_SAMPLEFORMAT_P_YUV == input_image_info.sample_format) {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncodeYUV(mtjpeg_handle_, mtjpeg_encode_state_, mtjpeg_encode_params_, &img_desc,
                                                 mtimgcodec2mtjpeg_css(input_image_info.chroma_subsampling),
                                                 input_image_info.plane_info[0].width, input_image_info.plane_info[0].height, NULL));
        } else {
            ASSERT_EQ(MTJPEG_STATUS_SUCCESS,
                mtjpegEncodeImage(mtjpeg_handle_, mtjpeg_encode_state_, mtjpeg_encode_params_, &img_desc, input_format,
                    input_image_info.plane_info[0].width, input_image_info.plane_info[0].height, NULL));
        }

        size_t length;
        ASSERT_EQ(MTJPEG_STATUS_SUCCESS, mtjpegEncodeRetrieveBitstream(mtjpeg_handle_, mtjpeg_encode_state_, NULL, &length, NULL));
        out_buffer->resize(length);
        ASSERT_EQ(
            MTJPEG_STATUS_SUCCESS, mtjpegEncodeRetrieveBitstream(mtjpeg_handle_, mtjpeg_encode_state_, out_buffer->data(), &length, NULL));
    }

    mtjpegBackend_t backend_ = MTJPEG_BACKEND_DEFAULT;
    mtjpegHandle_t mtjpeg_handle_ = nullptr;
    mtjpegJpegDecoder_t mtjpeg_decoder_ = nullptr;
    mtjpegBufferPinned_t mtjpeg_pinned_buffer_ = nullptr;
    mtjpegBufferDevice_t mtjpeg_device_buffer_ = nullptr;
    mtjpegJpegState_t mtjpeg_decode_state_ = nullptr;
    mtjpegJpegStream_t mtjpeg_jpeg_stream_ = nullptr;
    mtjpegDecodeParams_t mtjpeg_decode_params_ = nullptr;
    mtjpegImage_t decoded_image_;
    std::vector<unsigned char> ref_buffer_;

    mtjpegEncoderState_t mtjpeg_encode_state_ = nullptr;
    mtjpegEncoderParams_t mtjpeg_encode_params_ = nullptr;
};
}} // namespace mtimgcodec::test
