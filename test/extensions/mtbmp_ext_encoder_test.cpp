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

#include <extensions/mtbmp/mtbmp_ext.h>
#include <gtest/gtest.h>
#include <mtimgcodec.h>
#include <parsers/parser_test_utils.h>
#include <cstring>
#include <fstream>
#include <string>
#include <tuple>
#include <vector>

#include "mtimgcodec_tests.h"
#include "common.h"
#include "parsers/bmp.h"

using ::testing::Bool;
using ::testing::Combine;
using ::testing::TestWithParam;
using ::testing::Values;
using ::testing::ValuesIn;

namespace mtimgcodec { namespace test {

class MtbmpExtTestBase : public ExtensionTestBase
{
  public:
    virtual ~MtbmpExtTestBase() = default;

    virtual void SetUp()
    {
        ExtensionTestBase::SetUp();

        mtbmp_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        mtbmp_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        mtbmp_extension_desc_.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_mtbmp_extension_desc(&mtbmp_extension_desc_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &mtbmp_extension_, &mtbmp_extension_desc_));

        mtbmp_parser_extension_desc.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        mtbmp_parser_extension_desc.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        mtbmp_parser_extension_desc.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_bmp_parser_extension_desc(&mtbmp_parser_extension_desc));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &mtbmp_parser_extension_, &mtbmp_parser_extension_desc));

        image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    }

    virtual void TearDown()
    {
        ExtensionTestBase::TearDownCodecResources();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(mtbmp_parser_extension_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(mtbmp_extension_));
        ExtensionTestBase::TearDown();
    }

    mtimgcodecExtensionDesc_t mtbmp_extension_desc_{};
    mtimgcodecExtension_t mtbmp_extension_;
    mtimgcodecExtensionDesc_t mtbmp_parser_extension_desc{};
    mtimgcodecExtension_t mtbmp_parser_extension_;
};

class MtbmpExtEncoderTest : public MtbmpExtTestBase, public TestWithParam<mtimgcodecSampleFormat_t>
{
  public:
    MtbmpExtEncoderTest() {}

    void SetUp() override
    {
        MtbmpExtTestBase::SetUp();

        const char* options = nullptr;
        mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderCreate(instance_, &encoder_, &exec_params, options));

        params_ = {MTIMGCODEC_STRUCTURE_TYPE_ENCODE_PARAMS, sizeof(mtimgcodecEncodeParams_t), 0};
        params_.quality = 0;
        params_.target_psnr = 0;

        sample_format_ = GetParam();
        color_spec_ = MTIMGCODEC_COLORSPEC_SRGB;
        chroma_subsampling_ = MTIMGCODEC_SAMPLING_NONE;

        image_width_ = 256;
        image_height_ = 256;
        num_components_ = 3; 
        image_size_ = image_width_ * image_height_ * num_components_;
    }

    void TearDown() override
    {
        if (encoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderDestroy(encoder_));

        MtbmpExtTestBase::TearDown();
    }

    void genRandomImage()
    {
        ref_buffer_.resize(image_size_);

        srand(4771);
        for(unsigned int i = 0; i < image_size_; ++i) {
            ref_buffer_[i] = rand()%255;
        } 
    }

    mtimgcodecEncoder_t encoder_;
    mtimgcodecEncodeParams_t params_;

    int image_width_;
    int image_height_;
    int num_components_; 
    int image_size_;
    std::vector<unsigned char> ref_buffer_;
};

TEST_P(MtbmpExtEncoderTest, ValidFormatAndParameters)
{
    // generate random image
    genRandomImage();

    image_info_.plane_info[0].width = image_width_;
    image_info_.plane_info[0].height = image_height_;
    PrepareImageForFormat();

    auto image_info_ref = image_info_;
    if (sample_format_ == MTIMGCODEC_SAMPLEFORMAT_I_RGB) {
        Convert_P_RGB_to_I_RGB(image_buffer_, ref_buffer_, image_info_);
        image_info_ref.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        image_info_ref.num_planes = image_info_.plane_info[0].num_channels;
        for (int p = 0; p < image_info_ref.num_planes; p++) {
            image_info_ref.plane_info[p].height = image_info_.plane_info[0].height;
            image_info_ref.plane_info[p].width = image_info_.plane_info[0].width;
            image_info_ref.plane_info[p].row_stride = image_info_.plane_info[0].width;
            image_info_ref.plane_info[p].num_channels = 1;
            image_info_ref.plane_info[p].sample_type = image_info_.plane_info[0].sample_type;
            image_info_ref.plane_info[p].precision = 8;
        }
        image_info_ref.buffer_size = ref_buffer_.size();
        image_info_ref.buffer = ref_buffer_.data();
        image_info_ref.buffer_kind = MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_HOST;
    } else {
        memcpy(image_buffer_.data(), reinterpret_cast<void*>(ref_buffer_.data()), ref_buffer_.size());
    }

    // encode the image
    mtimgcodecImageInfo_t cs_image_info(image_info_);
    strcpy(cs_image_info.codec_name, "bmp");
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &in_image_, &image_info_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamCreateToHostMem(instance_, &out_code_stream_, (void*)this, &MtbmpExtEncoderTest::ResizeBufferStatic<MtbmpExtEncoderTest>, &cs_image_info));
    images_.push_back(in_image_);
    streams_.push_back(out_code_stream_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderEncode(encoder_, images_.data(), streams_.data(), 1, &params_, &future_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));

    size_t status_size;
    mtimgcodecProcessingStatus_t encode_status;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &encode_status, &status_size));
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, encode_status);

    // read the compressed image info
    LoadImageFromHostMemory(instance_, in_code_stream_, code_stream_buffer_.data(), code_stream_buffer_.size());
    mtimgcodecImageInfo_t load_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &load_info));

    // compare the image info with the original image info
    ASSERT_EQ(load_info.color_spec, image_info_ref.color_spec);
    ASSERT_EQ(load_info.sample_format, image_info_ref.sample_format);
    ASSERT_EQ(load_info.num_planes, image_info_ref.num_planes);
    for (int p = 0; p < load_info.num_planes; p++) {
        ASSERT_EQ(load_info.plane_info[p].width, image_info_ref.plane_info[p].width);
        ASSERT_EQ(load_info.plane_info[p].height, image_info_ref.plane_info[p].height);
        ASSERT_EQ(load_info.plane_info[p].num_channels, image_info_ref.plane_info[p].num_channels);
        ASSERT_EQ(load_info.plane_info[p].sample_type, image_info_ref.plane_info[p].sample_type);
        ASSERT_EQ(load_info.plane_info[p].precision, image_info_ref.plane_info[p].precision);
    }

    std::vector<uint8_t> decode_buffer;
    load_info.buffer_size = image_info_ref.buffer_size;
    decode_buffer.resize(load_info.buffer_size);
    load_info.buffer = decode_buffer.data();
    load_info.buffer_kind = MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_HOST;

    // decode the compressed image
    mtimgcodecDecoder_t decoder;
    mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
    exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
    exec_params.max_num_cpu_threads = 1;
    mtimgcodecStatus_t decoder_create_status = mtimgcodecDecoderCreate(instance_, &decoder, &exec_params, nullptr);
    std::unique_ptr<std::remove_pointer<mtimgcodecDecoder_t>::type, decltype(&mtimgcodecDecoderDestroy)> decoder_raii(
            decoder, &mtimgcodecDecoderDestroy);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, decoder_create_status);

    mtimgcodecDecodeParams_t decode_params;
    decode_params = {MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, sizeof(mtimgcodecDecodeParams_t), 0};

    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &out_image_, &load_info));

    mtimgcodecFuture_t decoder_future = nullptr;
    mtimgcodecStatus_t decoder_decode_status = mtimgcodecDecoderDecode(decoder, &in_code_stream_, &out_image_, 1, &decode_params, &decoder_future);
    std::unique_ptr<std::remove_pointer<mtimgcodecFuture_t>::type, decltype(&mtimgcodecFutureDestroy)> decoder_future_raii(
            decoder_future, &mtimgcodecFutureDestroy);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, decoder_decode_status);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(decoder_future));
    mtimgcodecProcessingStatus_t decode_status;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(decoder_future, &decode_status, &status_size));
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, decode_status);

    // compare the decoded image with the original random image
    ASSERT_EQ(0,
        memcmp(reinterpret_cast<void*>(decode_buffer.data()), reinterpret_cast<void*>(ref_buffer_.data()), ref_buffer_.size()));
}

INSTANTIATE_TEST_SUITE_P(MTBMP_ENCODE_VALID_SRGB_INPUT_FORMATS,
    MtbmpExtEncoderTest,
    Values(MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_P_RGB)
);

}} // namespace mtimgcodec::test
