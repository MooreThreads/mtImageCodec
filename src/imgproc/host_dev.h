/*
 * SPDX-FileCopyrightText: Copyright (c) 2019-2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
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

namespace mtimgcodec {

#if defined(__MUSACC__) && !(defined(__MUSA__) && defined(__clang__))
#define MTIMGCODEC_NO_EXEC_CHECK #pragma nv_exec_check_disable
#else
#define MTIMGCODEC_NO_EXEC_CHECK
#endif

#if defined(__MUSACC__)
#define MTIMGCODEC_HOST_DEV __host__ __device__
#else
#define MTIMGCODEC_HOST_DEV
#endif

#if defined(__MUSACC__)
#define MTIMGCODEC_HOST __host__
#else
#define MTIMGCODEC_HOST
#endif

#if defined(__MUSACC__)
#define MTIMGCODEC_DEVICE __device__
#else
#define MTIMGCODEC_DEVICE
#endif

}  // namespace mtimgcodec