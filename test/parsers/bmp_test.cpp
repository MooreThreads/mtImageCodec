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
#include "parsers/bmp.h"
#include "parsers/parser_test_utils.h"
#include "mtimgcodec_tests.h"
#include <mtimgcodec.h>
#include <string>
#include <fstream>
#include <vector>
#include <cstring>

namespace mtimgcodec {
namespace test {

class BMPParserPluginTest : public ::testing::Test
{
  public:
    BMPParserPluginTest()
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

        bmp_parser_extension_desc_.struct_type = MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC;
        bmp_parser_extension_desc_.struct_size = sizeof(mtimgcodecExtensionDesc_t);
        bmp_parser_extension_desc_.struct_next = nullptr;
         ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
            get_bmp_parser_extension_desc(&bmp_parser_extension_desc_));
        mtimgcodecExtensionCreate(instance_, &bmp_parser_extension_, &bmp_parser_extension_desc_);
    }

    void TearDown() override {
        if (stream_handle_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
                mtimgcodecCodeStreamDestroy(stream_handle_));
        mtimgcodecExtensionDestroy(bmp_parser_extension_);
        mtimgcodecInstanceDestroy(instance_);
    }

    mtimgcodecImageInfo_t expected_cat_111793_640() {
        mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
        info.num_planes = 3;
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
    mtimgcodecExtensionDesc_t bmp_parser_extension_desc_{};
    mtimgcodecExtension_t bmp_parser_extension_;
    mtimgcodecCodeStream_t stream_handle_ = nullptr;
};

TEST_F(BMPParserPluginTest, RGB) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/bmp/cat-111793_640.bmp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    expect_eq(expected_cat_111793_640(), info);
}

TEST_F(BMPParserPluginTest, RGB_FromHostMem) {
    auto buffer = read_file(resources_dir + "/bmp/cat-111793_640.bmp");
    LoadImageFromHostMemory(instance_, stream_handle_, buffer.data(), buffer.size());
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    expect_eq(expected_cat_111793_640(), info);
}

TEST_F(BMPParserPluginTest, Grayscale) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/bmp/cat-111793_640_grayscale.bmp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_111793_640();
    expected_info.color_spec = MTIMGCODEC_COLORSPEC_GRAY;
    expected_info.num_planes = 1;
    expected_info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_Y;
    expect_eq(expected_info, info);
}


TEST_F(BMPParserPluginTest, Palette_1Bit) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/bmp/cat-111793_640_palette_1bit.bmp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_111793_640();
    expected_info.color_spec = MTIMGCODEC_COLORSPEC_GRAY;
    expected_info.num_planes = 1;
    expected_info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_Y;
    expect_eq(expected_info, info);
}


TEST_F(BMPParserPluginTest, Palette_8Bit) {
    LoadImageFromFilename(instance_, stream_handle_, resources_dir + "/bmp/cat-111793_640_palette_8bit.bmp");
    mtimgcodecImageInfo_t info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS,
        mtimgcodecCodeStreamGetImageInfo(stream_handle_, &info));
    auto expected_info = expected_cat_111793_640();
    expected_info.num_planes = 3;
    expected_info.sample_format = MTIMGCODEC_SAMPLEFORMAT_P_RGB;
    expect_eq(expected_info, info);
}

}  // namespace test
}  // namespace mtimgcodec
