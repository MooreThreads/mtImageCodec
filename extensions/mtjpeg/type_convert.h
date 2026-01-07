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

#pragma once

#include <mtimgcodec.h>
#include <mtjpeg.h>

mtjpegOutputFormat_t mtimgcodec_to_mtjpeg_format(mtimgcodecSampleFormat_t mtimgcodec_format);
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
mtjpegExifOrientation_t mtimgcodec_to_mtjpeg_orientation(mtimgcodecOrientation_t orientation);
#endif
mtjpegChromaSubsampling_t mtimgcodec_to_mtjpeg_css(mtimgcodecChromaSubsampling_t mtimgcodec_css);
mtjpegJpegEncoding_t mtimgcodec_to_mtjpeg_encoding(mtimgcodecJpegEncoding_t mtimgcodec_encoding);

mtimgcodecSampleDataType_t precision_to_sample_type(int precision);
mtimgcodecChromaSubsampling_t mtjpeg_to_mtimgcodec_css(mtjpegChromaSubsampling_t mtjpeg_css);
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
mtimgcodecOrientation_t exif_to_mtimgcodec_orientation(mtjpegExifOrientation_t exif_orientation);
#endif
mtimgcodecJpegEncoding_t mtjpeg_to_mtimgcodec_encoding(mtjpegJpegEncoding_t mtjpeg_encoding);
