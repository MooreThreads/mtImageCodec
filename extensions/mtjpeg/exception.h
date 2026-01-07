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

#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include <mtimgcodec.h>
#include <mtjpeg.h>

const char* getErrorString(mtjpegStatus_t);

class MtJpegException : public std::exception
{
  public:
    static MtJpegException FromMtJpegError(mtjpegStatus_t status, const std::string& where);
    static MtJpegException FromCUDAError(musaError_t status, const std::string& where);

    inline virtual ~MtJpegException() throw() {}

    virtual const char* what() const throw() { return info_.c_str(); }
    const std::string& info() const { return info_; }
    mtimgcodecStatus_t mtimgcodecStatus() const { return status_; }

  private:
    MtJpegException() = default;
    mtimgcodecStatus_t status_ = MTIMGCODEC_STATUS_SUCCESS;
    std::string info_;
};
