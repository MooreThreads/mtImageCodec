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

class MtJpegExtLosslessDecoderTestSingleImage :
    public MtJpegExtDecoderTestBase,
    public MtJpegTestBase,
    public TestWithParam<std::tuple<const char*, mtimgcodecColorSpec_t, mtimgcodecSampleFormat_t, mtimgcodecChromaSubsampling_t>>
{
  public:
    using MtJpegTestBase::SetUpTestSuite;
    using MtJpegTestBase::TearDownTestSuite;
    virtual ~MtJpegExtLosslessDecoderTestSingleImage() = default;

  protected:
    void SetUp() override
    {
        image_file_ = std::get<0>(GetParam());
        color_spec_ = std::get<1>(GetParam());
        sample_format_ = std::get<2>(GetParam());
        chroma_subsampling_ = std::get<3>(GetParam());
        MtJpegExtDecoderTestBase::SetUp();
        MtJpegTestBase::SetUp();
    }

    virtual void TearDown()
    {
        MtJpegTestBase::TearDown();
        MtJpegExtDecoderTestBase::TearDown();
    }

    mtimgcodecColorSpec_t output_color_spec_ = MTIMGCODEC_COLORSPEC_UNCHANGED;
};

TEST_P(MtJpegExtLosslessDecoderTestSingleImage, LosslessJpegValidFormatAndParameters)
{
#if defined(_WIN32) || defined(_WIN64)
    if (CC_major < 7) {
        GTEST_SKIP() << "On Windows, mtJPEG lossless requires sm_70 or higher to work.";
    }
#endif

    LoadImageFromFilename(instance_, in_code_stream_, resources_dir + image_file_);
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(in_code_stream_, &image_info_));
    PrepareImageForFormat();

    mtimgcodecImageInfo_t out_image_info(image_info_);
    out_image_info.plane_info[0].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16;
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
}

static const char* css_lossless_filenames[] = {"/jpeg/lossless/cat-1245673_640_grayscale_16bit.jpg",
    "/jpeg/lossless/cat-3449999_640_grayscale_12bit.jpg",
    "/jpeg/lossless/cat-3449999_640_grayscale_16bit.jpg",
    "/jpeg/lossless/cat-3449999_640_grayscale_8bit.jpg"};

// clang-format off
INSTANTIATE_TEST_SUITE_P(MTJPEG_LOSSLESS_DECODE_VARIOUS_CHROMA_WITH_VALID_SRGB_OUTPUT_FORMATS,
    MtJpegExtLosslessDecoderTestSingleImage,
    Combine(::testing::ValuesIn(css_lossless_filenames),
        Values(MTIMGCODEC_COLORSPEC_SRGB),
        Values(MTIMGCODEC_SAMPLEFORMAT_P_Y, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED),
        Values(MTIMGCODEC_SAMPLING_NONE)));

// clang-format on
}} // namespace mtimgcodec::test
