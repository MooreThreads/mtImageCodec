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
#include <tuple>

#include <gtest/gtest.h>

#include <mtimgcodec.h>

#include <extensions/mtjpeg2k/mtjpeg2k_ext.h>
#include <parsers/parser_test_utils.h>

#include "mtjpeg2k_ext_test_common.h"

#include <test_utils.h>
#include "mtimgcodec_tests.h"
#include "common_ext_decoder_test.h"

using ::testing::Bool;
using ::testing::Combine;
using ::testing::TestWithParam;
using ::testing::Values;

#define NV_DEVELOPER_DUMP_OUTPUT_IMAGE_TO_BMP 0

namespace mtimgcodec { namespace test {

class MtJpeg2kExtDecoderTestBase : public MtJpeg2kExtTestBase
{
  public:
    virtual ~MtJpeg2kExtDecoderTestBase() = default;

    void SetUp()
    {
        MtJpeg2kExtTestBase::SetUp();
        mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCreate(instance_, &decoder_, &exec_params, nullptr));
        params_ = {MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, sizeof(mtimgcodecDecodeParams_t), 0};
    }

    void TearDown()
    {
        if (decoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDestroy(decoder_));
        MtJpeg2kExtTestBase::TearDown();
    }

    mtimgcodecDecoder_t decoder_;
    mtimgcodecDecodeParams_t params_;
    std::string image_file_;
};

class MtJpeg2kExtDecoderTestSingleImage : public MtJpeg2kExtDecoderTestBase,
                                          public MtJpeg2kTestBase,
                                          public TestWithParam<std::tuple<const char*, mtimgcodecColorSpec_t, mtimgcodecSampleFormat_t,
                                              mtimgcodecChromaSubsampling_t, mtimgcodecSampleFormat_t>>
{
  public:
    virtual ~MtJpeg2kExtDecoderTestSingleImage() = default;

  protected:
    void SetUp() override
    {
        image_file_ = std::get<0>(GetParam());
        color_spec_ = std::get<1>(GetParam());
        sample_format_ = std::get<2>(GetParam());
        chroma_subsampling_ = std::get<3>(GetParam());
        reference_output_format_ = std::get<4>(GetParam());
        MtJpeg2kExtDecoderTestBase::SetUp();
        MtJpeg2kTestBase::SetUp();
    }

    void TearDown() override
    {
        MtJpeg2kTestBase::TearDown();
        MtJpeg2kExtDecoderTestBase::TearDown();
    }

};

TEST_P(MtJpeg2kExtDecoderTestSingleImage, ValidFormatAndParameters)
{
    LoadImageFromFilename(instance_, in_code_stream_, resources_dir + image_file_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &image_info_));
    PrepareImageForFormat();
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &out_image_, &image_info_));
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
    DecodeReference(resources_dir, image_file_, reference_output_format_, image_info_.color_spec == MTIMGCODEC_COLORSPEC_SRGB);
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
    ASSERT_EQ(image_buffer_.size(), ref_buffer_.size());
    ASSERT_EQ(0, memcmp(reinterpret_cast<void*>(ref_buffer_.data()), reinterpret_cast<void*>(image_buffer_.data()), image_buffer_.size()));
}

static const char* css_filenames[] = {
    "/jpeg2k/simple.j2c",
    // "/jpeg2k/chroma_420/artificial_420_8b3c_dwt97CPRL.jp2",
    // "/jpeg2k/chroma_420/cathedral_420_8b3c_dwt53RLCP.jp2",
    // "/jpeg2k/chroma_420/deer_420_8b3c_dwt97RPCL.jp2",
    // "/jpeg2k/chroma_420/leavesISO200_420_8b3c_dwt53PCRL.jp2",
    // "/jpeg2k/chroma_420/leavesISO200_420_8b3c_dwt97CPRL.j2k",
    // "/jpeg2k/chroma_422/artificial_422_8b3c_dwt53PCRL.jp2",
    // "/jpeg2k/chroma_422/cathedral_422_8b3c_dwt97CPRL.jp2",
    // "/jpeg2k/chroma_422/deer_422_8b3c_dwt53RPCL.j2k",
    // "/jpeg2k/chroma_422/deer_422_8b3c_dwt53RPCL.jp2",
    // "/jpeg2k/chroma_422/leavesISO200_422_8b3c_dwt97PCRL.jp2"
    };

// clang-format off

INSTANTIATE_TEST_SUITE_P(MTJPEG2K_DECODE_VARIOUS_CHROMA_WITH_VALID_SRGB_OUTPUT_FORMATS, MtJpeg2kExtDecoderTestSingleImage,
    Combine(::testing::ValuesIn(css_filenames),
        Values(MTIMGCODEC_COLORSPEC_SRGB),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB), //MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_I_BGR),
        //Various output chroma subsampling are ignored for SRGB 
        Values(MTIMGCODEC_SAMPLING_NONE, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440,
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY, MTIMGCODEC_SAMPLING_410V),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB)));

INSTANTIATE_TEST_SUITE_P(MTJPEG2K_DECODE_VARIOUS_CHROMA_WITH_VALID_SYCC_OUTPUT_FORMATS, MtJpeg2kExtDecoderTestSingleImage,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_SYCC),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
         //Chroma subsampling should be the same as file chroma (there is not chroma convert) but mtjpeg2k accepts only 444, 422, 420 
         Values(MTIMGCODEC_SAMPLING_NONE, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV)));

class MtJpeg2kExtDecoderTestSingleImageWithStatus
    : public MtJpeg2kExtDecoderTestBase,
      public TestWithParam<
          std::tuple<const char*, mtimgcodecColorSpec_t, mtimgcodecSampleFormat_t, mtimgcodecChromaSubsampling_t, mtimgcodecProcessingStatus_t >>
{
  public:
    virtual ~MtJpeg2kExtDecoderTestSingleImageWithStatus() = default;

  protected:
    void SetUp() override
    {
        image_file_ = std::get<0>(GetParam());
        color_spec_ = std::get<1>(GetParam());
        sample_format_ = std::get<2>(GetParam());
        chroma_subsampling_ = std::get<3>(GetParam());
        MtJpeg2kExtDecoderTestBase::SetUp();
        expected_status_ =  std::get<4>(GetParam());
    }

    virtual void TearDown()
    {
        MtJpeg2kExtDecoderTestBase::TearDown();
    }
    mtimgcodecProcessingStatus_t expected_status_;
};

TEST_P(MtJpeg2kExtDecoderTestSingleImageWithStatus, InvalidFormatsOrParameters)
{
    LoadImageFromFilename(instance_, in_code_stream_, resources_dir + image_file_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &image_info_));
    PrepareImageForFormat();

    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &out_image_, &image_info_));
    streams_.push_back(in_code_stream_);
    images_.push_back(out_image_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDecode(decoder_, streams_.data(), images_.data(), 1, &params_, &future_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));
    musaDeviceSynchronize();
    mtimgcodecProcessingStatus_t status;
    size_t status_size;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &status, &status_size));
    ASSERT_EQ(expected_status_, status);
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, 1);
}

INSTANTIATE_TEST_SUITE_P(MTJPEG2K_DECODE_INVALID_OUTPUT_CHROMA, MtJpeg2kExtDecoderTestSingleImageWithStatus,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_SYCC),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
         Values(MTIMGCODEC_SAMPLING_440, 
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY, MTIMGCODEC_SAMPLING_410V), 
         Values(MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED)));

INSTANTIATE_TEST_SUITE_P(MTJPEG2K_DECODE_INVALID_OUTPUT_FORMAT, MtJpeg2kExtDecoderTestSingleImageWithStatus,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_SRGB, MTIMGCODEC_COLORSPEC_SYCC),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_I_BGR),
         Values(MTIMGCODEC_SAMPLING_444), 
         Values(MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED)));

INSTANTIATE_TEST_SUITE_P(MTJPEG2K_DECODE_INVALID_COLORSPEC, MtJpeg2kExtDecoderTestSingleImageWithStatus,
     Combine(::testing::ValuesIn(css_filenames),
         Values(MTIMGCODEC_COLORSPEC_CMYK, MTIMGCODEC_COLORSPEC_YCCK),
         Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB),
         Values(MTIMGCODEC_SAMPLING_444), 
         Values(MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED)));

// clang-format on
class MtJpeg2kExtDecoderTestRef : public CommonExtDecoderTestWithPathAndFormat
{
  public:
    void SetUp() override
    {
        CommonExtDecoderTestWithPathAndFormat::SetUp();

        mtimgcodecExtensionDesc_t mtjpeg2k_parser_extension_desc{
            MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_jpeg2k_parser_extension_desc(&mtjpeg2k_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &mtjpeg2k_parser_extension_desc));

        mtimgcodecExtensionDesc_t mtjpeg2k_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_mtjpeg2k_extension_desc(&mtjpeg2k_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &mtjpeg2k_extension_desc));

        CommonExtDecoderTestWithPathAndFormat::CreateDecoder();
    }
};

TEST_P(MtJpeg2kExtDecoderTestRef, SingleImage)
{
    TestSingleImage(image_path, sample_format);
}

INSTANTIATE_TEST_SUITE_P(MTJPEG2K_DECODE,
    MtJpeg2kExtDecoderTestRef,
    Combine(
        Values(
            "jpeg2k/simple.j2c"
        ), Values (
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED
            // MTIMGCODEC_SAMPLEFORMAT_P_Y       // Do not support gray format for decoder
        )
    )
);

}} // namespace mtimgcodec::test
