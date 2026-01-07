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

#include <mtimgcodec.h>
#include "cuda_decoder.h"
#if MTJPEG_LOSSLESS_SUPPORTED
    #include "lossless_decoder.h"
#endif
#include "cuda_encoder.h"
#include "errors_handling.h"
#include "hw_decoder.h"
#include "log.h"

namespace mtjpeg {

struct MtJpegImgCodecsExtension
{
  public:
    explicit MtJpegImgCodecsExtension(const mtimgcodecFrameworkDesc_t* framework)
        : framework_(framework)
        , jpeg_hw_decoder_(framework)
        , jpeg_cuda_decoder_(framework)
        , jpeg_cuda_encoder_(framework)
#if MTJPEG_LOSSLESS_SUPPORTED
        , jpeg_lossless_decoder_(framework)
#endif
    {
        framework->registerEncoder(framework->instance, jpeg_cuda_encoder_.getEncoderDesc(), MTIMGCODEC_PRIORITY_HIGH);
        if (jpeg_hw_decoder_.isPlatformSupported()) {
            framework->registerDecoder(framework->instance, jpeg_hw_decoder_.getDecoderDesc(), MTIMGCODEC_PRIORITY_VERY_HIGH);
        } else {
            MTIMGCODEC_LOG_INFO(framework, "mtjpeg-ext", "HW decoder not supported by this platform. Skip.");
        }
        framework->registerDecoder(framework->instance, jpeg_cuda_decoder_.getDecoderDesc(), MTIMGCODEC_PRIORITY_HIGH);
#if MTJPEG_LOSSLESS_SUPPORTED
        framework->registerDecoder(framework->instance, jpeg_lossless_decoder_.getDecoderDesc(), MTIMGCODEC_PRIORITY_HIGH);
#endif
    }
    ~MtJpegImgCodecsExtension()
    {
        framework_->unregisterEncoder(framework_->instance, jpeg_cuda_encoder_.getEncoderDesc());
        if (jpeg_hw_decoder_.isPlatformSupported())
            framework_->unregisterDecoder(framework_->instance, jpeg_hw_decoder_.getDecoderDesc());
        framework_->unregisterDecoder(framework_->instance, jpeg_cuda_decoder_.getDecoderDesc());
#if MTJPEG_LOSSLESS_SUPPORTED
        framework_->unregisterDecoder(framework_->instance, jpeg_lossless_decoder_.getDecoderDesc());
#endif
    }

    static mtimgcodecStatus_t mtjpeg_extension_create(void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        try {
            XM_CHECK_NULL(framework)
            MTIMGCODEC_LOG_TRACE(framework, "mtjpeg-ext", "mtjpeg_extension_create");
            XM_CHECK_NULL(extension)
            *extension = reinterpret_cast<mtimgcodecExtension_t>(new mtjpeg::MtJpegImgCodecsExtension(framework));
        } catch (const MtJpegException& e) {
            return e.mtimgcodecStatus();
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t mtjpeg_extension_destroy(mtimgcodecExtension_t extension)
    {
        try {
            XM_CHECK_NULL(extension)
            auto ext_handle = reinterpret_cast<mtjpeg::MtJpegImgCodecsExtension*>(extension);
            MTIMGCODEC_LOG_TRACE(ext_handle->framework_, "mtjpeg_ext", "mtjpeg_extension_destroy");
            delete ext_handle;
        } catch (const MtJpegException& e) {
            return e.mtimgcodecStatus();
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    const mtimgcodecFrameworkDesc_t* framework_;
    MtJpegHwDecoderPlugin jpeg_hw_decoder_;
    MtJpegCudaDecoderPlugin jpeg_cuda_decoder_;
    MtJpegCudaEncoderPlugin jpeg_cuda_encoder_;
#if MTJPEG_LOSSLESS_SUPPORTED
    MtJpegLosslessDecoderPlugin jpeg_lossless_decoder_;
#endif
};
} // namespace mtjpeg

  // clang-format off
mtimgcodecExtensionDesc_t mtjpeg_extension = {
    MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
    sizeof(mtimgcodecExtensionDesc_t),
    NULL,

    NULL,
    "mtjpeg_extension",
    MTIMGCODEC_VER,    
    MTIMGCODEC_EXT_API_VER,

    mtjpeg::MtJpegImgCodecsExtension::mtjpeg_extension_create,
    mtjpeg::MtJpegImgCodecsExtension::mtjpeg_extension_destroy
};
// clang-format on  

mtimgcodecStatus_t get_mtjpeg_extension_desc(mtimgcodecExtensionDesc_t* ext_desc)
{
    if (ext_desc == nullptr) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    if (ext_desc->struct_type != MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    *ext_desc = mtjpeg_extension;
    return MTIMGCODEC_STATUS_SUCCESS;
}
