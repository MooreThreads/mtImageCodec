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

#include <gtest/gtest.h>
#include "parsers/jpeg.h"
#include "parsers/parser_test_utils.h"
#include "mtimgcodec_tests.h"
#include <mtimgcodec.h>
#include <string>
#include <fstream>
#include <vector>
#include <cstring>

namespace mtimgcodec {
namespace test {

static int NormalizeAngle(int degrees)
{
    return (degrees % 360 + 360) % 360;
}

class JPEGParserPluginTest : public ::testing::Test
{
  public:
    JPEGParserPluginTest()
    {
    }

    void SetUp() override
    {
        mtimgcodecInstanceCreateInfo_t create_info{MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, sizeof(mtimgcodecInstanceCreateInfo_t), 0};
        create_info.create_debug_messenger = 1;
        create_info.message_severity = MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEFAULT;
        create_info.message_category = MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_ALL;

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
            mtimgcodecInstanceCreate(&instance_, &create_info));

        jpeg_parser_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        jpeg_parser_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        jpeg_parser_extension_desc_.struct_next = nullptr;
         ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
            get_jpeg_parser_extension_desc(&jpeg_parser_extension_desc_));
        mtimgcodecExtensionCreate(instance_, &jpeg_parser_extension_, &jpeg_parser_extension_desc_);
    }

    void TearDown() override {
        if (stream_handle_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
                mtimgcodecCodeStreamDestroy(stream_handle_));
        mtimgcodecExtensionDestroy(jpeg_parser_extension_);
        mtimgcodecInstanceDestroy(instance_);
    }

    mtimgcodecInstance_t instance_;
    mtimgcodecExtensionDesc_t jpeg_parser_extension_desc_{};
    mtimgcodecExtension_t jpeg_parser_extension_;
    mtimgcodecCodeStream_t stream_handle_ = nullptr;
};

TEST_F(JPEGParserPluginTest, YCC_410) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_410.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_410, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(426, info.plane_info[p].height);
        EXPECT_EQ(640, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}

TEST_F(JPEGParserPluginTest, YCC_410_Extended_JPEG_info) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_410.jpg");
    mtimgcodecJpegImageInfo_t jpeg_info{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), 0};
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), &jpeg_info};

    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_410, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(426, info.plane_info[p].height);
        EXPECT_EQ(640, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }

    EXPECT_EQ(MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT, jpeg_info.encoding);
}


TEST_F(JPEGParserPluginTest, YCC_411) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_411.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_411, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(426, info.plane_info[p].height);
        EXPECT_EQ(640, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}


TEST_F(JPEGParserPluginTest, YCC_420) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_420.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_420, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(p == 0 ? 426 : 213, info.plane_info[p].height);
        EXPECT_EQ(p == 0 ? 640 : 320, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}


TEST_F(JPEGParserPluginTest, YCC_422) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_422.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_422, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(426, info.plane_info[p].height);
        EXPECT_EQ(p == 0 ? 640 : 320, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}


TEST_F(JPEGParserPluginTest, YCC_440) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_440.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_440, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(p == 0 ? 426 : 213, info.plane_info[p].height);
        EXPECT_EQ(640, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}


TEST_F(JPEGParserPluginTest, YCC_444) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_444.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_444, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(426, info.plane_info[p].height);
        EXPECT_EQ(640, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}

TEST_F(JPEGParserPluginTest, Gray) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_gray.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_Y, info.sample_format);
    EXPECT_EQ(1, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_GRAY, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_GRAY, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(426, info.plane_info[p].height);
        EXPECT_EQ(640, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}


TEST_F(JPEGParserPluginTest, CMYK) {  // TODO(janton) : get a permissive license free image
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/cmyk-dali.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(4, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_CMYK, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_UNSUPPORTED, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(616, info.plane_info[p].height);
        EXPECT_EQ(792, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}

TEST_F(JPEGParserPluginTest, YCCK) {  // TODO(janton) : get a permissive license free image
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/ycck_colorspace.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(4, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_YCCK, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_UNSUPPORTED, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(512, info.plane_info[p].height);
        EXPECT_EQ(512, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}

TEST_F(JPEGParserPluginTest, File_vs_MemoryStream)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/padlock-406986_640_420.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));

    auto buffer = read_file(resources_dir + "/jpeg/padlock-406986_640_420.jpg");
    LoadImageFromHostMemory(instance_, stream_handle_, buffer.data(), buffer.size());
    mtimgcodecImageInfo_t info2{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};

    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info2));

    EXPECT_EQ(info.struct_type, info2.struct_type);
    EXPECT_EQ(info.struct_size, info2.struct_size);
    EXPECT_EQ(info.struct_next, info2.struct_next);
    EXPECT_STREQ(info.codec_name, info2.codec_name);
    EXPECT_EQ(info.color_spec, info2.color_spec);
    EXPECT_EQ(info.chroma_subsampling, info2.chroma_subsampling);
    EXPECT_EQ(info.sample_format, info2.sample_format);
    EXPECT_EQ(info.orientation.struct_type, info2.orientation.struct_type);
    EXPECT_EQ(info.orientation.struct_size, info2.orientation.struct_size);
    EXPECT_EQ(info.orientation.struct_next, info2.orientation.struct_next);
    EXPECT_EQ(info.orientation.rotated, info2.orientation.rotated);
    EXPECT_EQ(info.orientation.flip_x, info2.orientation.flip_x);
    EXPECT_EQ(info.orientation.flip_y, info2.orientation.flip_y);
    EXPECT_EQ(info.region.struct_type, info.region.struct_type);
    EXPECT_EQ(info.region.struct_size, info.region.struct_size);
    EXPECT_EQ(info.region.struct_next, info.region.struct_next);
    EXPECT_EQ(info.region.ndim, info.region.ndim);
    for (int d = 0; d < info.region.ndim; d++) {
        EXPECT_EQ(info.region.start[d], info2.region.start[d]);
        EXPECT_EQ(info.region.end[d], info2.region.end[d]);
    }
    EXPECT_EQ(info.num_planes, info2.num_planes);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(info.plane_info[p].struct_type, info2.plane_info[p].struct_type);
        EXPECT_EQ(info.plane_info[p].struct_size, info2.plane_info[p].struct_size);
        EXPECT_EQ(info.plane_info[p].struct_next, info2.plane_info[p].struct_next);
        EXPECT_EQ(info.plane_info[p].width, info2.plane_info[p].width);
        EXPECT_EQ(info.plane_info[p].height, info2.plane_info[p].height);
        EXPECT_EQ(info.plane_info[p].row_stride, info2.plane_info[p].row_stride);
        EXPECT_EQ(info.plane_info[p].num_channels, info2.plane_info[p].num_channels);
        EXPECT_EQ(info.plane_info[p].sample_type, info2.plane_info[p].sample_type);
        EXPECT_EQ(info.plane_info[p].precision, info2.plane_info[p].precision);
    }
    EXPECT_EQ(info.buffer, info2.buffer);
    EXPECT_EQ(info.buffer_size, info2.buffer_size);
    EXPECT_EQ(info.buffer_kind, info2.buffer_kind);
    EXPECT_EQ(info.cuda_stream, info2.cuda_stream);
}

TEST_F(JPEGParserPluginTest, Error_CreateStream_Empty)
{
    std::vector<uint8_t> empty;
    ASSERT_NE(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamCreateFromHostMem(instance_, &stream_handle_, empty.data(), empty.size()));
}

TEST_F(JPEGParserPluginTest, Error_CreateStream_BadSOI) {
  auto buffer = read_file(resources_dir + "/jpeg/padlock-406986_640_420.jpg");
  EXPECT_EQ(0xd8, buffer[1]);  // A valid JPEG starts with ff d8 (Start Of Image marker)...
  buffer[1] = 0xc0;            // ...but we make it ff c0, which is Start Of Frame
  EXPECT_EQ(MTIMGCODEC_STATUS_SUCCESS,
    mtimgcodecCodeStreamCreateFromHostMem(instance_, &stream_handle_, buffer.data(), buffer.size()));
  mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};  
  EXPECT_NE(MTIMGCODEC_STATUS_SUCCESS,
    mtimgcodecCodeStreamGetImageInfo(stream_handle_, &image_info));    
}

TEST_F(JPEGParserPluginTest, Error_GetInfo_NoSOF) {
    auto buffer = read_file(resources_dir + "/jpeg/padlock-406986_640_420.jpg");
    // We change Start Of Frame marker into a Comment marker
    auto bad = replace(buffer, {0xff, 0xc0}, {0xff, 0xfe});
    // It can match the JPEG parser
    EXPECT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamCreateFromHostMem(instance_, &stream_handle_, bad.data(), bad.size()));
    // Fails to GetInfo (actual parsing) because there's no valid SOF marker
    mtimgcodecImageInfo_t info;
    ASSERT_NE(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
}

TEST_F(JPEGParserPluginTest, Padding)
{
    /* https://www.w3.org/Graphics/JPEG/itu-t81.pdf section B.1.1.2 Markers
   * Any marker may optionally be preceded by any number of fill bytes,
   * which are bytes assigned code X’FF’ */
    auto buffer = read_file(resources_dir + "/jpeg/padlock-406986_640_420.jpg");
    auto padded = replace(buffer, {0xff, 0xe0}, {0xff, 0xff, 0xff, 0xff, 0xe0});
    padded = replace(padded, {0xff, 0xe1}, {0xff, 0xff, 0xe1});
    padded = replace(padded, {0xff, 0xdb}, {0xff, 0xff, 0xff, 0xdb});
    padded = replace(padded, {0xff, 0xc0}, {0xff, 0xff, 0xff, 0xff, 0xff, 0xc0});
    EXPECT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamCreateFromHostMem(instance_, &stream_handle_, padded.data(), padded.size()));
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(MTIMGCODEC_SAMPLEFORMAT_P_RGB, info.sample_format);
    EXPECT_EQ(3, info.num_planes);
    EXPECT_EQ(MTIMGCODEC_COLORSPEC_SYCC, info.color_spec);
    EXPECT_EQ(MTIMGCODEC_SAMPLING_420, info.chroma_subsampling);
    EXPECT_EQ(0, info.orientation.rotated);
    EXPECT_FALSE(info.orientation.flip_x);
    EXPECT_FALSE(info.orientation.flip_y);
    for (int p = 0; p < info.num_planes; p++) {
        EXPECT_EQ(p == 0 ? 426 : 213, info.plane_info[p].height);
        EXPECT_EQ(p == 0 ? 640 : 320, info.plane_info[p].width);
        EXPECT_EQ(1, info.plane_info[p].num_channels);
        EXPECT_EQ(MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8, info.plane_info[p].sample_type);
    }
}

TEST_F(JPEGParserPluginTest, EXIF_NoOrientation)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_no_orientation.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(0, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(false, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_Horizontal)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_horizontal.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(0, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(false, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_MirrorHorizontal)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_mirror_horizontal.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(0, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(true, info.orientation.flip_x);
    EXPECT_EQ(false, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_Rotate180)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_rotate_180.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(180, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(false, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_MirrorVertical)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_mirror_vertical.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(0, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(true, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_MirrorHorizontalRotate270)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_mirror_horizontal_rotate_270.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(360 - 270, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(true, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_Rotate90)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_rotate_90.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(360 - 90, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(false, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_MirrorHorizontalRotate90)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_mirror_horizontal_rotate_90.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(360 - 90, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(true, info.orientation.flip_y);
}

TEST_F(JPEGParserPluginTest, EXIF_Rotate270)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/jpeg/exif/padlock-406986_640_rotate_270.jpg");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    EXPECT_EQ(360 - 270, NormalizeAngle(info.orientation.rotated));
    EXPECT_EQ(false, info.orientation.flip_x);
    EXPECT_EQ(false, info.orientation.flip_y);
}

}  // namespace test
}  // namespace mtimgcodec