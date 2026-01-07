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

#include <cassert>
#include <iostream>

#include <mtimgcodec.h>
#include "idebug_messenger.h"

#define TERM_NORMAL "\033[0m"
#define TERM_RED "\033[0;31m"
#define TERM_YELLOW "\033[0;33m"
#define TERM_GREEN "\033[0;32m"
#define TERM_MAGENTA "\033[1;35m"

namespace mtimgcodec {

class DefaultDebugMessenger : public IDebugMessenger
{
  public:
    DefaultDebugMessenger(uint32_t message_severity = MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEFAULT,
        uint32_t message_category = MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_ALL)
        : desc_{MTIMGCODEC_STRUCTURE_TYPE_DEBUG_MESSENGER_DESC, sizeof(mtimgcodecDebugMessengerDesc_t), nullptr, message_severity, message_category,
              DefaultDebugMessenger::static_debug_callback, this}
    {
    }

    const mtimgcodecDebugMessengerDesc_t* getDesc() override { return &desc_; }

  private:
    int debugCallback(const mtimgcodecDebugMessageSeverity_t message_severity, const mtimgcodecDebugMessageCategory_t message_category,
        const mtimgcodecDebugMessageData_t* callback_data)
    {
        switch (message_severity) {
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_FATAL:
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ERROR:
            std::cerr << TERM_RED;
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_WARNING:
            std::cerr << TERM_YELLOW;
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_INFO:
            std::cerr << TERM_GREEN;
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_TRACE:
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEBUG:
            std::cerr << TERM_MAGENTA;
            break;
        default:
            break;
        }

        switch (message_severity) {
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_FATAL:
            std::cerr << "[FATAL ERROR] ";
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ERROR:
            std::cerr << "[ERROR] ";
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_WARNING:
            std::cerr << "[WARNING] ";
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_INFO:
            std::cerr << "[INFO] ";
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEBUG:
            std::cerr << "[DEBUG] ";
            break;
        case MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_TRACE:
            std::cerr << "[TRACE] ";
            break;

        default:
            std::cerr << "UNKNOWN: ";
            break;
        }

        std::cerr << TERM_NORMAL;
        std::cerr << "[" << callback_data->codec_id << "] ";
        std::cerr << callback_data->message << std::endl;

        return 0;
    }

    static int static_debug_callback(const mtimgcodecDebugMessageSeverity_t message_severity,
        const mtimgcodecDebugMessageCategory_t message_category, const mtimgcodecDebugMessageData_t* callback_data, void* user_data)
    {
        assert(user_data);
        DefaultDebugMessenger* handle = reinterpret_cast<DefaultDebugMessenger*>(user_data);
        return handle->debugCallback(message_severity, message_category, callback_data);
    }

    const mtimgcodecDebugMessengerDesc_t desc_;
};

} //namespace mtimgcodec