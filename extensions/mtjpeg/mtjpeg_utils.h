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

#pragma once

#include <mtjpeg.h>

namespace mtjpeg {

int mtjpeg_flat_version(int major, int minor, int patch);
int mtjpeg_get_version();
bool mtjpeg_at_least(int major, int minor, int patch);
unsigned int get_mtjpeg_flags(const char* module_name, const char* options = "");

#ifndef MTJPEG_VERSION_UPDATE
typedef int (*tDevMallocV2)(void* ctx, void **ptr, size_t size, musaStream_t stream);
typedef int (*tDevFreeV2)(void* ctx, void *ptr, size_t size, musaStream_t stream);
typedef int (*tPinnedMallocV2)(void* ctx, void **ptr, size_t size, musaStream_t stream);
typedef int (*tPinnedFreeV2)(void* ctx, void *ptr, size_t size, musaStream_t stream);

typedef struct
{
    tDevMallocV2 dev_malloc;
    tDevFreeV2 dev_free;
    void *dev_ctx;
} mtjpegDevAllocatorV2_t;

typedef struct
{
    tPinnedMallocV2 pinned_malloc;
    tPinnedFreeV2 pinned_free;
    void *pinned_ctx;
} mtjpegPinnedAllocatorV2_t;
#endif

}