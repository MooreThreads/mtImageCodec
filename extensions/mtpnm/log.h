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
#include <sstream>
#include <string>

#ifdef NDEBUG
    #define MTIMGCODEC_SEVERITY MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_INFO
#else
    #define MTIMGCODEC_SEVERITY MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_TRACE
#endif

#define MTIMGCODEC_LOG(framework, id, svr, type, msg)                                                                                      \
    do {                                                                                                                                   \
        if (svr >= MTIMGCODEC_SEVERITY) {                                                                                                  \
            std::stringstream ss{};                                                                                                        \
            ss << msg;                                                                                                                     \
            std::string msg_str{ss.str()};                                                                                                 \
            mtimgcodecDebugMessageData_t data{MTIMGCODEC_STRUCTURE_TYPE_DEBUG_MESSAGE_DATA, sizeof(mtimgcodecDebugMessageData_t), nullptr, \
                msg_str.c_str(), 0, nullptr, id, MTIMGCODEC_VER};                                                                          \
            framework->log(framework->instance, svr, type, &data);                                                                         \
        }                                                                                                                                  \
    } while (0)

#define MTIMGCODEC_LOG_TRACE(framework, id, ...) \
    MTIMGCODEC_LOG(framework, id, MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_TRACE, MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL, __VA_ARGS__)
#define MTIMGCODEC_LOG_DEBUG(framework, id, ...) \
    MTIMGCODEC_LOG(framework, id, MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEBUG, MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL, __VA_ARGS__)
#define MTIMGCODEC_LOG_INFO(framework, id, ...) \
    MTIMGCODEC_LOG(framework, id, MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_INFO, MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL, __VA_ARGS__)
#define MTIMGCODEC_LOG_WARNING(framework, id, ...) \
    MTIMGCODEC_LOG(framework, id, MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_WARNING, MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL, __VA_ARGS__)
#define MTIMGCODEC_LOG_ERROR(framework, id, ...) \
    MTIMGCODEC_LOG(framework, id, MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ERROR, MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL, __VA_ARGS__)
#define MTIMGCODEC_LOG_FATAL(framework, id, ...) \
    MTIMGCODEC_LOG(framework, id, MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_FATAL, MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL, __VA_ARGS__)
