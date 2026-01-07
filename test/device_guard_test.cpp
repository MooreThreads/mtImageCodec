/*
 * SPDX-FileCopyrightText: Copyright (c) 2022-2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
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
#include <musa_runtime.h>
#include "../src/imgproc/device_guard.h"
#include "../src/imgproc/exception.h"

namespace mtimgcodec {
namespace test {

TEST(DeviceGuard, ConstructorWithDevice) {
  int test_device = 0;
  int guard_device = 0;
  int current_device = 0;
  int count = 1;

  ASSERT_TRUE(cuInitChecked());
  CHECK_CUDA(musaGetDeviceCount(&count));
  if (count > 1) {
    guard_device = 1;
  }

  CHECK_CUDA(musaSetDevice(test_device));
  CHECK_CUDA(musaGetDevice(&current_device));
  EXPECT_EQ(current_device, test_device);
  {
    DeviceGuard g(guard_device);
    CHECK_CUDA(musaGetDevice(&current_device));
    EXPECT_EQ(current_device, guard_device);
  }
  CHECK_CUDA(musaGetDevice(&current_device));
  EXPECT_EQ(current_device, test_device);
}

TEST(DeviceGuard, ConstructorNoArgs) {
  int test_device = 0;
  int guard_device = 0;
  int current_device = 0;
  int count = 1;

  ASSERT_TRUE(cuInitChecked());
  CHECK_CUDA(musaGetDeviceCount(&count));
  if (count > 1) {
    guard_device = 1;
  }

  CHECK_CUDA(musaSetDevice(test_device));
  CHECK_CUDA(musaGetDevice(&current_device));
  EXPECT_EQ(current_device, test_device);
  {
    DeviceGuard g;
    CHECK_CUDA(musaSetDevice(guard_device));
    CHECK_CUDA(musaGetDevice(&current_device));
    EXPECT_EQ(current_device, guard_device);
  }
  CHECK_CUDA(musaGetDevice(&current_device));
  EXPECT_EQ(current_device, test_device);
}

namespace {
struct CUDAContext  {
  CUDAContext(MUcontext handle):handle_(handle){}
  inline ~CUDAContext() { DestroyHandle(handle_); }

  static CUDAContext Create(int flags, MUdevice dev) {
    MUcontext ctx;
    CHECK_CU(muCtxCreate(&ctx, 0, dev));
    return CUDAContext(ctx);
  }

  static void DestroyHandle(MUcontext ctx) {
    CHECK_CU(muCtxDestroy(ctx));
  }
  MUcontext handle_;
};

}  // namespace

TEST(DeviceGuard, Checkcontext) {
  int test_device = 0;
  MUdevice cu_test_device = 0;
  int guard_device = 0;
  int current_device;
  MUdevice cu_current_device = 0;
  MUcontext cu_current_ctx = nullptr;
  int count = 1;

  ASSERT_TRUE(cuInitChecked());
  CHECK_CUDA(musaGetDeviceCount(&count));
  if (count > 1) {
    guard_device = 1;
  }

  CHECK_CU(muDeviceGet(&cu_test_device, test_device));
  auto cu_test_ctx = CUDAContext::Create(0, cu_test_device);
  CHECK_CU(muCtxSetCurrent(cu_test_ctx.handle_));
  CHECK_CU(muCtxGetCurrent(&cu_current_ctx));
  CHECK_CU(muCtxGetDevice(&cu_current_device));
  EXPECT_EQ(cu_current_ctx, cu_test_ctx.handle_);
  EXPECT_EQ(cu_current_device, cu_test_device);
  {
    DeviceGuard g(guard_device);
    CHECK_CUDA(musaGetDevice(&current_device));
    EXPECT_EQ(current_device, guard_device);
    CHECK_CU(muCtxGetCurrent(&cu_current_ctx));
    EXPECT_NE(cu_current_ctx, cu_test_ctx.handle_);
  }
  CHECK_CU(muCtxGetCurrent(&cu_current_ctx));
  CHECK_CU(muCtxGetDevice(&cu_current_device));
  EXPECT_EQ(cu_current_ctx, cu_test_ctx.handle_);
  EXPECT_EQ(cu_current_device, cu_test_device);
}

TEST(DeviceGuard, CheckcontextNoArgs) {
  int test_device = 0;
  MUdevice cu_test_device = 0;
  MUcontext cu_current_ctx = nullptr;
  int guard_device = 0;
  int current_device;
  MUdevice cu_current_device = 0;
  int count = 1;

  ASSERT_TRUE(cuInitChecked());
  EXPECT_EQ(musaGetDeviceCount(&count), musaSuccess);
  if (count > 1) {
    guard_device = 1;
  }

  CHECK_CU(muDeviceGet(&cu_test_device, test_device));
  auto cu_test_ctx = CUDAContext::Create(0, cu_test_device);

  CHECK_CU(muCtxSetCurrent(cu_test_ctx.handle_));
  CHECK_CU(muCtxGetCurrent(&cu_current_ctx));
  CHECK_CU(muCtxGetDevice(&cu_current_device));
  EXPECT_EQ(cu_current_ctx, cu_test_ctx.handle_);
  EXPECT_EQ(cu_current_device, cu_test_device);
  {
    DeviceGuard g;
    CHECK_CUDA(musaSetDevice(guard_device));
    CHECK_CUDA(musaGetDevice(&current_device));
    CHECK_CU(muCtxGetCurrent(&cu_current_ctx));
    EXPECT_NE(cu_current_ctx, cu_test_ctx.handle_);
  }
  CHECK_CU(muCtxGetCurrent(&cu_current_ctx));
  CHECK_CU(muCtxGetDevice(&cu_current_device));
  EXPECT_EQ(cu_current_ctx, cu_test_ctx.handle_);
  EXPECT_EQ(cu_current_device, cu_test_device);
}

} //namespace test
} // namespace mtimgcodec
