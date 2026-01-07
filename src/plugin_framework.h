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
#include <map>
#include <string>
#include <vector>
#include "idirectory_scaner.h"
#include "ilibrary_loader.h"

namespace mtimgcodec {

class ICodecRegistry;
class ICodec;
class IEnvironment;
class ILogger;

std::string GetDefaultExtensionsPath();
char GetPathSeparator();
class PluginFramework
{
  public:
    explicit PluginFramework(ILogger* logger, ICodecRegistry* codec_registry, std::unique_ptr<IEnvironment> env,
        std::unique_ptr<IDirectoryScaner> directory_scaner, std::unique_ptr<ILibraryLoader> library_loader,
        const std::string& extensions_path);
    ~PluginFramework();
    mtimgcodecStatus_t registerExtension(mtimgcodecExtension_t* extension, const mtimgcodecExtensionDesc_t* extension_desc);
    mtimgcodecStatus_t unregisterExtension(mtimgcodecExtension_t extension);
    void unregisterAllExtensions();

    void discoverAndLoadExtModules();
    void loadExtModule(const std::string& modulePath);

  private:
    struct Module
    {
        std::string path_;
        ILibraryLoader::LibraryHandle lib_handle_;
        mtimgcodecExtensionModuleEntryFunc_t extension_entry_;
    };

    struct Extension
    {
        mtimgcodecExtension_t handle_;
        mtimgcodecExtensionDesc_t desc_;
        Module module_;
    };

    mtimgcodecStatus_t registerExtension(
        mtimgcodecExtension_t* extension, const mtimgcodecExtensionDesc_t* extension_desc, const Module& module);
    mtimgcodecStatus_t unregisterExtension(std::map<std::string, Extension>::const_iterator it);

    ICodec* ensureExistsAndRetrieveCodec(const char* codec_name);

    mtimgcodecStatus_t registerEncoder(const mtimgcodecEncoderDesc_t* desc, float priority);
    mtimgcodecStatus_t unregisterEncoder(const mtimgcodecEncoderDesc_t* desc);
    mtimgcodecStatus_t registerDecoder(const mtimgcodecDecoderDesc_t* desc, float priority);
    mtimgcodecStatus_t unregisterDecoder(const mtimgcodecDecoderDesc_t* desc);
    mtimgcodecStatus_t registerParser(const mtimgcodecParserDesc_t* desc, float priority);
    mtimgcodecStatus_t unregisterParser(const mtimgcodecParserDesc_t* desc);

    mtimgcodecStatus_t log(const mtimgcodecDebugMessageSeverity_t message_severity, const mtimgcodecDebugMessageCategory_t message_category,
        const mtimgcodecDebugMessageData_t* callback_data);

    static mtimgcodecStatus_t static_register_encoder(void* instance, const mtimgcodecEncoderDesc_t* desc, float priority);
    static mtimgcodecStatus_t static_unregister_encoder(void* instance, const mtimgcodecEncoderDesc_t* desc);
    static mtimgcodecStatus_t static_register_decoder(void* instance, const mtimgcodecDecoderDesc_t* desc, float priority);
    static mtimgcodecStatus_t static_unregister_decoder(void* instance, const mtimgcodecDecoderDesc_t* desc);
    static mtimgcodecStatus_t static_register_parser(void* instance, const mtimgcodecParserDesc_t* desc, float priority);
    static mtimgcodecStatus_t static_unregister_parser(void* instance, const mtimgcodecParserDesc_t* desc);

    static mtimgcodecStatus_t static_log(void* instance, const mtimgcodecDebugMessageSeverity_t message_severity,
        const mtimgcodecDebugMessageCategory_t message_category, const mtimgcodecDebugMessageData_t* callback_data);

    ILogger* logger_;
    std::unique_ptr<IEnvironment> env_;
    std::unique_ptr<IDirectoryScaner> directory_scaner_;
    std::unique_ptr<ILibraryLoader> library_loader_;
    std::map<std::string, Extension> extensions_;
    mtimgcodecFrameworkDesc_t framework_desc_;
    ICodecRegistry* codec_registry_;
    std::vector<std::string> extension_paths_;
};
} // namespace mtimgcodec
