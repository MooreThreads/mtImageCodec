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
#include "error_handling.h"
#include "log.h"
#include "decoder.h"
#include "encoder.h"

namespace mtbmp {

struct BmpImgCodecsExtension
{
  public:
    explicit BmpImgCodecsExtension(const mtimgcodecFrameworkDesc_t* framework)
        : framework_(framework)
        , mtbmp_encoder_(framework)
        , mtbmp_decoder_(framework)

    {
        framework->registerEncoder(framework->instance, mtbmp_encoder_.getEncoderDesc(), MTIMGCODEC_PRIORITY_VERY_LOW);
        framework->registerDecoder(framework->instance, mtbmp_decoder_.getDecoderDesc(), MTIMGCODEC_PRIORITY_VERY_LOW);
    }
    ~BmpImgCodecsExtension()
    {
        framework_->unregisterEncoder(framework_->instance, mtbmp_encoder_.getEncoderDesc());
        framework_->unregisterDecoder(framework_->instance, mtbmp_decoder_.getDecoderDesc());
    }

    static mtimgcodecStatus_t mtbmp_extension_create(void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        try {
            XM_CHECK_NULL(framework)
            MTIMGCODEC_LOG_TRACE(framework, "mtbmp_ext", "mtbmp_extension_create");

            XM_CHECK_NULL(extension)
            *extension = reinterpret_cast<mtimgcodecExtension_t>(new BmpImgCodecsExtension(framework));

        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t mtbmp_extension_destroy(mtimgcodecExtension_t extension)
    {
        try {
            XM_CHECK_NULL(extension)
            auto ext_handle = reinterpret_cast<BmpImgCodecsExtension*>(extension);
            MTIMGCODEC_LOG_TRACE(ext_handle->framework_, "mtbmp_ext", "mtbmp_extension_destroy");
            delete ext_handle;
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    const mtimgcodecFrameworkDesc_t* framework_;
    MtBmpEncoderPlugin mtbmp_encoder_;
    MtBmpDecoderPlugin mtbmp_decoder_;
};

} // namespace mtbmp


// clang-format off
mtimgcodecExtensionDesc_t mtbmp_extension = {
    MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
    sizeof(mtimgcodecExtensionDesc_t),
    NULL,

    NULL,
    "mtbmp_extension",  
    MTIMGCODEC_VER,       
    MTIMGCODEC_EXT_API_VER,

    mtbmp::BmpImgCodecsExtension::mtbmp_extension_create,
    mtbmp::BmpImgCodecsExtension::mtbmp_extension_destroy
};
// clang-format on  

mtimgcodecStatus_t get_mtbmp_extension_desc(mtimgcodecExtensionDesc_t* ext_desc)
{
    if (ext_desc == nullptr) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    if (ext_desc->struct_type != MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    *ext_desc = mtbmp_extension;
    return MTIMGCODEC_STATUS_SUCCESS;
}
