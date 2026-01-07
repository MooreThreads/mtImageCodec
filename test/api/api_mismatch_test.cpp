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

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <memory>
#include <mtimgcodec.h>

namespace mtimgcodec { namespace test {

using ::testing::ByMove;
using ::testing::Return;
using ::testing::ReturnPointee;
using ::testing::ReturnRef;
using ::testing::Eq;

TEST(api_mismatch, wrong_instance_info_size)
{
    size_t wrong_size = sizeof(mtimgcodecInstanceCreateInfo_t) - 1;
    mtimgcodecInstance_t instance;
    mtimgcodecInstanceCreateInfo_t create_info{MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, wrong_size, 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_INTERNAL_ERROR, mtimgcodecInstanceCreate(&instance, &create_info));
}


namespace v0_3_0_api {

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    const void* struct_next;
    void* instance;
    mtimgcodecStatus_t (*launch)(void* instance, int device_id, int sample_idx, void* task_context,
        void (*task)(int thread_id, int sample_idx, void* task_context));
    int (*getNumThreads)(void* instance);
} mtimgcodecExecutorDesc_t;

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    void* struct_next;
    float load_hint;
} mtimgcodecBackendParams_t;

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    void* struct_next;
    mtimgcodecBackendKind_t kind;
    mtimgcodecBackendParams_t params;
} mtimgcodecBackend_t;

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    void* struct_next;
    mtimgcodecDeviceAllocator_t* device_allocator;
    mtimgcodecPinnedAllocator_t* pinned_allocator;
    int max_num_cpu_threads;
    mtimgcodecExecutorDesc_t* executor;
    int device_id;
    int pre_init;
    int num_backends;
    const mtimgcodecBackend_t* backends;
} mtimgcodecExecutionParams_t;

} // namespace v0_3_0_api

static_assert(sizeof(v0_3_0_api::mtimgcodecExecutorDesc_t) != sizeof(mtimgcodecExecutorDesc_t), "Struct sizes are the same!");

TEST(api_mismatch, old_api_doesnt_fail)
{
    mtimgcodecInstance_t instance;
    mtimgcodecInstanceCreateInfo_t create_info{MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, sizeof(mtimgcodecInstanceCreateInfo_t), 0};
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecInstanceCreate(&instance, &create_info));

    v0_3_0_api::mtimgcodecExecutionParams_t old_api_params{
        MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(v0_3_0_api::mtimgcodecExecutionParams_t), 0};

    v0_3_0_api::mtimgcodecExecutorDesc_t old_api_executor{
        MTIMGCODEC_STRUCTURE_TYPE_EXECUTOR_DESC, sizeof(v0_3_0_api::mtimgcodecExecutorDesc_t), 0};
    old_api_params.executor = &old_api_executor;

    v0_3_0_api::mtimgcodecBackend_t backends[3];
    backends[0] = v0_3_0_api::mtimgcodecBackend_t{MTIMGCODEC_STRUCTURE_TYPE_BACKEND, sizeof(v0_3_0_api::mtimgcodecBackend_t), nullptr,
        MTIMGCODEC_BACKEND_KIND_HW_GPU_ONLY,
        v0_3_0_api::mtimgcodecBackendParams_t{
            MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS, sizeof(v0_3_0_api::mtimgcodecBackendParams_t), 0, 0.5f}};
    backends[1] = v0_3_0_api::mtimgcodecBackend_t{MTIMGCODEC_STRUCTURE_TYPE_BACKEND, sizeof(v0_3_0_api::mtimgcodecBackend_t), nullptr,
        MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU,
        v0_3_0_api::mtimgcodecBackendParams_t{
            MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS, sizeof(v0_3_0_api::mtimgcodecBackendParams_t), 0, 1.0f}};
    backends[2] = v0_3_0_api::mtimgcodecBackend_t{MTIMGCODEC_STRUCTURE_TYPE_BACKEND, sizeof(v0_3_0_api::mtimgcodecBackend_t), nullptr,
        MTIMGCODEC_BACKEND_KIND_CPU_ONLY,
        v0_3_0_api::mtimgcodecBackendParams_t{
            MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS, sizeof(v0_3_0_api::mtimgcodecBackendParams_t), 0, 1.0f}};
    old_api_params.num_backends = 3;
    old_api_params.backends = backends;

    mtimgcodecExecutionParams_t* params = reinterpret_cast<mtimgcodecExecutionParams_t*>(&old_api_params);

    mtimgcodecDecoder_t decoder;
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderCreate(instance, &decoder, params, nullptr));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecDecoderDestroy(decoder));
    ASSERT_EQ(MTIMGCODEC_STATUS_SUCCESS, mtimgcodecInstanceDestroy(instance));
}

}} // namespace mtimgcodec::test
