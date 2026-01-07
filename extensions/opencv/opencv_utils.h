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

#pragma once

#include "mtimgcodec.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include "imgproc/convert.h"

namespace opencv {

mtimgcodecStatus_t convertToCvMat(const mtimgcodecImageInfo_t& info, cv::Mat& decoded);
mtimgcodecStatus_t convertFromCvMat(mtimgcodecImageInfo_t& info, const cv::Mat& decoded);

void colorConvert(cv::Mat& img, cv::ColorConversionCodes conversion);
mtimgcodecStatus_t getOpencvDataType(int *type, mtimgcodecImageInfo_t info);

/**
 * @brief Get the mtimgcodecJpegEncodeParams_t structure from the mtimgcodecEncodeParams_t chain
 *
 * @return Pointer to the first node that is a mtimgcodecJpegEncodeParams_t if it exists, else nullptr
 */
const mtimgcodecJpegEncodeParams_t *getJpegEncodeParams(const mtimgcodecEncodeParams_t *encode_params);
/**
 * @brief Get the mtimgcodecJpeg2kEncodeParams_t structure from the mtimgcodecEncodeParams_t chain
 *
 * @return Pointer to the first node that is a mtimgcodecJpeg2kEncodeParams_t if it exists, else nullptr
 */
const mtimgcodecJpeg2kEncodeParams_t *getJpeg2kEncodeParams(const mtimgcodecEncodeParams_t *encode_params);

}