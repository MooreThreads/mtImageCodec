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

#include "mtpnm_ext.h"
#include "error_handling.h"
#include "log.h"
#include "encoder.h"

namespace mtpnm {

struct PnmImgCodecsExtension
{
  public:
    explicit PnmImgCodecsExtension(const mtimgcodecFrameworkDesc_t* framework)
        : framework_(framework)
        , mtpnm_encoder_(framework)
    {
        framework->registerEncoder(framework->instance, mtpnm_encoder_.getEncoderDesc(), MTIMGCODEC_PRIORITY_VERY_LOW);
    }
    ~PnmImgCodecsExtension() { framework_->unregisterEncoder(framework_->instance, mtpnm_encoder_.getEncoderDesc()); }

    static mtimgcodecStatus_t mtpnm_extension_create(void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        try {
            XM_CHECK_NULL(framework)
            MTIMGCODEC_LOG_TRACE(framework, "mtpnm_ext", "mtpnm_extension_create");
            XM_CHECK_NULL(extension)
            *extension = reinterpret_cast<mtimgcodecExtension_t>(new PnmImgCodecsExtension(framework));
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t mtpnm_extension_destroy(mtimgcodecExtension_t extension)
    {
        try {
            XM_CHECK_NULL(extension)
            auto ext_handle = reinterpret_cast<PnmImgCodecsExtension*>(extension);
            MTIMGCODEC_LOG_TRACE(ext_handle->framework_, "mtpnm_ext", "mtpnm_extension_destroy");
            delete ext_handle;
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    const mtimgcodecFrameworkDesc_t* framework_;
    MtPnmEncoderPlugin mtpnm_encoder_;
};

} // namespace mtpnm

  // clang-format off
mtimgcodecExtensionDesc_t mtpnm_extension = {
    MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
    sizeof(mtimgcodecExtensionDesc_t),
    NULL,

    NULL,
    "mtpnm_extension",
    MTIMGCODEC_VER,
    MTIMGCODEC_EXT_API_VER,

    mtpnm::PnmImgCodecsExtension::mtpnm_extension_create,
    mtpnm::PnmImgCodecsExtension::mtpnm_extension_destroy
};
// clang-format on  

mtimgcodecStatus_t get_mtpnm_extension_desc(mtimgcodecExtensionDesc_t* ext_desc)
{
    if (ext_desc == nullptr) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    if (ext_desc->struct_type != MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    *ext_desc = mtpnm_extension;
    return MTIMGCODEC_STATUS_SUCCESS;
}

