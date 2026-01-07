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

#include "mtimgcodec.h"

namespace mtimgcodec {

constexpr bool IsPlanar(mtimgcodecSampleFormat_t fmt)
{
    switch (fmt)
    {
    case MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED:
    case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
    case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
    case MTIMGCODEC_SAMPLEFORMAT_P_Y:
    case MTIMGCODEC_SAMPLEFORMAT_P_YUV:
        return true;
    default:
        return false;
    }
}

constexpr int DefaultNumberOfChannels(mtimgcodecSampleFormat_t fmt)
{
    switch (fmt)
    {
    case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
    case MTIMGCODEC_SAMPLEFORMAT_I_RGB:
    case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
    case MTIMGCODEC_SAMPLEFORMAT_I_BGR:
    case MTIMGCODEC_SAMPLEFORMAT_P_YUV:
        return 3;
    case MTIMGCODEC_SAMPLEFORMAT_P_Y:
        return 1;
    default:
        return 0;
    }
}

constexpr bool IsRgb(mtimgcodecSampleFormat_t fmt) {
    switch (fmt) {
        case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
        case MTIMGCODEC_SAMPLEFORMAT_I_RGB:
            return true;
        default:
            return false;
    }
}

constexpr bool IsBgr(mtimgcodecSampleFormat_t fmt) {
    switch (fmt) {
        case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
        case MTIMGCODEC_SAMPLEFORMAT_I_BGR:
            return true;
        default:
            return false;
    }
}

constexpr bool IsGray(mtimgcodecSampleFormat_t fmt) {
    switch (fmt) {
        case MTIMGCODEC_SAMPLEFORMAT_P_Y:
            return true;
        default:
            return false;
    }
}

constexpr int NumberOfChannels(mtimgcodecImageInfo_t info)
{
    return IsPlanar(info.sample_format) ? info.num_planes : info.plane_info[0].num_channels;
}

}  // namespace mtimgcodec