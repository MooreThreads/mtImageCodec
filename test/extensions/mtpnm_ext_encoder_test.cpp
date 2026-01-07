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

#include <extensions/mtpnm/mtpnm_ext.h>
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
#include "parsers/pnm.h"

using ::testing::Bool;
using ::testing::Combine;
using ::testing::TestWithParam;
using ::testing::Values;
using ::testing::ValuesIn;

namespace mtimgcodec { namespace test {

class MtpnmExtTestBase : public ExtensionTestBase
{
  public:
    virtual ~MtpnmExtTestBase() = default;

    virtual void SetUp()
    {
        ExtensionTestBase::SetUp();

        mtpnm_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        mtpnm_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        mtpnm_extension_desc_.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_mtpnm_extension_desc(&mtpnm_extension_desc_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &mtpnm_extension_, &mtpnm_extension_desc_));

        mtpnm_parser_extension_desc.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        mtpnm_parser_extension_desc.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        mtpnm_parser_extension_desc.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_pnm_parser_extension_desc(&mtpnm_parser_extension_desc));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &mtpnm_parser_extension_, &mtpnm_parser_extension_desc));

        image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    }

    virtual void TearDown()
    {
        ExtensionTestBase::TearDownCodecResources();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(mtpnm_parser_extension_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(mtpnm_extension_));
        ExtensionTestBase::TearDown();
    }

    mtimgcodecExtensionDesc_t mtpnm_extension_desc_{};
    mtimgcodecExtension_t mtpnm_extension_;
    mtimgcodecExtensionDesc_t mtpnm_parser_extension_desc{};
    mtimgcodecExtension_t mtpnm_parser_extension_;
};

class MtpnmExtEncoderTest : public MtpnmExtTestBase, public TestWithParam<mtimgcodecSampleFormat_t>
{
  public:
    MtpnmExtEncoderTest() {}

    void SetUp() override
    {
        MtpnmExtTestBase::SetUp();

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

        MtpnmExtTestBase::TearDown();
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

TEST_P(MtpnmExtEncoderTest, ValidFormatAndParameters)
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
    strcpy(cs_image_info.codec_name, "pnm");
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &in_image_, &image_info_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamCreateToHostMem(instance_, &out_code_stream_, (void*)this, &MtpnmExtEncoderTest::ResizeBufferStatic<MtpnmExtEncoderTest>, &cs_image_info));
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

    // parse the encoded stream and compare the encoded image content with the original
    size_t total_size = code_stream_buffer_.size();
    size_t image_size = image_info_ref.buffer_size;
    size_t header_size = total_size - image_size;

    std::string s_header((char*)code_stream_buffer_.data(), 0, header_size);
    std::stringstream ss_header(s_header);
    std::string magic, app;
    int w, h, p;

    ss_header >> magic >> app >> w >> h >> p;

    ASSERT_EQ(magic, "P6");
    ASSERT_EQ(app, "#mtImageCodec");
    ASSERT_EQ(w, image_width_);
    ASSERT_EQ(h, image_height_);
    ASSERT_EQ(p, 255);

    // compare the image content
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            for (int c = 0; c < num_components_; ++c) {
                ASSERT_EQ(code_stream_buffer_[header_size + y*w*num_components_ + x*num_components_ + c], ref_buffer_[c*h*w + y*w + x]);
            }
        }
    }
}

INSTANTIATE_TEST_SUITE_P(MTPNM_ENCODE_VALID_SRGB_INPUT_FORMATS,
    MtpnmExtEncoderTest,
    Values(MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_P_RGB)
);

}} // namespace mtimgcodec::test
