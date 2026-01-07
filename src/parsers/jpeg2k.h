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
#include <vector>
#include <array>

namespace mtimgcodec {

class JPEG2KParserPlugin
{
  public:
    explicit JPEG2KParserPlugin(const mtimgcodecFrameworkDesc_t* framework);
    mtimgcodecParserDesc_t* getParserDesc();

  private:
    struct Parser
    {
        Parser(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework);

        
        mtimgcodecStatus_t parseJP2(mtimgcodecIoStreamDesc_t* io_stream);
        mtimgcodecStatus_t parseCodeStream(mtimgcodecIoStreamDesc_t* io_stream);
        mtimgcodecStatus_t getImageInfo(
            mtimgcodecImageInfo_t* image_info, mtimgcodecCodeStreamDesc_t* code_stream);

        static mtimgcodecStatus_t static_destroy(mtimgcodecParser_t parser);

        static mtimgcodecStatus_t static_get_image_info(mtimgcodecParser_t parser,
            mtimgcodecImageInfo_t* image_info, mtimgcodecCodeStreamDesc_t* code_stream);

        const char* plugin_id_;
        const mtimgcodecFrameworkDesc_t* framework_;
        uint16_t num_components, CSiz;
        uint32_t height = 0, width;
        uint8_t bits_per_component;
        mtimgcodecColorSpec_t color_spec;
        uint32_t XSiz, YSiz, XOSiz, YOSiz, XTSiz, YTSiz, XTOSiz, YTOSiz;
        std::array<uint8_t, MTIMGCODEC_MAX_NUM_PLANES> XRSiz, YRSiz, Ssiz;
    };

    mtimgcodecStatus_t canParse(int* result, mtimgcodecCodeStreamDesc_t* code_stream);
    mtimgcodecStatus_t create(mtimgcodecParser_t* parser);

    static mtimgcodecStatus_t static_can_parse(
        void* instance, int* result, mtimgcodecCodeStreamDesc_t* code_stream);
    static mtimgcodecStatus_t static_create(void* instance, mtimgcodecParser_t* parser);

    static constexpr const char* plugin_id_ = "jpeg2k_parser";
    const mtimgcodecFrameworkDesc_t* framework_;
    mtimgcodecParserDesc_t parser_desc_;
};

mtimgcodecStatus_t get_jpeg2k_parser_extension_desc(mtimgcodecExtensionDesc_t* ext_desc);

}  // namespace mtimgcodec