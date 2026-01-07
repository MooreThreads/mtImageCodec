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
#include "imgproc/exception.h"
#include "log_ext.h"
#include "parsers/bmp.h"
#include "parsers/jpeg.h"
#include "parsers/jpeg2k.h"
#include "parsers/png.h"
#include "parsers/pnm.h"
#include "parsers/tiff.h"
#include "parsers/webp.h"

namespace mtimgcodec {

class ParsersExtension
{
  public:
    explicit ParsersExtension(const mtimgcodecFrameworkDesc_t* framework)
        : framework_(framework)
        , bmp_parser_plugin_(framework)
        , jpeg_parser_plugin_(framework)
        , jpeg2k_parser_plugin_(framework)
        , png_parser_plugin_(framework)
        , pnm_parser_plugin_(framework)
        , tiff_parser_plugin_(framework)
        , webp_parser_plugin_(framework)
    {
        framework->registerParser(framework->instance, bmp_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
        framework->registerParser(framework->instance, jpeg_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
        framework->registerParser(framework->instance, jpeg2k_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
        framework->registerParser(framework->instance, png_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
        framework->registerParser(framework->instance, pnm_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
        framework->registerParser(framework->instance, tiff_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
        framework->registerParser(framework->instance, webp_parser_plugin_.getParserDesc(), MTIMGCODEC_PRIORITY_NORMAL);
    }
    ~ParsersExtension() {
        framework_->unregisterParser(framework_->instance, bmp_parser_plugin_.getParserDesc());
        framework_->unregisterParser(framework_->instance, jpeg_parser_plugin_.getParserDesc());
        framework_->unregisterParser(framework_->instance, jpeg2k_parser_plugin_.getParserDesc());
        framework_->unregisterParser(framework_->instance, png_parser_plugin_.getParserDesc());
        framework_->unregisterParser(framework_->instance, pnm_parser_plugin_.getParserDesc());
        framework_->unregisterParser(framework_->instance, tiff_parser_plugin_.getParserDesc());
        framework_->unregisterParser(framework_->instance, webp_parser_plugin_.getParserDesc());
    }

    static mtimgcodecStatus_t parsers_extension_create(void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework)
    {
        try {
            CHECK_NULL(framework)
            MTIMGCODEC_LOG_TRACE(framework, "mtimgcodec_builtin_parsers", "parsers_extension_create");
            CHECK_NULL(extension)
            *extension = reinterpret_cast<mtimgcodecExtension_t>(new ParsersExtension(framework));
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    static mtimgcodecStatus_t parsers_extension_destroy(mtimgcodecExtension_t extension)
    {
        try {
            CHECK_NULL(extension)
            auto ext_handle = reinterpret_cast<mtimgcodec::ParsersExtension*>(extension);
            MTIMGCODEC_LOG_TRACE(ext_handle->framework_, "mtimgcodec_builtin_parsers", "parsers_extension_destroy");
            delete ext_handle;
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

  private:
    const mtimgcodecFrameworkDesc_t* framework_;
    BMPParserPlugin bmp_parser_plugin_;
    JPEGParserPlugin jpeg_parser_plugin_;
    JPEG2KParserPlugin jpeg2k_parser_plugin_;
    PNGParserPlugin png_parser_plugin_;
    PNMParserPlugin pnm_parser_plugin_;
    TIFFParserPlugin tiff_parser_plugin_;
    WebpParserPlugin webp_parser_plugin_;
};

// clang-format off
mtimgcodecExtensionDesc_t parsers_extension = {
    MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
    sizeof(mtimgcodecExtensionDesc_t),
    NULL,

    NULL,
    "mtimgcodec_builtin_parsers",
    MTIMGCODEC_VER,
    MTIMGCODEC_EXT_API_VER, 

    ParsersExtension::parsers_extension_create,
    ParsersExtension::parsers_extension_destroy
};
// clang-format on

mtimgcodecStatus_t get_parsers_extension_desc(mtimgcodecExtensionDesc_t* ext_desc)
{
    if (ext_desc == nullptr) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    if (ext_desc->struct_type != MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC) {
        return MTIMGCODEC_STATUS_INVALID_PARAMETER;
    }

    *ext_desc = parsers_extension;
    return MTIMGCODEC_STATUS_SUCCESS;
}

} // namespace mtimgcodec