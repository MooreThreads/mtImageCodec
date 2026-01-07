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
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <mtimgcodec.h>

#include "can_de_en_code_common.h"
#include "parsers/bmp.h"
#include "parsers/parser_test_utils.h"

using ::testing::Bool;
using ::testing::Combine;
using ::testing::TestWithParam;
using ::testing::Values;

namespace mtimgcodec { namespace test {

namespace {
static unsigned char small_bmp[] = {0x42, 0x4D, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1A, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0xFF, 0x00};

using test_case_tuple_t =
    std::tuple<const std::vector<std::vector<mtimgcodecProcessingStatus_t>>*, bool, const std::vector<mtimgcodecProcessingStatus_t>*>;

class MockDecoderPlugin
{
  public:
    explicit MockDecoderPlugin(const mtimgcodecFrameworkDesc_t* framework, const std::vector<mtimgcodecProcessingStatus_t>& return_status)
        : return_status_(return_status)
        , decoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC, sizeof(mtimgcodecDecoderDesc_t), NULL,
              this,                // instance
              "mock_test_decoder", // id
              "bmp",               // codec_type
              MTIMGCODEC_BACKEND_KIND_CPU_ONLY,
              static_create, static_destroy, static_can_decode, static_decode_sample, nullptr, nullptr}
        , i_(0)
    {
    }
    mtimgcodecDecoderDesc_t* getDecoderDesc() { return &decoder_desc_; }

  private:
    static mtimgcodecStatus_t static_create(
        void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    {
        *decoder = static_cast<mtimgcodecDecoder_t>(instance);
        return MTIMGCODEC_STATUS_SUCCESS;
    }
    static mtimgcodecStatus_t static_destroy(mtimgcodecDecoder_t decoder) { return MTIMGCODEC_STATUS_SUCCESS; }

    static mtimgcodecProcessingStatus_t static_can_decode(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        auto handle = reinterpret_cast<MockDecoderPlugin*>(decoder);
        return handle->return_status_[handle->i_++];  // TODO(janton): this only works if we don't parallelize canDecode!
    }
    
    static mtimgcodecStatus_t static_decode_sample(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    const std::vector<mtimgcodecProcessingStatus_t>& return_status_;
    mtimgcodecDecoderDesc_t decoder_desc_;
    int i_;
};

struct MockCodecExtensionFactory
{
  public:
    explicit MockCodecExtensionFactory(const std::vector<std::vector<mtimgcodecProcessingStatus_t>>* statuses)
        : desc_{MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, sizeof(mtimgcodecExtensionDesc_t), nullptr, this, "test_extension", MTIMGCODEC_VER, MTIMGCODEC_EXT_API_VER, static_extension_create,
              static_extension_destroy}
        , statuses_(statuses)

    {
    }

    mtimgcodecExtensionDesc_t* getExtensionDesc() { return &desc_; };

    struct Extension
    {
        explicit Extension(const mtimgcodecFrameworkDesc_t* framework, const std::vector<std::vector<mtimgcodecProcessingStatus_t>>* statuses)
            : framework_(framework)
            , statuses_(statuses)
        {
            decoders_.reserve(statuses_->size());
            for (auto& item : *statuses_)
            {
                decoders_.emplace_back(framework, item);
                framework->registerDecoder(framework->instance, decoders_.back().getDecoderDesc(), MTIMGCODEC_PRIORITY_NORMAL);
            }
        }
        ~Extension()
        {
            for (auto& item : decoders_) {
                framework_->unregisterDecoder(framework_->instance, item.getDecoderDesc());
            }
        }

        const mtimgcodecFrameworkDesc_t* framework_;
        std::vector<MockDecoderPlugin> decoders_;
        const std::vector<std::vector<mtimgcodecProcessingStatus_t>>* statuses_;
    };

    static mtimgcodecStatus_t static_extension_create(
        void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        auto handle = reinterpret_cast<MockCodecExtensionFactory*>(instance);
        *extension = reinterpret_cast<mtimgcodecExtension_t>(new Extension(framework, handle->statuses_));
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t static_extension_destroy(mtimgcodecExtension_t extension)
    {
        auto ext_handle = reinterpret_cast<Extension*>(extension);
        delete ext_handle;
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    mtimgcodecExtensionDesc_t desc_;
    const std::vector<std::vector<mtimgcodecProcessingStatus_t>>* statuses_;
};

} // namespace

class mtimagecodecsCanDecodeApiTest : public TestWithParam < std::tuple<test_case_tuple_t, bool>>
{
  public:
    mtimagecodecsCanDecodeApiTest() {}
    virtual ~mtimagecodecsCanDecodeApiTest() = default;

  protected:
    void SetUp() override
    {
        test_case_tuple_t test_case = std::get<0>(GetParam());
        mock_extension_ = std::make_unique<MockCodecExtensionFactory>(std::get<0>(test_case));
        force_format_ = std::get<1>(test_case);
        expected_statuses_ = std::get<2>(test_case);
        register_extension_ =  std::get<1>(GetParam());

        mtimgcodecInstanceCreateInfo_t create_info{MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, sizeof(mtimgcodecInstanceCreateInfo_t), 0};
        create_info.load_builtin_modules= 1;

        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecInstanceCreate(&instance_, &create_info));

        if (register_extension_) {
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionCreate(instance_, &extension_, mock_extension_->getExtensionDesc()));
        }

        mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
        exec_params.device_id = MTIMGCODEC_DEVICE_CURRENT;
        exec_params.max_num_cpu_threads = 1;
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCreate(instance_, &decoder_, &exec_params, nullptr));
        params_ = {MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, sizeof(mtimgcodecDecodeParams_t), 0};
        image_info_ = {MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        image_info_.buffer_kind = MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_HOST;
        out_buffer_.resize(1);
        image_info_.buffer = out_buffer_.data();
        image_info_.buffer_size = 1;

        images_.clear();
        streams_.clear();

        for (size_t i = 0; i < expected_statuses_->size(); ++i) {
            mtimgcodecCodeStream_t code_stream = nullptr;
            LoadImageFromHostMemory(instance_, code_stream, small_bmp, sizeof(small_bmp));
            streams_.push_back(code_stream);
            mtimgcodecImage_t image;
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageCreate(instance_, &image, &image_info_));
            images_.push_back(image);
        }
    }

    void TearDown() override
    {
        for (auto im : images_) {
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecImageDestroy(im));
        }
        for (auto cs : streams_) {
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecCodeStreamDestroy(cs));
        }
        if (decoder_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDestroy(decoder_));
        if (extension_)
            ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecExtensionDestroy(extension_));
        ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecInstanceDestroy(instance_));
        mock_extension_.reset();
    }

    mtimgcodecInstance_t instance_;
    mtimgcodecExtension_t extension_ = nullptr;
    std::unique_ptr<MockCodecExtensionFactory> mock_extension_;
    std::vector<unsigned char> out_buffer_;
    mtimgcodecImageInfo_t image_info_;
    mtimgcodecDecoder_t decoder_;
    mtimgcodecDecodeParams_t params_;
    std::vector<mtimgcodecImage_t> images_;
    std::vector<mtimgcodecCodeStream_t> streams_;
    bool force_format_ = true;
    bool register_extension_ = true;
    const std::vector<mtimgcodecProcessingStatus_t>* expected_statuses_;
};

TEST_P(mtimagecodecsCanDecodeApiTest, CanDecode)
{
    std::vector<mtimgcodecProcessingStatus_t> processing_statuses(expected_statuses_->size());
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCanDecode(
        decoder_, streams_.data(), images_.data(), streams_.size(), &params_, processing_statuses.data(), force_format_));
    for (size_t i = 0; i < streams_.size(); ++i) {
        if (register_extension_) {
            EXPECT_EQ((*expected_statuses_)[i], processing_statuses[i]);
        } else {
            EXPECT_EQ(MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED, processing_statuses[i]);
        }
    }
}
// clang-format off
test_case_tuple_t can_decode_test_cases[] = {
    {&statuses_to_return_case1_with_force_format_true, true, &statuses_to_expect_for_case1_with_force_format_true},
    {&statuses_to_return_case1_with_force_format_false, false, &statuses_to_expect_for_case1_with_force_format_false},
    {&statuses_to_return_case2_with_force_format_true, true, &statuses_to_expect_for_case2_with_force_format_true},
    {&statuses_to_return_case2_with_force_format_false, false, &statuses_to_expect_for_case2_with_force_format_false},
    {&statuses_to_return_case3_with_force_format_true, true, &statuses_to_expect_for_case3_with_force_format_true},
    {&statuses_to_return_case3_with_force_format_false, false, &statuses_to_expect_for_case3_with_force_format_false},
    {&statuses_to_return_case4_with_force_format_true, true, &statuses_to_expect_for_case4_with_force_format_true},
    {&statuses_to_return_case4_with_force_format_false, false, &statuses_to_expect_for_case4_with_force_format_false}};
// clang-format on

INSTANTIATE_TEST_SUITE_P(API_CAN_DECODE, mtimagecodecsCanDecodeApiTest, Combine(::testing::ValuesIn(can_decode_test_cases), ::testing::Values(true, false)));

}} // namespace mtimgcodec::test
