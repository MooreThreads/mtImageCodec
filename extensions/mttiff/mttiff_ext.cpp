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

#include "mttiff_ext.h"
#include "error_handling.h"
#include "log.h"
#include "cuda_decoder.h"

namespace mttiff {

struct MtTiffImgCodecsExtension
{
  public:
    explicit MtTiffImgCodecsExtension(const mtimgcodecFrameworkDesc_t* framework)
        : framework_(framework)
        , mttiff_decoder_(framework)
    {
        framework->registerDecoder(framework->instance, mttiff_decoder_.getDecoderDesc(), MTIMGCODEC_PRIORITY_HIGH);
    }
    ~MtTiffImgCodecsExtension() { framework_->unregisterDecoder(framework_->instance, mttiff_decoder_.getDecoderDesc()); }

    static mtimgcodecStatus_t mttiff_extension_create(void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        try {
            XM_CHECK_NULL(framework)
            MTIMGCODEC_LOG_TRACE(framework, "mttiff_ext", "mttiff_extension_create");
            XM_CHECK_NULL(extension)
            *extension = reinterpret_cast<mtimgcodecExtension_t>(new MtTiffImgCodecsExtension(framework));
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t mttiff_extension_destroy(mtimgcodecExtension_t extension)
    {
        try {
            XM_CHECK_NULL(extension)
            auto ext_handle = reinterpret_cast<MtTiffImgCodecsExtension*>(extension);
            MTIMGCODEC_LOG_TRACE(ext_handle->framework_, "mttiff_ext", "mttiff_extension_destroy");
            delete ext_handle;
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    const mtimgcodecFrameworkDesc_t* framework_;
    MtTiffCudaDecoderPlugin mttiff_decoder_;
};

} // namespace mttiff

  // clang-format off
mtimgcodecExtensionDesc_t mttiff_extension = {
    MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
    sizeof(mtimgcodecExtensionDesc_t),
    NULL,

    NULL,
    "mttiff_extension",
    MTIMGCODEC_VER,
    MTIMGCODEC_EXT_API_VER,

    mttiff::MtTiffImgCodecsExtension::mttiff_extension_create,
    mttiff::MtTiffImgCodecsExtension::mttiff_extension_destroy
};
// clang-format on  

mtimgcodecStatus_t get_mttiff_extension_desc(mtimgcodecExtensionDesc_t* ext_desc)
{
    if (ext_desc == nullptr) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    if (ext_desc->struct_type != MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    *ext_desc = mttiff_extension;
    return MTIMGCODEC_STATUS_SUCCESS;
}

