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
#include <cassert>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include "iimage_decoder.h"

namespace mtimgcodec {
class IDecodeState;
class IImage;
class ICodeStream;

class ImageDecoder : public IImageDecoder
{
  public:
    ImageDecoder(const mtimgcodecDecoderDesc_t* desc, const mtimgcodecExecutionParams_t* exec_params, const char* options);
    ~ImageDecoder() override;
    mtimgcodecBackendKind_t getBackendKind() const override;
    bool canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params,
        mtimgcodecProcessingStatus_t* status, int thread_idx) const override;
    bool decode(mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecDecodeParams_t* params, int thread_idx) override;
    bool decodeBatch(const mtimgcodecImageDesc_t** images, const mtimgcodecCodeStreamDesc_t** code_streams,
        const mtimgcodecDecodeParams_t* params, int batch_size, int thread_idx) override;
    bool hasDecodeBatch() const override;
    int getMiniBatchSize() const override;
    const char* decoderId() const override;

  private:
    const mtimgcodecDecoderDesc_t* decoder_desc_;
    const mtimgcodecExecutionParams_t* exec_params_;
    mtimgcodecDecoder_t decoder_;
};

} // namespace mtimgcodec