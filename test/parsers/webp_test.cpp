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
#include <mtimgcodec.h>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include "mtimgcodec_tests.h"
#include "parsers/parser_test_utils.h"
#include "parsers/webp.h"

namespace mtimgcodec { namespace test {

class WebpParserPluginTest : public ::testing::Test
{
  public:
    WebpParserPluginTest() {}

    void SetUp() override
    {
        mtimgcodecInstanceCreateInfo_t create_info{MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, sizeof(mtimgcodecInstanceCreateInfo_t), 0};
        create_info.create_debug_messenger = 1;
        create_info.message_severity = MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEFAULT;
        create_info.message_category = MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_ALL;

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecInstanceCreate(&instance_, &create_info));

        webp_parser_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        webp_parser_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        webp_parser_extension_desc_.struct_next = nullptr;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, get_webp_parser_extension_desc(&webp_parser_extension_desc_));
        mtimgcodecExtensionCreate(instance_, &webp_parser_extension_, &webp_parser_extension_desc_);
    }

    void TearDown() override
    {
        if (stream_handle_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamDestroy(stream_handle_));
        mtimgcodecExtensionDestroy(webp_parser_extension_);
        mtimgcodecInstanceDestroy(instance_);
    }


    mtimgcodecImageInfo_t expected_cat_2184682_640()
    {
        mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        info.num_planes = 3;
        info.color_spec = MTIMGCODEC_COLORSPEC_SRGB;
        info.chroma_subsampling = MTIMGCODEC_SAMPLING_NONE;
        info.orientation = {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, false, false};
        for (int p = 0; p < info.num_planes; p++) {
            info.plane_info[p].height = 398;
            info.plane_info[p].width = 640;
            info.plane_info[p].num_channels = 1;
            info.plane_info[p].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8;
            info.plane_info[p].precision = 8;
        }
        return info;
    }

    mtimgcodecImageInfo_t expected_cat_3113513_640()
    {
        mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        info.num_planes = 3;
        info.color_spec = MTIMGCODEC_COLORSPEC_SRGB;
        info.chroma_subsampling = MTIMGCODEC_SAMPLING_NONE;
        info.orientation = {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, false, false};
        for (int p = 0; p < info.num_planes; p++) {
            info.plane_info[p].height = 299;
            info.plane_info[p].width = 640;
            info.plane_info[p].num_channels = 1;
            info.plane_info[p].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8;
            info.plane_info[p].precision = 8;
        }
        return info;
    }

    mtimgcodecImageInfo_t expected_camel_1987672_640()
    {
        mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        info.num_planes = 4;
        info.color_spec = MTIMGCODEC_COLORSPEC_SRGB;
        info.chroma_subsampling = MTIMGCODEC_SAMPLING_NONE;
        info.orientation = {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, false, false};
        for (int p = 0; p < info.num_planes; p++) {
            info.plane_info[p].height = 426;
            info.plane_info[p].width = 640;
            info.plane_info[p].num_channels = 1;
            info.plane_info[p].sample_type = MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8;
            info.plane_info[p].precision = 8;
        }
        return info;
    }

    mtimgcodecInstance_t instance_;
    mtimgcodecExtensionDesc_t webp_parser_extension_desc_{};
    mtimgcodecExtension_t webp_parser_extension_;
    mtimgcodecCodeStream_t stream_handle_ = nullptr;
};

TEST_F(WebpParserPluginTest, Lossy)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/lossy/cat-3113513_640.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    expect_eq(expected_cat_3113513_640(), info);
}

TEST_F(WebpParserPluginTest, Lossy_FromHostMem)
{
    auto buffer = read_file(resources_dir + "/webp/lossy/cat-3113513_640.webp");
    LoadImageFromHostMemory(instance_, stream_handle_, buffer.data(), buffer.size());
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    expect_eq(expected_cat_3113513_640(), info);
}

TEST_F(WebpParserPluginTest, Lossless)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/lossless/cat-3113513_640.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    expect_eq(expected_cat_3113513_640(), info);
}

TEST_F(WebpParserPluginTest, LosslessAlpha)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/lossless_alpha/camel-1987672_640.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    expect_eq(expected_camel_1987672_640(), info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_Horizontal)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_horizontal.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 0;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y =0;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_MirrorHorizontal)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_mirror_horizontal.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 0;
    expected_info.orientation.flip_x= 1;
    expected_info.orientation.flip_y =0;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_Rotate180)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_rotate_180.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 180;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y =0;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_MirrorVertical)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_mirror_vertical.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 0;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y= 1;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_MirrorHorizontalRotate270)
{
    LoadImageFromFilename(
        instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_mirror_horizontal_rotate_270.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 360 - 270;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y= 1;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_Rotate90)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_rotate_90.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 360 - 90;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y =0;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_MirrorHorizontalRotate90)
{
    LoadImageFromFilename(
        instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_mirror_horizontal_rotate_90.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 360 - 90;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y= 1;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_Rotate270)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_rotate_270.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 360 - 270;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y =0;
    expect_eq(expected_info, info);
}

TEST_F(WebpParserPluginTest, EXIF_Orientation_NoOrientation)
{
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/webp/exif_orientation/cat-lossy-2184682_640_no_orientation.webp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_2184682_640();
    expected_info.orientation.rotated = 0;
    expected_info.orientation.flip_x =0;
    expected_info.orientation.flip_y =0;
    expect_eq(expected_info, info);
}

}} // namespace mtimgcodec::test
