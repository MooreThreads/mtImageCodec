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

#include <memory>
#include <mtimgcodec.h>
#include "iimage.h"

namespace mtimgcodec {

class Image : public IImage
{
  public:
    explicit Image();
    ~Image() override;
    void setIndex(int index) override;
    int getIndex() override;
    void setImageInfo(const mtimgcodecImageInfo_t* image_info) override;
    void getImageInfo(mtimgcodecImageInfo_t* image_info) override;
    std::shared_ptr<ProcessingResultsPromise> getPromise() override;
    void setPromise(std::shared_ptr<ProcessingResultsPromise> promise) override;
    mtimgcodecImageDesc_t* getImageDesc() override;
  private:
    mtimgcodecStatus_t imageReady(mtimgcodecProcessingStatus_t processing_status);

    static mtimgcodecStatus_t static_get_image_info(void* instance, mtimgcodecImageInfo_t* result);
    static mtimgcodecStatus_t static_image_ready(
        void* instance, mtimgcodecProcessingStatus_t processing_status);
    int index_;
    mtimgcodecImageInfo_t image_info_;
    mtimgcodecImageDesc_t image_desc_;
    std::shared_ptr<ProcessingResultsPromise> promise_;
};
} // namespace mtimgcodec
