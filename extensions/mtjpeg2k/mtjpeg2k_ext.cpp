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

#include <mtimgcodec.h>
#include "cuda_decoder.h"
#include "cuda_encoder.h"
#include "error_handling.h"
#include "log.h"

namespace mtjpeg2k {

struct MtJpeg2kImgCodecsExtension
{
  public:
    explicit MtJpeg2kImgCodecsExtension(const mtimgcodecFrameworkDesc_t* framework)
        : framework_(framework)
        , jpeg2k_decoder_(framework)
        , jpeg2k_encoder_(framework)
    {
        framework->registerEncoder(framework->instance, jpeg2k_encoder_.getEncoderDesc(), MTIMGCODEC_PRIORITY_HIGH);
        framework->registerDecoder(framework->instance, jpeg2k_decoder_.getDecoderDesc(), MTIMGCODEC_PRIORITY_HIGH);
    }
    ~MtJpeg2kImgCodecsExtension()
    {
        framework_->unregisterEncoder(framework_->instance, jpeg2k_encoder_.getEncoderDesc());
        framework_->unregisterDecoder(framework_->instance, jpeg2k_decoder_.getDecoderDesc());
    }

    static mtimgcodecStatus_t mtjpeg2k_extension_create(
        void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        try {
            XM_CHECK_NULL(framework)
            MTIMGCODEC_LOG_TRACE(framework, "mtjpeg2k_ext", "mtjpeg2k_extension_create");
            XM_CHECK_NULL(extension)
            *extension = reinterpret_cast<mtimgcodecExtension_t>(new mtjpeg2k::MtJpeg2kImgCodecsExtension(framework));
        } catch (const MtJpeg2kException& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t mtjpeg2k_extension_destroy(mtimgcodecExtension_t extension)
    {
        try {
            XM_CHECK_NULL(extension)
            auto ext_handle = reinterpret_cast<mtjpeg2k::MtJpeg2kImgCodecsExtension*>(extension);
            MTIMGCODEC_LOG_TRACE(ext_handle->framework_, "mtjpeg2k_ext", "mtjpeg2k_extension_destroy");
            delete ext_handle;
        } catch (const MtJpeg2kException& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    const mtimgcodecFrameworkDesc_t* framework_;
    MtJpeg2kDecoderPlugin jpeg2k_decoder_;
    MtJpeg2kEncoderPlugin jpeg2k_encoder_;
};

} // namespace mtjpeg2k

// clang-format off
mtimgcodecExtensionDesc_t mtjpeg2k_extension = {
    MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
    sizeof(mtimgcodecExtensionDesc_t),
    NULL,

    NULL,
    "mtjpeg2k_extension",
    MTIMGCODEC_VER,
    MTIMGCODEC_EXT_API_VER,

    mtjpeg2k::MtJpeg2kImgCodecsExtension::mtjpeg2k_extension_create,
    mtjpeg2k::MtJpeg2kImgCodecsExtension::mtjpeg2k_extension_destroy
};
// clang-format on

mtimgcodecStatus_t get_mtjpeg2k_extension_desc(mtimgcodecExtensionDesc_t* ext_desc)
{
    if (ext_desc == nullptr) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    if (ext_desc->struct_type != MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    *ext_desc = mtjpeg2k_extension;
    return MTIMGCODEC_STATUS_SUCCESS;
}
