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

#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <mtimgcodec.h>

#include <extensions/mtjpeg/mtjpeg_ext.h>
#include <parsers/parser_test_utils.h>

#include "mtjpeg_ext_test_common.h"

#include <test_utils.h>
#include "mtimgcodec_tests.h"

using ::testing::Bool;
using ::testing::Combine;
using ::testing::TestWithParam;
using ::testing::Values;

#define NV_DEVELOPER_DUMP_OUTPUT_IMAGE_TO_BMP 0

namespace mtimgcodec { namespace test {

class MtJpegExtDecoderTestBase : public MtJpegExtTestBase
{
  public:
    virtual ~MtJpegExtDecoderTestBase() = default;

    void SetUp()
    {
        MtJpegExtTestBase::SetUp();
        // reference is decoded with GPU hybrid backend
        std::string dec_options{":fancy_upsampling=0 mtjpeg_cuda_decoder:hybrid_huffman_threshold=0"};
        mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        exec_params.num_backends = 1;
        exec_params.backends = backends_.data();

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCreate(instance_, &decoder_, &exec_params, dec_options.c_str()));
        params_ = {MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, sizeof(mtimgcodecDecodeParams_t), 0};
        params_.apply_exif_orientation= 1;
    }

    void TearDown()
    {
        if (decoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDestroy(decoder_));
        MtJpegExtTestBase::TearDown();
    }


    mtimgcodecDecoder_t decoder_;
    mtimgcodecDecodeParams_t params_;
    std::vector<mtimgcodecBackend_t> backends_{{MTIMGCODEC_STRUCTURE_TYPE_BACKEND, sizeof(mtimgcodecBackend_t), 0,
        MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU, {MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS, sizeof(mtimgcodecBackendParams_t), 0, 1, MTIMGCODEC_LOAD_HINT_POLICY_FIXED}}};
};

class MtJpegExtDecoderTestSingleImage : public MtJpegExtDecoderTestBase,
                                        public MtJpegTestBase,
                                        public TestWithParam<std::tuple<const char*, mtimgcodecColorSpec_t, mtimgcodecSampleFormat_t,
                                            mtimgcodecChromaSubsampling_t, mtimgcodecSampleFormat_t, mtimgcodecColorSpec_t>>
{
  public:
    using MtJpegTestBase::SetUpTestSuite;
    using MtJpegTestBase::TearDownTestSuite;
    virtual ~MtJpegExtDecoderTestSingleImage() = default;

  protected:
    void SetUp() override
    {
        image_file_ = std::get<0>(GetParam());
        color_spec_ = std::get<1>(GetParam());
        sample_format_ = std::get<2>(GetParam());
        chroma_subsampling_ = std::get<3>(GetParam());
        reference_output_format_ = std::get<4>(GetParam());
        MtJpegExtDecoderTestBase::SetUp();
        MtJpegTestBase::SetUp();
        output_color_spec_ = std::get<5>(GetParam());
    }

    virtual void TearDown()
    {
        MtJpegTestBase::TearDown();
        MtJpegExtDecoderTestBase::TearDown();
    }

    mtimgcodecColorSpec_t output_color_spec_ = MTIMGCODEC_COLORSPEC_UNCHANGED;
};

TEST_P(MtJpegExtDecoderTestSingleImage, ValidFormatAndParameters)
{
    LoadImageFromFilename(instance_, in_code_stream_, resources_dir + image_file_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &image_info_));
    PrepareImageForFormat();

    mtimgcodecImageInfo_t out_image_info(image_info_);
    out_image_info.color_spec = output_color_spec_;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &out_image_, &out_image_info));
    streams_.push_back(in_code_stream_);
    images_.push_back(out_image_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDecode(decoder_, streams_.data(), images_.data(), 1, &params_, &future_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));
    musaDeviceSynchronize();
    mtimgcodecProcessingStatus_t status;
    size_t status_size;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &status, &status_size));
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, status);
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, 1);
    bool allow_cmyk = (output_color_spec_ != MTIMGCODEC_COLORSPEC_UNCHANGED) && (output_color_spec_ != MTIMGCODEC_COLORSPEC_CMYK) &&
                      ((output_color_spec_ != MTIMGCODEC_COLORSPEC_YCCK));
    DecodeReference(resources_dir, image_file_, reference_output_format_, allow_cmyk);
    ConvertToPlanar();
    if (NV_DEVELOPER_DUMP_OUTPUT_IMAGE_TO_BMP) {
        write_bmp("./out.bmp", image_buffer_.data(), image_info_.plane_info[0].width,
            image_buffer_.data() + (image_info_.plane_info[0].height * image_info_.plane_info[0].width), image_info_.plane_info[0].width,
            image_buffer_.data() + (image_info_.plane_info[0].height * image_info_.plane_info[0].width) * 2, image_info_.plane_info[0].width,
            image_info_.plane_info[0].width, image_info_.plane_info[0].height);

        write_bmp("./ref.bmp", ref_buffer_.data(), image_info_.plane_info[0].width,
            ref_buffer_.data() + (image_info_.plane_info[0].height * image_info_.plane_info[0].width), image_info_.plane_info[0].width,
            ref_buffer_.data() + (image_info_.plane_info[0].height * image_info_.plane_info[0].width) * 2, image_info_.plane_info[0].width,
            image_info_.plane_info[0].width, image_info_.plane_info[0].height);
    }

    ASSERT_EQ(
        0, memcmp(reinterpret_cast<void*>(ref_buffer_.data()), reinterpret_cast<void*>(planar_out_buffer_.data()), ref_buffer_.size()));

}

static const char* css_filenames[] = {
    // "/jpeg/padlock-406986_640_410.jpg",
    // "/jpeg/padlock-406986_640_411.jpg",
    "/jpeg/padlock-406986_640_420.jpg",
    "/jpeg/padlock-406986_640_422.jpg",
    "/jpeg/padlock-406986_640_440.jpg",
    "/jpeg/padlock-406986_640_444.jpg",
    "/jpeg/padlock-406986_640_gray.jpg"
    };

// clang-format off
INSTANTIATE_TEST_SUITE_P(MTJPEG_DECODE_VARIOUS_CHROMA_WITH_VALID_SRGB_OUTPUT_FORMATS, MtJpegExtDecoderTestSingleImage,
    Combine(::testing::ValuesIn(css_filenames),
        Values(MTIMGCODEC_COLORSPEC_SRGB),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_I_RGB/*, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_I_BGR*/),
        //Various output chroma subsampling are ignored for SRGB
        Values(MTIMGCODEC_SAMPLING_NONE, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440,
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY, MTIMGCODEC_SAMPLING_410V),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB),
        Values(MTIMGCODEC_COLORSPEC_SRGB)));

 INSTANTIATE_TEST_SUITE_P(MTJPEG_DECODE_VARIOUS_CHROMA_WITH_VALID_SYCC_OUTPUT_FORMATS, MtJpegExtDecoderTestSingleImage,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_SYCC),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
         //Various output chroma subsampling should be ignored - there is not resampling in mtjpeg 
         Values(MTIMGCODEC_SAMPLING_NONE, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440,
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY, MTIMGCODEC_SAMPLING_410V),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
         Values(MTIMGCODEC_COLORSPEC_SYCC)));

 INSTANTIATE_TEST_SUITE_P(MTJPEG_DECODE_VARIOUS_CHROMA_WITH_VALID_GRAY_OUTPUT_FORMATS, MtJpegExtDecoderTestSingleImage,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_GRAY),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_Y),
         //Various output chroma subsampling should be ignored - there is only luma
         Values(MTIMGCODEC_SAMPLING_NONE, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440,
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY, MTIMGCODEC_SAMPLING_410V),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_Y),
         Values(MTIMGCODEC_COLORSPEC_GRAY)));

#if 0
static const char* cmyk_and_ycck_filenames[] = {"/jpeg/cmyk.jpg", "/jpeg/cmyk-dali.jpg",
    "/jpeg/ycck_colorspace.jpg"};

INSTANTIATE_TEST_SUITE_P(MTJPEG_DECODE_CYMK_AND_YCCK_WITH_VALID_SRGB_OUTPUT_FORMATS, MtJpegExtDecoderTestSingleImage,
    Combine(::testing::ValuesIn(cmyk_and_ycck_filenames),
        Values(MTIMGCODEC_COLORSPEC_SRGB),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB),
        Values(MTIMGCODEC_SAMPLING_NONE),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_I_BGR),
        Values(MTIMGCODEC_COLORSPEC_SRGB)));
#endif

 INSTANTIATE_TEST_SUITE_P(MTJPEG_DECODE_CYMK_AND_YCCK_WITH_VALID_CMYK_OUTPUT_FORMATS, MtJpegExtDecoderTestSingleImage,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_CMYK, MTIMGCODEC_COLORSPEC_YCCK), //for unchanged format it should be ignored
         Values(MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED),
         //Various output chroma subsampling should be ignored - there is not resampling in mtjpeg 
         Values(MTIMGCODEC_SAMPLING_NONE, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440,
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY, MTIMGCODEC_SAMPLING_410V),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED),
         Values(MTIMGCODEC_COLORSPEC_UNCHANGED)));

class MtJpegExtDecoderNegativeTest : public MtJpegExtTestBase,
                                     public ::testing::Test
{
  public:
    virtual ~MtJpegExtDecoderNegativeTest() = default;

    void SetUp()
    {
        MtJpegExtTestBase::SetUp();

        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        exec_params.num_backends = 1;
        exec_params.backends = backends_.data();

        params_ = {MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, sizeof(mtimgcodecDecodeParams_t), 0};
        params_.apply_exif_orientation= 1;

        image_file_ = "/jpeg/padlock-406986_640_410.jpg";
        color_spec_ = MTIMGCODEC_COLORSPEC_SRGB;
        sample_format_ = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        chroma_subsampling_ = MTIMGCODEC_SAMPLING_NONE;
        reference_output_format_ = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        output_color_spec_ = MTIMGCODEC_COLORSPEC_SRGB;
    }

    void TearDown()
    {
        if (decoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDestroy(decoder_));
        MtJpegExtTestBase::TearDown();
    }

    mtimgcodecDecoder_t decoder_;
    mtimgcodecDecodeParams_t params_;
    mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
    std::vector<mtimgcodecBackend_t> backends_{{MTIMGCODEC_STRUCTURE_TYPE_BACKEND, sizeof(mtimgcodecBackend_t), 0,
        MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU, {MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS, sizeof(mtimgcodecBackendParams_t), 0, 1, MTIMGCODEC_LOAD_HINT_POLICY_FIXED}}};

    mtimgcodecColorSpec_t output_color_spec_ = MTIMGCODEC_COLORSPEC_UNCHANGED;
};

TEST_F(MtJpegExtDecoderNegativeTest, WrongExtraFlags) {
    // negative test: invalid parameter: "extra_flags=128"
    std::string dec_options{":fancy_upsampling=0 mtjpeg_cuda_decoder:hybrid_huffman_threshold=0 mtjpeg_cuda_decoder:extra_flags=128"};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCreate(instance_, &decoder_, &exec_params, dec_options.c_str()));

    LoadImageFromFilename(instance_, in_code_stream_, resources_dir + image_file_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &image_info_));
    PrepareImageForFormat();

    mtimgcodecImageInfo_t out_image_info(image_info_);
    out_image_info.color_spec = output_color_spec_;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &out_image_, &out_image_info));
    streams_.push_back(in_code_stream_);
    images_.push_back(out_image_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDecode(decoder_, streams_.data(), images_.data(), 1, &params_, &future_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));
    musaDeviceSynchronize();
    mtimgcodecProcessingStatus_t status;
    size_t status_size;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &status, &status_size));
}

// clang-format on
}} // namespace mtimgcodec::test
