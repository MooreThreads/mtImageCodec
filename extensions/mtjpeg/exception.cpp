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

#include "exception.h"

const std::map<mtjpegStatus_t, mtimgcodecStatus_t> mtjpeg_status_to_mtimgcodec_error_map = 
    {{MTJPEG_STATUS_SUCCESS, MTIMGCODEC_STATUS_SUCCESS},    
    {MTJPEG_STATUS_NOT_INITIALIZED, MTIMGCODEC_STATUS_EXTENSION_NOT_INITIALIZED},
    {MTJPEG_STATUS_INVALID_PARAMETER, MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER},
    {MTJPEG_STATUS_INTERNAL_ERROR, MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR},
    {MTJPEG_STATUS_INCOMPLETE_BITSTREAM, MTIMGCODEC_STATUS_EXTENSION_INCOMPLETE_BITSTREAM},
    {MTJPEG_STATUS_IMPLEMENTATION_NOT_SUPPORTED, MTIMGCODEC_STATUS_EXTENSION_IMPLEMENTATION_NOT_SUPPORTED},
    {MTJPEG_STATUS_EXECUTION_FAILED, MTIMGCODEC_STATUS_EXTENSION_EXECUTION_FAILED},
    {MTJPEG_STATUS_BAD_JPEG, MTIMGCODEC_STATUS_EXTENSION_BAD_CODE_STREAM},
    {MTJPEG_STATUS_ARCH_MISMATCH, MTIMGCODEC_STATUS_EXTENSION_ARCH_MISMATCH},
    {MTJPEG_STATUS_ALLOCATOR_FAILURE, MTIMGCODEC_STATUS_EXTENSION_ALLOCATOR_FAILURE},
    {MTJPEG_STATUS_JPEG_NOT_SUPPORTED, MTIMGCODEC_STATUS_EXTENSION_CODESTREAM_UNSUPPORTED}};

namespace StatusStrings {
const std::string sExtNotInit        = "not initialized";
const std::string sExtInvalidParam   = "Invalid parameter";
const std::string sExtBadJpeg        = "Bad jpeg";
const std::string sExtJpegUnSupp     = "Jpeg not supported";
const std::string sExtAllocFail      = "allocator failure";
const std::string sExtArchMis        = "arch mismatch";
const std::string sExtIntErr         = "internal error";
const std::string sExtImplNA         = "implementation not supported";
const std::string sExtIncBits        = "incomplete bitstream";
const std::string sExtExeFailed      = "execution failed";
const std::string sExtCudaCallError  = "musa call error";
} // namespace StatusStrings

const char* getErrorString(mtjpegStatus_t eStatus_)
{
    switch (eStatus_) {        
    case MTJPEG_STATUS_ALLOCATOR_FAILURE:
        return StatusStrings::sExtAllocFail.c_str();
    case MTJPEG_STATUS_ARCH_MISMATCH:
        return StatusStrings::sExtArchMis.c_str();
    case MTJPEG_STATUS_BAD_JPEG:
        return StatusStrings::sExtBadJpeg.c_str();      
    case MTJPEG_STATUS_JPEG_NOT_SUPPORTED:
        return StatusStrings::sExtJpegUnSupp.c_str();
    case MTJPEG_STATUS_EXECUTION_FAILED:
        return StatusStrings::sExtExeFailed.c_str();
    case MTJPEG_STATUS_INCOMPLETE_BITSTREAM:
        return StatusStrings::sExtIncBits.c_str();
    case MTJPEG_STATUS_IMPLEMENTATION_NOT_SUPPORTED:
        return StatusStrings::sExtImplNA.c_str();
    case MTJPEG_STATUS_INTERNAL_ERROR:
        return StatusStrings::sExtIntErr.c_str();
    case MTJPEG_STATUS_INVALID_PARAMETER:
        return StatusStrings::sExtInvalidParam.c_str();
    case MTJPEG_STATUS_NOT_INITIALIZED:
        return StatusStrings::sExtNotInit.c_str();
    default:
        return StatusStrings::sExtIntErr.c_str();

    }
}

MtJpegException MtJpegException::FromMtJpegError(mtjpegStatus_t status, const std::string& where)
{
    MtJpegException e;
    e.status_ = MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;
    auto it = mtjpeg_status_to_mtimgcodec_error_map.find(status);
    if (it != mtjpeg_status_to_mtimgcodec_error_map.end())
        e.status_ = it->second;
    std::stringstream ss;
    ss << "mtjpeg error #" << static_cast<int>(status) << " (" << getErrorString(status) << ")" << " when running " << where;
    e.info_ = ss.str();
    return e;
}

MtJpegException MtJpegException::FromCUDAError(musaError_t status, const std::string& where)
{
    MtJpegException e;
    e.status_ = MTIMGCODEC_STATUS_EXTENSION_MUSA_CALL_ERROR;
    std::stringstream ss;
    ss << "CUDA error #" << static_cast<int>(status) << " when running " << where;
    e.info_ = ss.str();
    return e;
}

