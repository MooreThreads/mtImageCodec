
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

#include <extensions/mtjpeg2k/mtjpeg2k_ext.h>
#include <mtjpeg2k.h>

#include "common.h"
#include "parsers/jpeg2k.h"

namespace mtimgcodec { namespace test {

class MtJpeg2kExtTestBase : public ExtensionTestBase
{
  public:
    virtual ~MtJpeg2kExtTestBase() = default;

    virtual void SetUp()
    {
        ExtensionTestBase::SetUp();
        mtjpeg2k_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        mtjpeg2k_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        mtjpeg2k_extension_desc_.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_mtjpeg2k_extension_desc(&mtjpeg2k_extension_desc_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &mtjpeg2k_extension_, &mtjpeg2k_extension_desc_));

        mtimgcodecExtensionDesc_t jpeg2k_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_jpeg2k_parser_extension_desc(&jpeg2k_parser_extension_desc));
        mtimgcodecExtensionCreate(instance_, &jpeg2k_parser_extension_, &jpeg2k_parser_extension_desc);

        image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    }

    virtual void TearDown()
    {
        TearDownCodecResources();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(jpeg2k_parser_extension_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(mtjpeg2k_extension_));
        ExtensionTestBase::TearDown();
    }

    mtimgcodecExtensionDesc_t mtjpeg2k_extension_desc_{};
    mtimgcodecExtension_t mtjpeg2k_extension_;
    mtimgcodecExtension_t jpeg2k_parser_extension_;
};

class MtJpeg2kTestBase
{
  public:
    virtual ~MtJpeg2kTestBase() = default;

    virtual void SetUp()
    {
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kCreateSimple(&mtjpeg2k_handle_));
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kDecodeStateCreate(mtjpeg2k_handle_, &mtjpeg2k_decode_state_));
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kStreamCreate(&mtjpeg2k_stream_));
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kDecodeParamsCreate(&mtjpeg2k_decode_params_));

        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncoderCreateSimple(&mtjpeg2k_encoder_handle_));
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncodeStateCreate(mtjpeg2k_encoder_handle_, &mtjpeg2k_encode_state_));
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncodeParamsCreate(&mtjpeg2k_encode_params_));
    }

    virtual void TearDown()
    {
        if (mtjpeg2k_encode_params_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncodeParamsDestroy(mtjpeg2k_encode_params_));
            mtjpeg2k_encode_params_ = nullptr;
        }
        if (mtjpeg2k_encode_state_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncodeStateDestroy(mtjpeg2k_encode_state_));
            mtjpeg2k_encode_state_ = nullptr;
        }
        if (mtjpeg2k_encoder_handle_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncoderDestroy(mtjpeg2k_encoder_handle_));
            mtjpeg2k_encoder_handle_ = nullptr;
        }
        if (mtjpeg2k_decode_params_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kDecodeParamsDestroy(mtjpeg2k_decode_params_));
            mtjpeg2k_decode_params_ = nullptr;
        }
        if (mtjpeg2k_stream_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kStreamDestroy(mtjpeg2k_stream_));
            mtjpeg2k_stream_ = nullptr;
        }
        if (mtjpeg2k_decode_state_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kDecodeStateDestroy(mtjpeg2k_decode_state_));
            mtjpeg2k_decode_state_ = nullptr;
        }
        if (mtjpeg2k_handle_) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kDestroy(mtjpeg2k_handle_));
            mtjpeg2k_handle_ = nullptr;
        }
    };

    virtual void DecodeReference(const std::string& resources_dir, const std::string& file_name, mtimgcodecSampleFormat_t output_format,
        bool enable_color_convert, mtimgcodecImageInfo_t* cs_image_info = nullptr)
    {
        std::string file_path(resources_dir + '/' + file_name);
        std::ifstream input_stream(file_path.c_str(), std::ios::in | std::ios::binary | std::ios::ate);
        ASSERT_EQ(true, input_stream.is_open());
        std::streamsize file_size = input_stream.tellg();
        input_stream.seekg(0, std::ios::beg);
        std::vector<unsigned char> compressed_buffer(file_size);
        input_stream.read(reinterpret_cast<char*>(compressed_buffer.data()), file_size);
        ASSERT_EQ(true, input_stream.good());

        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS,
            mtjpeg2kStreamParse(mtjpeg2k_handle_, compressed_buffer.data(), static_cast<size_t>(file_size), 0, 0, mtjpeg2k_stream_));

        mtjpeg2kImageInfo_t image_info;
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kStreamGetImageInfo(mtjpeg2k_stream_, &image_info));

        std::vector<mtjpeg2kImageComponentInfo_t> image_comp_info(image_info.num_components);
        for (uint32_t c = 0; c < image_info.num_components; c++) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kStreamGetImageComponentInfo(mtjpeg2k_stream_, &image_comp_info[c], c));
        }
        mtjpeg2kImage_t decoded_image;
        int bytes_per_element = 1;
        if (image_comp_info[0].precision > 8 && image_comp_info[0].precision <= 16) {
            bytes_per_element = 2;
            decoded_image.pixel_type = image_comp_info[0].sgn ? MTJPEG2K_UINT16 : MTJPEG2K_INT16;
        } else if (image_comp_info[0].precision == 8) {
            bytes_per_element = 1;
            decoded_image.pixel_type = MTJPEG2K_UINT8;
        } else {
            ASSERT_EQ(false, true); //Unsupported precision
        }
        if (cs_image_info) {
            cs_image_info->plane_info[0].width = image_info.image_width;
            cs_image_info->plane_info[0].height = image_info.image_height;
            switch (decoded_image.pixel_type)
            {
            case MTJPEG2K_UINT16:
                cs_image_info->plane_info[0].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16;
                break;
            case MTJPEG2K_INT16:
                cs_image_info->plane_info[0].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_INT16;
                break;
            case MTJPEG2K_UINT8:  // fall-through
            default:
                cs_image_info->plane_info[0].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8;
                break;
            }
            cs_image_info->plane_info[0].precision = image_comp_info[0].precision;
        }
        unsigned char* pBuffer = NULL;
        size_t buffer_size = image_info.image_width * image_info.image_height * bytes_per_element * image_info.num_components;
        ASSERT_EQ(musaSuccess, musaMalloc(reinterpret_cast<void**>(&pBuffer), buffer_size));
        std::unique_ptr<std::remove_pointer<void*>::type, decltype(&musaFree)> pBuffer_raii(
                        pBuffer, &musaFree);

        std::vector<unsigned char*> decode_output(image_info.num_components);
        std::vector<size_t> decode_output_pitch(image_info.num_components);
        for (uint32_t c = 0; c < image_info.num_components; c++) {
            decode_output[c] = pBuffer + c * image_info.image_width * image_info.image_height * bytes_per_element;
            decode_output_pitch[c] = image_info.image_width * bytes_per_element;
        }

        decoded_image.pixel_data = (void**)decode_output.data();
        decoded_image.pitch_in_bytes = decode_output_pitch.data();
        decoded_image.num_components = image_info.num_components;

        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kDecodeParamsSetRGBOutput(mtjpeg2k_decode_params_, enable_color_convert));

        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS,
            mtjpeg2kDecodeImage(mtjpeg2k_handle_, mtjpeg2k_decode_state_, mtjpeg2k_stream_, mtjpeg2k_decode_params_, &decoded_image, 0));
        ASSERT_EQ(musaSuccess, musaDeviceSynchronize());

        ref_buffer_.resize(buffer_size);
        ASSERT_EQ(musaSuccess, musaMemcpy(reinterpret_cast<void*>(ref_buffer_.data()), reinterpret_cast<void*>(pBuffer), buffer_size,
                                   ::musaMemcpyDeviceToHost));
    }

    virtual void EncodeReference(const mtimgcodecImageInfo_t& input_image_info, const mtimgcodecEncodeParams_t& params,
        const mtimgcodecJpeg2kEncodeParams_t& jpeg2k_enc_params, const mtimgcodecImageInfo_t& output_image_info,
        std::vector<unsigned char>* out_buffer)
    {
        auto assert_cudaFree = [](void *devPtr) {
            ASSERT_EQ(musaSuccess, musaFree(devPtr));
        };

        constexpr auto mtimgcodec2mtjpeg2k_prog_order = [](mtimgcodecJpeg2kProgOrder_t mtimgcodec_prog_order) -> mtjpeg2kProgOrder {
            switch (mtimgcodec_prog_order) {
            case MTIMGCODEC_JPEG2K_PROG_ORDER_LRCP:
                return MTJPEG2K_LRCP;
            case MTIMGCODEC_JPEG2K_PROG_ORDER_RLCP:
                return MTJPEG2K_RLCP;
            case MTIMGCODEC_JPEG2K_PROG_ORDER_RPCL:
                return MTJPEG2K_RPCL;
            case MTIMGCODEC_JPEG2K_PROG_ORDER_PCRL:
                return MTJPEG2K_PCRL;
            case MTIMGCODEC_JPEG2K_PROG_ORDER_CPRL:
                return MTJPEG2K_CPRL;
            default:
                return MTJPEG2K_LRCP;
            }
        };

        constexpr auto mtimgcodec2mtjpeg2k_color_spec = [](mtimgcodecColorSpec_t color_spec) -> mtjpeg2kColorSpace_t {
            switch (color_spec) {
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
            default:
                return MTJPEG2K_COLORSPACE_UNKNOWN;
            };
        };
        if (jpeg2k_enc_params.irreversible) {
            ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncodeParamsSetQuality(mtjpeg2k_encode_params_, params.target_psnr));
        }
        std::vector<size_t> strides(input_image_info.num_planes);
        std::vector<mtjpeg2kImageComponentInfo_t> image_comp_info(input_image_info.num_planes);
        for (int i = 0; i < input_image_info.num_planes; ++i) {
            image_comp_info[i].component_width = input_image_info.plane_info[i].width;
            image_comp_info[i].component_height = input_image_info.plane_info[i].height;
            image_comp_info[i].precision = input_image_info.plane_info[i].precision
                                               ? input_image_info.plane_info[i].precision
                                               : (static_cast<unsigned int>(input_image_info.plane_info[i].sample_type) >> 8)&0xFF;
            image_comp_info[i].sgn = input_image_info.plane_info[i].sample_type & 0b1;
            strides[i] = input_image_info.plane_info[0].row_stride;
        }

        mtjpeg2kEncodeConfig_t enc_config;
        memset(&enc_config, 0, sizeof(mtjpeg2kEncodeConfig_t));
        enc_config.image_width = input_image_info.plane_info[0].width;
        enc_config.image_height = input_image_info.plane_info[0].height;
        enc_config.num_components = input_image_info.num_planes;
        enc_config.stream_type = jpeg2k_enc_params.stream_type == MTIMGCODEC_JPEG2K_STREAM_JP2 ? MTJPEG2K_STREAM_JP2 : MTJPEG2K_STREAM_J2K;
        enc_config.color_space = mtimgcodec2mtjpeg2k_color_spec(input_image_info.color_spec);
        enc_config.tile_width = 0;
        enc_config.tile_height = 0;
        enc_config.code_block_w = jpeg2k_enc_params.code_block_w;
        enc_config.code_block_h = jpeg2k_enc_params.code_block_h;
        enc_config.irreversible = jpeg2k_enc_params.irreversible;
        enc_config.mct_mode =
            ((output_image_info.color_spec == MTIMGCODEC_COLORSPEC_SYCC) || (output_image_info.color_spec == MTIMGCODEC_COLORSPEC_GRAY)) &&
            (input_image_info.color_spec != MTIMGCODEC_COLORSPEC_SYCC) && (input_image_info.color_spec != MTIMGCODEC_COLORSPEC_GRAY);

        enc_config.prog_order = mtimgcodec2mtjpeg2k_prog_order(jpeg2k_enc_params.prog_order);
        enc_config.num_resolutions = jpeg2k_enc_params.num_resolutions;
        enc_config.image_comp_info = image_comp_info.data();

        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS, mtjpeg2kEncodeParamsSetEncodeConfig(mtjpeg2k_encode_params_, &enc_config));

        unsigned char* dev_buffer = nullptr;
        ASSERT_EQ(musaSuccess, musaMalloc((void**)&dev_buffer, input_image_info.buffer_size));
        std::unique_ptr<std::remove_pointer<void*>::type, decltype(assert_cudaFree)> dev_buffer_raii(
                        dev_buffer, assert_cudaFree);
        ASSERT_EQ(musaSuccess, musaMemcpy(dev_buffer, input_image_info.buffer, input_image_info.buffer_size, musaMemcpyHostToDevice));

        std::vector<unsigned short*> input_buffers_u16;
        std::vector<unsigned char*> input_buffers_u8;

        mtjpeg2kImage_t img_desc;
        memset(&img_desc, 0, sizeof(mtjpeg2kImage_t));
        img_desc.num_components = input_image_info.num_planes;
        img_desc.pitch_in_bytes = strides.data();

        if (image_comp_info[0].precision > 8 && image_comp_info[0].precision <= 16) {
            input_buffers_u16.resize(input_image_info.num_planes);
            img_desc.pixel_data = (void**)input_buffers_u16.data();
            img_desc.pixel_type = MTJPEG2K_UINT16;
        } else if (image_comp_info[0].precision == 8) {
            input_buffers_u8.resize(input_image_info.num_planes);
            img_desc.pixel_data = (void**)input_buffers_u8.data();
            img_desc.pixel_type = MTJPEG2K_UINT8;
        }
        unsigned char* comp_dev_buffer = dev_buffer;
        for (int i = 0; i < input_image_info.num_planes; ++i) {
            img_desc.pixel_data[i] = (void*)comp_dev_buffer;
            comp_dev_buffer += input_image_info.plane_info[i].height * input_image_info.plane_info[i].row_stride;
        }

        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS,
            mtjpeg2kEncode(mtjpeg2k_encoder_handle_, mtjpeg2k_encode_state_, mtjpeg2k_encode_params_, &img_desc, NULL));

        size_t length;
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS,
            mtjpeg2kEncodeRetrieveBitstream(mtjpeg2k_encoder_handle_, mtjpeg2k_encode_state_, NULL, &length, NULL));
        out_buffer->resize(length);
        ASSERT_EQ(MTJPEG2K_STATUS_SUCCESS,
            mtjpeg2kEncodeRetrieveBitstream(mtjpeg2k_encoder_handle_, mtjpeg2k_encode_state_, out_buffer->data(), &length, NULL));
    }

    mtjpeg2kBackend_t backend_ = MTJPEG2K_BACKEND_DEFAULT;
    mtjpeg2kHandle_t mtjpeg2k_handle_ = nullptr;
    mtjpeg2kDecodeState_t mtjpeg2k_decode_state_ = nullptr;
    mtjpeg2kStream_t mtjpeg2k_stream_ = nullptr;
    mtjpeg2kDecodeParams_t mtjpeg2k_decode_params_ = nullptr;
    std::vector<unsigned char> ref_buffer_;

    mtjpeg2kEncoder_t mtjpeg2k_encoder_handle_ = nullptr;
    mtjpeg2kEncodeState_t mtjpeg2k_encode_state_ = nullptr;
    mtjpeg2kEncodeParams_t mtjpeg2k_encode_params_ = nullptr;
};
}} // namespace mtimgcodec::test
