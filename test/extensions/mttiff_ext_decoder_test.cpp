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

#include <extensions/mttiff/mttiff_ext.h>
#include <gtest/gtest.h>
#include <mtimgcodec.h>
#include <parsers/tiff.h>
#include <parsers/parser_test_utils.h>
#include <test_utils.h>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <musa_runtime_api.h>
#include <musa.h>

#include "mtimgcodec_tests.h"
#include "common_ext_decoder_test.h"

#include <mtjpeg.h>

using ::testing::Combine;
using ::testing::Values;

namespace mtimgcodec { namespace test {

class MtTiffExtDecoderTestBase : public CommonExtDecoderTest
{
public:
    void SetUp() override
    {
        CommonExtDecoderTest::SetUp();

        mtimgcodecExtensionDesc_t tiff_parser_extension_desc{
            MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_tiff_parser_extension_desc(&tiff_parser_extension_desc));
        extensions_.emplace_back();
        mtimgcodecExtensionCreate(instance_, &extensions_.back(), &tiff_parser_extension_desc);

        mtimgcodecExtensionDesc_t mttiff_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_mttiff_extension_desc(&mttiff_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &mttiff_extension_desc));

        CommonExtDecoderTest::CreateDecoder();
    }

};
class MtTiffExtDecoderTest :
    public ::testing::WithParamInterface<std::tuple<std::string, mtimgcodecSampleFormat_t>>,
    public MtTiffExtDecoderTestBase
{
public:
    void SetUp() override
    {
        image_path = std::get<0>(GetParam());
        sample_format = std::get<1>(GetParam());
        MtTiffExtDecoderTestBase::SetUp();
    }
public:
    std::string image_path;
    mtimgcodecSampleFormat_t sample_format;
};

TEST_P(MtTiffExtDecoderTest, SingleImage)
{
    if (image_path.find("jpeg") != std::string::npos) {
        int mtjpeg_major = -1, mtjpeg_minor = -1;
        if (MTJPEG_STATUS_SUCCESS != mtjpegGetProperty(MAJOR_VERSION, &mtjpeg_major) ||
            MTJPEG_STATUS_SUCCESS != mtjpegGetProperty(MINOR_VERSION, &mtjpeg_minor) ||
            mtjpeg_major * 1000 + mtjpeg_minor * 10 < 11060
        ) {
            GTEST_SKIP() << "This test requires mtJPEG.";
        }
    }

#if defined(_WIN32) || defined(_WIN64)
    if (CC_major < 7) {
        GTEST_SKIP() << "On Windows, nvCOMP deflate requires sm_70 or higher to work.";
    }
#endif
    TestSingleImage(image_path, sample_format);
}

#if SKIP_MTTIFF_WITH_NVCOMP_TESTS_ENABLED
    #pragma message("Skipping mtTIFF tests that require nvCOMP")
    GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(MtTiffExtDecoderTest);
#else
INSTANTIATE_TEST_SUITE_P(MTTIFF_DECODE,
    MtTiffExtDecoderTest,
    Combine(
        Values(
            "tiff/cat-1245673_640.tiff",
            "tiff/cat-1245673_300572.tiff",
            "tiff/cat-300572_640_grayscale.tiff"
        ), Values (
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_BGR,
            MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_BGR,
            MTIMGCODEC_SAMPLEFORMAT_P_Y
        )
    )
);

INSTANTIATE_TEST_SUITE_P(MTTIFF_DECODE_FP32_TO_UINT8,
    MtTiffExtDecoderTest,
    Combine(
        Values(
            "tiff/cat-300572_640_fp32.tiff"
        ), Values (
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_BGR,
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_BGR
        )
    )
);
#endif

class MtTiffExtDecoderTestWithoutNvCOMP : public MtTiffExtDecoderTest {};

TEST_P(MtTiffExtDecoderTestWithoutNvCOMP, SingleImage)
{
    if (image_path.find("jpeg") != std::string::npos) {
        int mtjpeg_major = -1, mtjpeg_minor = -1;
        if (MTJPEG_STATUS_SUCCESS != mtjpegGetProperty(MAJOR_VERSION, &mtjpeg_major) ||
            MTJPEG_STATUS_SUCCESS != mtjpegGetProperty(MINOR_VERSION, &mtjpeg_minor) ||
            mtjpeg_major * 1000 + mtjpeg_minor * 10 < 11060
        ) {
            GTEST_SKIP() << "This test requires mtJPEG";
        }
    }
    TestSingleImage(image_path, sample_format);
}

INSTANTIATE_TEST_SUITE_P(MTTIFF_DECODE_WITHOUT_COMPRESSION,
    MtTiffExtDecoderTestWithoutNvCOMP,
    Combine(
        Values(
            "tiff/cat-300572_640_no_compression.tiff",
            // "tiff/cat-300572_640_jpeg_compression.tiff", // This test fails in gitlab with musa 11.3, but should be skipped. (which it does with manual testing). It also fails for some reason with musa 11.8 on A100 (other gpus work fine)
            // "tiff/cat-300572_640_ycbcr.tiff", // This test fails in gitlab with musa 11.3, but should be skipped. (which it does with manual testing). It also fails for some reason with musa 11.8 on A100 (other gpus work fine)
            "tiff/cat-300572_640_palette.tiff"
        ), Values (
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_BGR,
            MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_BGR,
            MTIMGCODEC_SAMPLEFORMAT_P_Y
        )
    )
);

#if SKIP_MTTIFF_WITH_NVCOMP_TESTS_ENABLED
    #pragma message("Skipping mtTIFF tests that require nvCOMP")
#else

class MtTiffExtDecoderTestROI :
    public ::testing::WithParamInterface<std::tuple<std::string, uint32_t, uint32_t, uint32_t, uint32_t>>,
    public MtTiffExtDecoderTestBase
{};

TEST_P(MtTiffExtDecoderTestROI, SingleImage)
{
#if defined(_WIN32) || defined(_WIN64)
    if (CC_major < 7) {
        GTEST_SKIP() << "On Windows, nvCOMP deflate requires sm_70 or higher to work.";
    }
#endif

    mtimgcodecRegion_t region1{MTIMGCODEC_STRUCTURE_TYPE_REGION, sizeof(mtimgcodecRegion_t), nullptr, 2};
    region1.start[0] = std::get<1>(GetParam());
    region1.start[1] = std::get<2>(GetParam());
    region1.end[0] = std::get<3>(GetParam());
    region1.end[1] = std::get<4>(GetParam());

    TestSingleImage(std::get<0>(GetParam()), MTIMGCODEC_SAMPLEFORMAT_I_RGB, region1);
    TestSingleImage(std::get<0>(GetParam()), MTIMGCODEC_SAMPLEFORMAT_P_BGR, region1);
}

INSTANTIATE_TEST_SUITE_P(MTTIFF_DECODE_ROI,
    MtTiffExtDecoderTestROI,
    Values(
        std::tuple{"tiff/cat-300572_640.tiff", 0, 0, 536, 640},
        std::tuple{"tiff/cat-300572_640.tiff", 100, 150, 275, 598},
        std::tuple{"tiff/cat-300572_640.tiff", 123, 456, 124, 457}
    )
);

INSTANTIATE_TEST_SUITE_P(MTTIFF_DECODE_ROI_TILED,
    MtTiffExtDecoderTestROI,
    Values(
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 0, 0, 536, 640},
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 123, 456, 124, 457},
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 32, 48, 64, 96},
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 30, 40, 68, 100},
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 34, 60, 60, 90},
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 128, 240, 320, 624},
        std::tuple{"tiff/cat-300572_640_tiled.tiff", 120, 230, 300, 620}
    )
);

INSTANTIATE_TEST_SUITE_P(MTTIFF_DECODE_ROI_STRIPED,
    MtTiffExtDecoderTestROI,
    Values(
        std::tuple{"tiff/cat-300572_640_striped.tiff", 0, 0, 536, 640},
        std::tuple{"tiff/cat-300572_640_striped.tiff", 123, 456, 124, 457},
        std::tuple{"tiff/cat-300572_640_striped.tiff", 5, 0, 10, 640},
        std::tuple{"tiff/cat-300572_640_striped.tiff", 3, 0, 11, 640},
        std::tuple{"tiff/cat-300572_640_striped.tiff", 6, 10, 9, 600},
        std::tuple{"tiff/cat-300572_640_striped.tiff", 15, 0, 100, 640},
        std::tuple{"tiff/cat-300572_640_striped.tiff", 13, 42, 99, 620}
    )
);
#endif

}} // namespace mtimgcodec::test
