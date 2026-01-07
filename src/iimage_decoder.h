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
#include <mtimgcodec.h>
#include <memory>
#include <string>
#include <vector>
#include "processing_results.h"

namespace mtimgcodec {
class IDecodeState;
class IImage;
class ICodeStream;

class IImageDecoder
{
  public:
    virtual ~IImageDecoder() = default;
    virtual mtimgcodecBackendKind_t getBackendKind() const = 0;
    virtual bool canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params,
        mtimgcodecProcessingStatus_t* status, int thread_idx) const = 0;
    virtual bool decode(mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecDecodeParams_t* params, int thread_idx) = 0;
    virtual bool decodeBatch(const mtimgcodecImageDesc_t** images, const mtimgcodecCodeStreamDesc_t** code_streams,
        const mtimgcodecDecodeParams_t* params, int batch_size, int thread_idx) = 0;
    virtual bool hasDecodeBatch() const = 0;
    virtual int getMiniBatchSize() const = 0;
    virtual const char* decoderId() const = 0;
};

} // namespace mtimgcodec