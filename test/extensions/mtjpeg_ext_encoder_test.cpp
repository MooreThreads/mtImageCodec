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

#include <extensions/mtjpeg/mtjpeg_ext.h>
#include <gtest/gtest.h>
#include <mtimgcodec.h>
#include <parsers/parser_test_utils.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <tuple>
#include <vector>

#include "mtimgcodec_tests.h"
#include "mtjpeg_ext_test_common.h"

using ::testing::Bool;
using ::testing::Combine;
using ::testing::TestWithParam;
using ::testing::Values;
using ::testing::ValuesIn;

#define NV_DEVELOPER_DUMP_OUTPUT_CODE_STREAM 0
#define NV_DEVELOPER_DEBUG_DUMP_DECODE_OUTPUT 0

namespace mtimgcodec { namespace test {

class MtJpegExtEncoderTestBase : public MtJpegExtTestBase
{
  public:
    MtJpegExtEncoderTestBase() {}

    virtual void SetUp()
    {
        MtJpegExtTestBase::SetUp();
        const char* options = nullptr;
        mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderCreate(instance_, &encoder_, &exec_params, options));

        jpeg_enc_params_ = {MTIMGCODEC_STRUCTURE_TYPE_JPEG_ENCODE_PARAMS, sizeof(mtimgcodecJpegEncodeParams_t), 0};
        jpeg_enc_params_.optimized_huffman = 0;
        params_ = {MTIMGCODEC_STRUCTURE_TYPE_ENCODE_PARAMS, sizeof(mtimgcodecEncodeParams_t), 0};
        params_.struct_next = &jpeg_enc_params_;
        params_.quality = 95;
        params_.target_psnr = 0;
        out_jpeg_image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
    }

    virtual void TearDown()
    {
        if (encoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderDestroy(encoder_));
        MtJpegExtTestBase::TearDown();
    }

    mtimgcodecEncoder_t encoder_;
    mtimgcodecJpegEncodeParams_t jpeg_enc_params_;
    mtimgcodecEncodeParams_t params_;
    mtimgcodecJpegImageInfo_t out_jpeg_image_info_;
};

class MtJpegExtEncoderTestSingleImage : public MtJpegExtEncoderTestBase,
                                        public MtJpegTestBase,
                                        public TestWithParam<std::tuple<const char*, mtimgcodecColorSpec_t, mtimgcodecSampleFormat_t,
                                            mtimgcodecChromaSubsampling_t, mtimgcodecChromaSubsampling_t, mtimgcodecJpegEncoding_t>>
{
  public:
    using MtJpegTestBase::SetUpTestSuite;
    using MtJpegTestBase::TearDownTestSuite;
    virtual ~MtJpegExtEncoderTestSingleImage() = default;

  protected:
    void SetUp() override
    {
        MtJpegExtEncoderTestBase::SetUp();
        MtJpegTestBase::SetUp();
        image_file_ = std::get<0>(GetParam());
        color_spec_ = std::get<1>(GetParam());
        sample_format_ = std::get<2>(GetParam());
        chroma_subsampling_ = std::get<3>(GetParam());
        encoded_chroma_subsampling_ = std::get<4>(GetParam());
        out_jpeg_image_info_.encoding = std::get<5>(GetParam());
        image_info_.struct_next = &out_jpeg_image_info_;
    }

    void TearDown() override
    {
        MtJpegTestBase::TearDown();
        MtJpegExtEncoderTestBase::TearDown();
    }

    mtimgcodecChromaSubsampling_t encoded_chroma_subsampling_;
};

TEST_P(MtJpegExtEncoderTestSingleImage, ValidFormatAndParameters)
{
    mtimgcodecImageInfo_t ref_cs_image_info;
    DecodeReference(resources_dir, image_file_, sample_format_, true, &ref_cs_image_info);
    image_info_.num_planes = ref_cs_image_info.num_planes;
    for (int p = 0; p < ref_cs_image_info.num_planes; p++) {
        image_info_.plane_info[p] = ref_cs_image_info.plane_info[p];
    }

    PrepareImageForFormat();
    memcpy(image_buffer_.data(), reinterpret_cast<void*>(ref_buffer_.data()), ref_buffer_.size());

    mtimgcodecImageInfo_t cs_image_info(image_info_);
    cs_image_info.chroma_subsampling = encoded_chroma_subsampling_;
    strcpy(cs_image_info.codec_name,"jpeg");
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &in_image_, &image_info_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamCreateToHostMem(instance_, &out_code_stream_, (void*)this,
            &MtJpegExtEncoderTestSingleImage::ResizeBufferStatic<MtJpegExtEncoderTestSingleImage>, &cs_image_info));
    images_.push_back(in_image_);
    streams_.push_back(out_code_stream_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderEncode(encoder_, images_.data(), streams_.data(), 1, &params_, &future_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));
    mtimgcodecProcessingStatus_t status;
    size_t status_size;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &status, &status_size));
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, status);
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, 1);
    if (NV_DEVELOPER_DUMP_OUTPUT_CODE_STREAM) {
        std::ofstream b_stream("./encoded_out.jpg", std::fstream::out | std::fstream::binary);
        b_stream.write(reinterpret_cast<char*>(code_stream_buffer_.data()), code_stream_buffer_.size());
    }

    LoadImageFromHostMemory(instance_, in_code_stream_, code_stream_buffer_.data(), code_stream_buffer_.size());
    mtimgcodecImageInfo_t load_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    mtimgcodecJpegImageInfo_t load_jpeg_info{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
    load_info.struct_next = &load_jpeg_info;

    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &load_info));
    EXPECT_EQ(out_jpeg_image_info_.encoding, load_jpeg_info.encoding);
    EXPECT_EQ(cs_image_info.chroma_subsampling, load_info.chroma_subsampling);

    std::vector<unsigned char> ref_out_buffer;
    EncodeReference(image_info_, params_, jpeg_enc_params_, cs_image_info, out_jpeg_image_info_, &ref_out_buffer);
    ASSERT_EQ(0,
        memcmp(reinterpret_cast<void*>(ref_out_buffer.data()), reinterpret_cast<void*>(code_stream_buffer_.data()), ref_out_buffer.size()));
}

// clang-format off

static const char* css_filenames[] = {
    // "/jpeg/padlock-406986_640_410.jpg",
    // "/jpeg/padlock-406986_640_411.jpg",
    "/jpeg/padlock-406986_640_420.jpg",
    "/jpeg/padlock-406986_640_422.jpg",
    "/jpeg/padlock-406986_640_440.jpg",
    "/jpeg/padlock-406986_640_444.jpg",
    "/jpeg/padlock-406986_640_gray.jpg"
    };


INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SRGB_INPUT_FORMATS_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        ValuesIn(css_filenames),
        Values(MTIMGCODEC_COLORSPEC_SRGB),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_I_BGR),
        Values(MTIMGCODEC_SAMPLING_444),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
            MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT)));

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SYCC_CSS444_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        Values("/jpeg/padlock-406986_640_444.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
        Values(MTIMGCODEC_SAMPLING_444),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
             MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT)));

#if 0
INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SYCC_CSS410_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        Values("/jpeg/padlock-406986_640_410.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
        Values(MTIMGCODEC_SAMPLING_410),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
            MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT, MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN)));

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SYCC_CSS411_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        Values("/jpeg/padlock-406986_640_411.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
        Values(MTIMGCODEC_SAMPLING_411),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
            MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT, MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN)));
#endif

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SYCC_CSS420_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        Values("/jpeg/padlock-406986_640_420.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
        Values(MTIMGCODEC_SAMPLING_420),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
            MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT)));

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SYCC_CSS422_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        Values("/jpeg/padlock-406986_640_422.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
        Values(MTIMGCODEC_SAMPLING_422),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
            MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT)));

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_SYCC_CSS440_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        Values("/jpeg/padlock-406986_640_440.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_YUV),
        Values(MTIMGCODEC_SAMPLING_440),
        Values(MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, 
            MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT)));


INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_VALID_GRAY_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImage,
    Combine(
        ValuesIn(css_filenames),
        Values(MTIMGCODEC_COLORSPEC_GRAY, MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_Y),
        Values(MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT)));


class MtJpegExtEncoderTestSingleImageWithStatus : public MtJpegExtEncoderTestBase,
                                        public MtJpegTestBase,
                                        public TestWithParam<std::tuple<const char*, mtimgcodecColorSpec_t, mtimgcodecSampleFormat_t,
                                            mtimgcodecChromaSubsampling_t, mtimgcodecChromaSubsampling_t, mtimgcodecJpegEncoding_t, mtimgcodecProcessingStatus_t>>
{
  public:
    using MtJpegTestBase::SetUpTestSuite;
    using MtJpegTestBase::TearDownTestSuite;
    virtual ~MtJpegExtEncoderTestSingleImageWithStatus() = default;

  protected:
    void SetUp() override
    {
        MtJpegExtEncoderTestBase::SetUp();
        MtJpegTestBase::SetUp();
        image_file_ = std::get<0>(GetParam());
        color_spec_ = std::get<1>(GetParam());
        sample_format_ = std::get<2>(GetParam());
        chroma_subsampling_ = std::get<3>(GetParam());
        encoded_chroma_subsampling_ = std::get<4>(GetParam());
        out_jpeg_image_info_.encoding = std::get<5>(GetParam());
        expected_status_ =  std::get<6>(GetParam());
        image_info_.struct_next = &out_jpeg_image_info_;

    }

    virtual void TearDown()
    {
        MtJpegTestBase::TearDown();
        MtJpegExtEncoderTestBase::TearDown();
    }

    mtimgcodecChromaSubsampling_t encoded_chroma_subsampling_;
    mtimgcodecProcessingStatus_t expected_status_;
};


TEST_P(MtJpegExtEncoderTestSingleImageWithStatus, InvalidFormatsOrParameters)
{
    mtimgcodecImageInfo_t ref_cs_image_info;
    DecodeReference(resources_dir, image_file_, sample_format_, true, &ref_cs_image_info);
    image_info_.plane_info[0] = ref_cs_image_info.plane_info[0];
    PrepareImageForFormat();
    memcpy(image_buffer_.data(), reinterpret_cast<void*>(ref_buffer_.data()), ref_buffer_.size());

    mtimgcodecImageInfo_t cs_image_info(image_info_);
    cs_image_info.chroma_subsampling = encoded_chroma_subsampling_;
    strcpy(cs_image_info.codec_name, "jpeg");
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &in_image_, &image_info_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamCreateToHostMem(instance_, &out_code_stream_, (void*)this,
     &MtJpegExtEncoderTestSingleImageWithStatus::ResizeBufferStatic<MtJpegExtEncoderTestSingleImageWithStatus>, &cs_image_info));
    images_.push_back(in_image_);
    streams_.push_back(out_code_stream_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecEncoderEncode(encoder_, images_.data(), streams_.data(), 1, &params_, &future_));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureWaitForAll(future_));
    mtimgcodecProcessingStatus_t encode_status;
    size_t status_size;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecFutureGetProcessingStatus(future_, &encode_status, &status_size));
    ASSERT_EQ(expected_status_, encode_status);
    ASSERT_EQ(MTIMGCODEC_PROCESSING_STATUS_SUCCESS, 1);
}

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_INVALID_OUTPUT_CHROMA_FOR_P_Y_FORMAT_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImageWithStatus,
    Combine(
        Values("/jpeg/padlock-406986_640_444.jpg"),
        Values(MTIMGCODEC_COLORSPEC_GRAY, MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_Y),
        Values(MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_SAMPLING_440, 
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_410V, MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT, MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN),
        Values(MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED | MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED)));

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_INVALID_INPUT_CHROMA_FOR_P_Y_FORMAT_WITH_VARIOUS_ENCODING, MtJpegExtEncoderTestSingleImageWithStatus,
    Combine(
        Values("/jpeg/padlock-406986_640_444.jpg"),
        Values(MTIMGCODEC_COLORSPEC_GRAY, MTIMGCODEC_COLORSPEC_SYCC),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_Y),
        Values(MTIMGCODEC_SAMPLING_440, 
                MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410,  MTIMGCODEC_SAMPLING_410V,  MTIMGCODEC_SAMPLING_422, MTIMGCODEC_SAMPLING_420),
        Values(MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT, MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN),
        Values(MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED | MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED)));

INSTANTIATE_TEST_SUITE_P(MTJPEG_ENCODE_INVALID_COLOR_SPEC_FOR_P_Y_FORMAT, MtJpegExtEncoderTestSingleImageWithStatus,
    Combine(
        Values("/jpeg/padlock-406986_640_444.jpg"),
        Values(MTIMGCODEC_COLORSPEC_SRGB, MTIMGCODEC_COLORSPEC_YCCK, MTIMGCODEC_COLORSPEC_CMYK),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_Y),
        Values(MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_SAMPLING_GRAY),
        Values(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT),
        Values(MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED| MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED)));

// clang-format on

}} // namespace mtimgcodec::test