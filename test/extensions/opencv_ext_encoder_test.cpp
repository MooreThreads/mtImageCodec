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

#include <extensions/opencv/opencv_ext.h>
#include <gtest/gtest.h>
#include <mtimgcodec.h>
#include <parsers/bmp.h>
#include <parsers/jpeg.h>
#include <parsers/jpeg2k.h>
#include <parsers/parser_test_utils.h>
#include <parsers/png.h>
#include <parsers/pnm.h>
#include <parsers/tiff.h>
#include <parsers/webp.h>
#include <test_utils.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "common_ext_encoder_test.h"
#include "mtimgcodec_tests.h"

namespace mtimgcodec { namespace test {

class OpenCVExtTestBase : public CommonExtEncoderTest
{
  public:

    void SetUp() override
    {
        CommonExtEncoderTest::SetUp();

        mtimgcodecExtensionDesc_t jpeg_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_jpeg_parser_extension_desc(&jpeg_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &jpeg_parser_extension_desc));

        mtimgcodecExtensionDesc_t jpeg2k_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_jpeg2k_parser_extension_desc(&jpeg2k_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &jpeg2k_parser_extension_desc));

        mtimgcodecExtensionDesc_t png_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_png_parser_extension_desc(&png_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &png_parser_extension_desc));

        mtimgcodecExtensionDesc_t bmp_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_bmp_parser_extension_desc(&bmp_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &bmp_parser_extension_desc));

        mtimgcodecExtensionDesc_t pnm_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_pnm_parser_extension_desc(&pnm_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &pnm_parser_extension_desc));

        mtimgcodecExtensionDesc_t tiff_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_tiff_parser_extension_desc(&tiff_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &tiff_parser_extension_desc));

        mtimgcodecExtensionDesc_t webp_parser_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_webp_parser_extension_desc(&webp_parser_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &webp_parser_extension_desc));

        mtimgcodecExtensionDesc_t opencv_extension_desc{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), 0};
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_opencv_extension_desc(&opencv_extension_desc));
        extensions_.emplace_back();
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extensions_.back(), &opencv_extension_desc));

        color_spec_ = MTIMGCODEC_COLORSPEC_SRGB;
        sample_format_ = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        jpeg_encoding_ = MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT;
        jpeg_optimized_huffman_ = 0;
        jpeg2k_stream_type_ = MTIMGCODEC_JPEG2K_STREAM_JP2;
        jpeg2k_irreversible_encoding_ = 0;

        CommonExtEncoderTest::CreateDecoderAndEncoder();
    }

    void TearDown() override
    {
         CommonExtEncoderTest::TearDown();
    }
};

class OpenCVExtTest : 
    public OpenCVExtTestBase,
    public ::testing::TestWithParam<std::tuple<
        mtimgcodecSampleFormat_t, mtimgcodecChromaSubsampling_t, int, std::string, mtimgcodecProcessingStatus_t
    >>
{
public:
    void SetUp() override
    {
        OpenCVExtTestBase::SetUp();
    }
    void TearDown() override
    {
        OpenCVExtTestBase::TearDown();
    }
};


TEST_P(OpenCVExtTest, ValidFormatAndParameters)
{
    sample_format_ = std::get<0>(GetParam());
    chroma_subsampling_ = std::get<1>(GetParam());
    jpeg_optimized_huffman_ = std::get<2>(GetParam());
    jpeg2k_irreversible_encoding_ = std::get<2>(GetParam());
    std::string codec_name = std::get<3>(GetParam());

    if (codec_name == "webp") {
        // set lossless compression
        encode_params_.quality = 101;
    }

    TestEncodeDecodeSingleImage(codec_name, std::get<4>(GetParam()));
}

INSTANTIATE_TEST_SUITE_P(TEST_DECODE_ENCODE_SIMILAR_WITH_VARIOUS_FORMATS, OpenCVExtTest,
    testing::Combine(
        testing::Values(
            MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED, MTIMGCODEC_SAMPLEFORMAT_P_Y,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_I_BGR, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED
        ),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(0),
        testing::Values("png", "bmp", "jpeg", "jpeg2k", "pnm", "tiff", "webp"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_DECODE_ENCODE_JPEG_DIFFERENT_SAMPLING, OpenCVExtTest,
    testing::Combine(
        testing::Values(
            MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED, MTIMGCODEC_SAMPLEFORMAT_P_Y,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_I_BGR, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED
        ),
        testing::Values(MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_411),
        testing::Values(0),
        testing::Values("jpeg"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_DECODE_ENCODE_JPEG_OPTIMIZED_HUFFMAN, OpenCVExtTest,
    testing::Combine(
        testing::Values(
            MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED, MTIMGCODEC_SAMPLEFORMAT_P_Y,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_I_BGR, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED
        ),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(1),
        testing::Values("jpeg"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_DECODE_ENCODE_JPEG2K_IRREVERSIBLE, OpenCVExtTest,
    testing::Combine(
        testing::Values(
            MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED, MTIMGCODEC_SAMPLEFORMAT_P_Y,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_I_BGR, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED
        ),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(1),
        testing::Values("jpeg2k"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
    )
);

class OpenCVExtTestWithAlpha: public OpenCVExtTest
{};

TEST_P(OpenCVExtTestWithAlpha, ValidFormatAndParameters)
{
    sample_format_ = std::get<0>(GetParam());
    chroma_subsampling_ = std::get<1>(GetParam());
    jpeg_optimized_huffman_ = std::get<2>(GetParam());
    jpeg2k_irreversible_encoding_ = std::get<2>(GetParam());
    std::string codec_name = std::get<3>(GetParam());

    if (codec_name == "webp") {
        // set lossless compression
        encode_params_.quality = 101;
    }

    TestEncodeDecodeSingleImage(codec_name, std::get<4>(GetParam()), true);
}

INSTANTIATE_TEST_SUITE_P(TEST_DECODE_ENCODE_SIMILAR_WITH_VARIOUS_FORMATS, OpenCVExtTestWithAlpha,
    testing::Combine(
        testing::Values(MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED
        ),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(0),
        testing::Values("png", "jpeg2k", "tiff", "webp"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_DECODE_ENCODE_JPEG2K_IRREVERSIBLE, OpenCVExtTestWithAlpha,
    testing::Combine(
        testing::Values(MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED
        ),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(1),
        testing::Values("jpeg2k"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SUCCESS)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_NEGATIVE_PLANAR_UNCHANGED, OpenCVExtTestWithAlpha,
    testing::Combine(
        testing::Values(MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR, MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(0),
        testing::Values("jpeg", "pnm"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_NUM_PLANES_UNSUPPORTED)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_NEGATIVE_INTERLEAVED_UNCHANGED, OpenCVExtTestWithAlpha,
    testing::Combine(
        testing::Values(MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_I_BGR, MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(0),
        testing::Values("jpeg", "pnm"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_NEGATIVE_WITHOUT_UNCHANGED, OpenCVExtTestWithAlpha,
    testing::Combine(
        testing::Values(
            MTIMGCODEC_SAMPLEFORMAT_P_RGB, MTIMGCODEC_SAMPLEFORMAT_P_BGR,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB, MTIMGCODEC_SAMPLEFORMAT_I_BGR
        ),
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(0),
        testing::Values("png", "bmp", "jpeg2k", "tiff", "webp"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED)
    )
);

class OpenCVExtNegativeTest :
    public OpenCVExtTestBase,
    public ::testing::TestWithParam<std::tuple<
        mtimgcodecChromaSubsampling_t, mtimgcodecJpegEncoding_t, std::string, mtimgcodecProcessingStatus_t
    >>
{
public:
    void SetUp() override
    {
        OpenCVExtTestBase::SetUp();
    }
    void TearDown() override
    {
        OpenCVExtTestBase::TearDown();
    }
};

TEST_P(OpenCVExtNegativeTest, InvalidEncodeSetting)
{
    chroma_subsampling_ = std::get<0>(GetParam());
    jpeg_encoding_ = std::get<1>(GetParam());

    TestEncodeDecodeSingleImage(std::get<2>(GetParam()), std::get<3>(GetParam()));
}

INSTANTIATE_TEST_SUITE_P(TEST_JPEG_ENCODING, OpenCVExtNegativeTest,
    testing::Combine(
        testing::Values(MTIMGCODEC_SAMPLING_444),
        testing::Values(
            MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN,
            MTIMGCODEC_JPEG_ENCODING_LOSSLESS_HUFFMAN,
            MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_SEQUENTIAL_DCT_HUFFMAN,
            MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_PROGRESSIVE_DCT_HUFFMAN,
            MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_LOSSLESS_HUFFMAN,
            MTIMGCODEC_JPEG_ENCODING_RESERVED_FOR_JPEG_EXTENSIONS,
            MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_ARITHMETIC,
            MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_ARITHMETIC,
            MTIMGCODEC_JPEG_ENCODING_LOSSLESS_ARITHMETIC,
            MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_SEQUENTIAL_DCT_ARITHMETIC,
            MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_PROGRESSIVE_DCT_ARITHMETIC,
            MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_LOSSLESS_ARITHMETIC
        ),
        testing::Values("jpeg"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED)
    )
);

INSTANTIATE_TEST_SUITE_P(TEST_OTHER_FORMATS_SUBSAMPLING, OpenCVExtNegativeTest,
    testing::Combine(
        testing::Values(MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_422 , MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_411),
        testing::Values(MTIMGCODEC_JPEG_ENCODING_UNKNOWN),
        testing::Values("png", "bmp", "jpeg2k", "pnm", "tiff", "webp"),
        testing::Values(MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED)
    )
);

}} // namespace mtimgcodec::test
