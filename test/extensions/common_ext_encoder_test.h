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

#pragma once

#include <gtest/gtest.h>
#include <mtimgcodec.h>
#include <parsers/parser_test_utils.h>
#include <test_utils.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <string>
#include <vector>
#include "mtimgcodec_tests.h"
#include "common.h"
#include "common_ext_decoder_test.h"

#define NV_DEVELOPER_DUMP_OUTPUT_CODE_STREAM 0
#define DEBUG_DUMP_DECODE_OUTPUT 0

namespace mtimgcodec { namespace test {

class CommonExtEncoderTest : public ExtensionTestBase
{
  public:
    CommonExtEncoderTest() {}


    void SetUp()
    {
        ExtensionTestBase::SetUp();

        mtimgcodecInstanceCreateInfo_t create_info{MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, sizeof(mtimgcodecInstanceCreateInfo_t), 0};
        create_info.create_debug_messenger = 1;
        create_info.message_severity = MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEFAULT;
        create_info.message_category = MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_ALL;

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecInstanceCreate(&instance_, &create_info));

        image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        images_.clear();
        streams_.clear();

        image_width_ = 600;
        image_height_ = 400;
    }

    void CreateDecoderAndEncoder()
    {
        mtimgcodecExecutionParams_t exec_params = {MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        exec_params.max_num_cpu_threads = 1;

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCreate(instance_, &decoder_, &exec_params, nullptr));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderCreate(instance_, &encoder_, &exec_params, nullptr));

        encode_params_ = {MTIMGCODEC_STRUCTURE_TYPE_ENCODE_PARAMS, sizeof(mtimgcodecEncodeParams_t), nullptr, 95, 50};
        decode_params_ = {MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, sizeof(mtimgcodecDecodeParams_t), nullptr};
    }

    void TearDown()
    {
        if (encoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderDestroy(encoder_));
        if (decoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDestroy(decoder_));
        if (future_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureDestroy(future_));
        if (in_image_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageDestroy(in_image_));
        if (in_code_stream_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamDestroy(in_code_stream_));
        for (auto& ext : extensions_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(ext));

        ExtensionTestBase::TearDown();
    }


    // In the future we might want to put this function in core mtimagecodec functions
    static bool isLossyEncoding(std::string codec_name, mtimgcodecImageInfo_t *image_info, mtimgcodecEncodeParams_t *encode_params) {
        if(codec_name == "jpeg") {
            mtimgcodecJpegImageInfo_t *jpeg_image_info = reinterpret_cast<mtimgcodecJpegImageInfo_t*>(image_info);
            for(;
                jpeg_image_info && jpeg_image_info->struct_type!=MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO;
                jpeg_image_info=reinterpret_cast<mtimgcodecJpegImageInfo_t*>(jpeg_image_info->struct_next)
            ){}

            return jpeg_image_info->encoding != MTIMGCODEC_JPEG_ENCODING_LOSSLESS_HUFFMAN &&
                    jpeg_image_info->encoding != MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_LOSSLESS_HUFFMAN &&
                    jpeg_image_info->encoding != MTIMGCODEC_JPEG_ENCODING_LOSSLESS_ARITHMETIC &&
                    jpeg_image_info->encoding != MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_LOSSLESS_ARITHMETIC;
        }
        if(codec_name == "jpeg2k") {
            mtimgcodecJpeg2kEncodeParams_t *jpeg2k_encode_params = reinterpret_cast<mtimgcodecJpeg2kEncodeParams_t*>(encode_params);
            for(;
                jpeg2k_encode_params && jpeg2k_encode_params->struct_type!=MTIMGCODEC_STRUCTURE_TYPE_JPEG2K_ENCODE_PARAMS;
                jpeg2k_encode_params=reinterpret_cast<mtimgcodecJpeg2kEncodeParams_t*>(jpeg2k_encode_params->struct_next)
            ) {}

            return jpeg2k_encode_params->irreversible;
        }
        return false;
    }

    void dump_file_if_debug(std::string codec_name) {
        if constexpr (NV_DEVELOPER_DUMP_OUTPUT_CODE_STREAM) {
            std::string extension = std::string(".") + codec_name;
            if (extension == ".jpeg") {
                extension = ".jpg";
            }
            if (extension == ".jpeg2k") {
                extension = ".jp2";
            }
            const ::testing::TestInfo* test_info = ::testing::UnitTest::GetInstance()->current_test_info();
            std::string test_name = test_info->name();
            std::replace(test_name.begin(), test_name.end(), '/', '_');

            std::string filename = std::string("encoded_out_") + test_name + extension;
            std::ofstream b_stream(filename.c_str(), std::fstream::out | std::fstream::binary);
            b_stream.write(reinterpret_cast<char*>(code_stream_buffer_.data()), code_stream_buffer_.size());
            b_stream.close();
            ASSERT_TRUE(b_stream);

            auto ref ="./ref_" + test_name +  ".bmp";
            auto plane_size = image_info_.plane_info[0].height * image_info_.plane_info[0].width;
            write_bmp(
                ref.c_str(),
                planar_out_buffer_.data(), image_info_.plane_info[0].width,
                planar_out_buffer_.data() + plane_size, image_info_.plane_info[0].width,
                planar_out_buffer_.data() + 2 * plane_size, image_info_.plane_info[0].width,
                image_info_.plane_info[0].width, image_info_.plane_info[0].height
            );
        }
    }

    void genRandomImage()
    {
        srand(4771);
        for(unsigned int i = 0; i < image_buffer_.size(); ++i) {
            // create some pattern but also have random data inside
            image_buffer_[i] = i < image_buffer_.size() * 2 / 5 ? 150 : 0;
            image_buffer_[i] +=  rand() % 100;
        }
    }

    void TestEncodeDecodeSingleImage(const std::string& codec_name, mtimgcodecProcessingStatus_t expected_encode_status, bool add_alpha = false)
    {
        image_info_.plane_info[0].width = image_width_;
        image_info_.plane_info[0].height = image_height_;
        PrepareImageForFormat(add_alpha);
        genRandomImage();

        // convert input image to Planar RGB for debug and comparison
        ConvertToPlanar();

        image_info_.buffer = image_buffer_.data();
        strcpy(image_info_.codec_name, codec_name.c_str());
        mtimgcodecJpegImageInfo_t jpeg_optional_image_info = mtimgcodecJpegImageInfo_t{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
        if(codec_name == "jpeg") {
            jpeg_optional_image_info.encoding = jpeg_encoding_;
            image_info_.struct_next = &jpeg_optional_image_info;
        }

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &in_image_, &image_info_));

        mtimgcodecImageInfo_t encoded_image_info(image_info_);
        strcpy(encoded_image_info.codec_name, codec_name.c_str());
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamCreateToHostMem(instance_, &out_code_stream_, (void*)this, &ResizeBufferStatic<CommonExtEncoderTest>, &encoded_image_info));

        mtimgcodecJpeg2kEncodeParams_t jpeg2k_optional_encode_params = {MTIMGCODEC_STRUCTURE_TYPE_JPEG2K_ENCODE_PARAMS, sizeof(mtimgcodecJpeg2kEncodeParams_t), nullptr,
            MTIMGCODEC_JPEG2K_STREAM_JP2, MTIMGCODEC_JPEG2K_PROG_ORDER_RPCL, 6, 64, 64, true
        };
        if(codec_name == "jpeg2k") {
            jpeg2k_optional_encode_params.irreversible = jpeg2k_irreversible_encoding_;
            jpeg2k_optional_encode_params.stream_type = jpeg2k_stream_type_;
            encode_params_.struct_next = &jpeg2k_optional_encode_params;
        }

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderEncode(encoder_, &in_image_, &out_code_stream_, 1, &encode_params_, &future_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));

        size_t status_size;
        mtimgcodecProcessingStatus_t encode_status;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &encode_status, &status_size));

        ASSERT_EQ(expected_encode_status, encode_status);

        if (expected_encode_status != MTIMGCODEC_PROCESSING_STATUS_SUCCESS) {
            return;
        }

        dump_file_if_debug(codec_name);

        // read the compressed image info
        mtimgcodecImageInfo_t decoded_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(out_code_stream_, &decoded_info));

        // compare output with original image info
        ASSERT_EQ(decoded_info.color_spec, encoded_image_info.color_spec);
        ASSERT_EQ(decoded_info.sample_format, encoded_image_info.sample_format);
        ASSERT_EQ(decoded_info.num_planes, encoded_image_info.num_planes);
        ASSERT_EQ(decoded_info.chroma_subsampling, encoded_image_info.chroma_subsampling);
        for (int p = 0; p < decoded_info.num_planes; p++) {
            ASSERT_EQ(decoded_info.plane_info[p].width, encoded_image_info.plane_info[p].width);
            ASSERT_EQ(decoded_info.plane_info[p].height, encoded_image_info.plane_info[p].height);
            ASSERT_EQ(decoded_info.plane_info[p].num_channels, encoded_image_info.plane_info[p].num_channels);
            ASSERT_EQ(decoded_info.plane_info[p].sample_type, encoded_image_info.plane_info[p].sample_type);
            ASSERT_EQ(decoded_info.plane_info[p].precision, encoded_image_info.plane_info[p].precision);
        }

        std::vector<uint8_t> decode_buffer;
        decoded_info.buffer_size = image_info_.buffer_size;
        decode_buffer.resize(decoded_info.buffer_size);
        decoded_info.buffer = decode_buffer.data();
        decoded_info.buffer_kind = MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_HOST;
        decoded_info.sample_format = add_alpha ? MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED : MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        decoded_info.num_planes = 3 + static_cast<int>(add_alpha);
        for (int p = 0; p < decoded_info.num_planes; p++) {
            decoded_info.plane_info[p].height = decoded_info.plane_info[0].height;
            decoded_info.plane_info[p].width = decoded_info.plane_info[0].width;
            decoded_info.plane_info[p].row_stride = decoded_info.plane_info[0].width;
            decoded_info.plane_info[p].num_channels = 1;
            decoded_info.plane_info[p].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8;
            decoded_info.plane_info[p].precision = 0;
        }

        if (image_info_.sample_format == MTIMGCODEC_SAMPLEFORMAT_P_Y) {
            decoded_info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_Y;
            decoded_info.num_planes = 1;
        }

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &out_image_, &decoded_info));

        LoadImageFromHostMemory(instance_, in_code_stream_, code_stream_buffer_.data(), code_stream_buffer_.size());

        mtimgcodecFuture_t decoder_future = nullptr;
        mtimgcodecStatus_t decoder_decode_status = mtimgcodecDecoderDecode(decoder_, &in_code_stream_, &out_image_, 1, &decode_params_, &decoder_future);
        std::unique_ptr<std::remove_pointer<mtimgcodecFuture_t>::type, decltype(&mtimgcodecFutureDestroy)> decoder_future_raii(
                decoder_future, &mtimgcodecFutureDestroy);
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, decoder_decode_status);
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(decoder_future));
        mtimgcodecProcessingStatus_t decode_status;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(decoder_future, &decode_status, &status_size));
        ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, decode_status);

        ASSERT_EQ(image_buffer_.size(), decode_buffer.size());

        if (isLossyEncoding(codec_name, &image_info_, &encode_params_) ||
            (codec_name == "webp" && add_alpha) // OpenCV or WebP has a bug and compression isn't lossless when there is alpha channel.
        ) {
            float diff_sum = 0;
            for(size_t i=0; i < planar_out_buffer_.size(); ++i) {
                if (decode_buffer[i] > planar_out_buffer_[i]) {
                    diff_sum += decode_buffer[i] - planar_out_buffer_[i];
                } else {
                    diff_sum += planar_out_buffer_[i] - decode_buffer[i];
                }
            }
            auto diff_mean = diff_sum / planar_out_buffer_.size();

            if (chroma_subsampling_ == MTIMGCODEC_SAMPLING_444) {
                ASSERT_LT(diff_mean, 5.f);
            } else {
                ASSERT_LT(diff_mean, 20.f);
            }
        } else {
            for(size_t i=0; i < planar_out_buffer_.size(); ++i) {
                ASSERT_EQ(decode_buffer[i], planar_out_buffer_[i]);
            }
        }
    }

    std::vector<mtimgcodecExtension_t> extensions_;
    mtimgcodecEncoder_t encoder_;
    mtimgcodecDecoder_t decoder_;
    mtimgcodecEncodeParams_t encode_params_;
    mtimgcodecDecodeParams_t decode_params_;
    int image_width_;
    int image_height_;
    
    mtimgcodecJpegEncoding_t jpeg_encoding_;
    int jpeg_optimized_huffman_;
    mtimgcodecJpeg2kBitstreamType_t jpeg2k_stream_type_;
    int jpeg2k_irreversible_encoding_;
};

}} // namespace mtimgcodec::test
