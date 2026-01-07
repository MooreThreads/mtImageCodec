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
#include "stream_device.h"
#include <sstream>
#include <unordered_map>

namespace mtimgcodec {

MUdevice get_stream_device(musaStream_t stream)
{
    musaError_t last_error = musaGetLastError();
    if (last_error != musaSuccess) {
        std::stringstream ss;
        ss << "Unhandled CUDA error: " << musaGetErrorName(last_error) << " " << musaGetErrorString(last_error);
        throw std::runtime_error(ss.str());
    }

    if (stream == 0 || stream == musaStreamLegacy || stream == musaStreamPerThread) {
        int dev = 0;
        if (musaGetDevice(&dev) != musaSuccess) {
            throw std::runtime_error("Unable to get device id");
        }
        MUdevice device_handle;
        if (muDeviceGet(&device_handle, dev) != MUSA_SUCCESS) {
            throw std::runtime_error(std::string("Unable to get device handle for device #") + std::to_string(dev));
        }
        return device_handle;
    }

    MUcontext context;
    MUresult result = muStreamGetCtx(stream, &context);
    if (result != MUSA_SUCCESS) {
        throw std::runtime_error(std::string("Unable to get context for stream ") + std::to_string(reinterpret_cast<uintptr_t>(stream)));
    }
    result = muCtxPushCurrent(context);
    if (result != MUSA_SUCCESS) {
        throw std::runtime_error(std::string("Unable to push context ") + std::to_string(reinterpret_cast<uintptr_t>(context)) +
                                 std::string(" for stream ") + std::to_string(reinterpret_cast<uintptr_t>(stream)));
    }
    MUdevice stream_device_handle;
    result = muCtxGetDevice(&stream_device_handle);
    if (result != MUSA_SUCCESS) {
        throw std::runtime_error(std::string("Unable to get device from context ") + std::to_string(reinterpret_cast<uintptr_t>(context)) +
                                 std::string(" for stream ") + std::to_string(reinterpret_cast<uintptr_t>(stream)));
    }
    result = muCtxPopCurrent(&context);
    if (result != MUSA_SUCCESS) {
        throw std::runtime_error(std::string("Unable to pop context ") + std::to_string(reinterpret_cast<uintptr_t>(context)) +
                                 std::string(" for stream ") + std::to_string(reinterpret_cast<uintptr_t>(stream)));
    }
    return stream_device_handle;
}

// Check if the device (and current driver) associated with the given stream
// can use asynchronous memory allocations and deallocations
bool can_use_async_mem_ops(musaStream_t stream)
{
    MUdevice stream_device_handle = get_stream_device(stream);
    int attribute_res_val;
    MUresult result = muDeviceGetAttribute(&attribute_res_val, MU_DEVICE_ATTRIBUTE_MEMORY_POOLS_SUPPORTED, stream_device_handle);
    if (result == MUSA_SUCCESS && attribute_res_val == 1) {
        return true;
    }
    return false;
}

// Retrieve the device id associated with the musaStream_t
int get_stream_device_id(musaStream_t stream)
{
    static thread_local std::unordered_map<MUdevice, int> handle_to_device_id;
    MUdevice stream_device_handle = get_stream_device(stream);
    auto it = handle_to_device_id.find(stream_device_handle);
    if (it == handle_to_device_id.end()) {
        int device_count;
        if (musaGetDeviceCount(&device_count) != musaSuccess) {
            throw std::runtime_error("Unable to get device count");
        }
        for (int device_ordinal = 0; device_ordinal < device_count; ++device_ordinal) {
            MUdevice device_handle;
            if (muDeviceGet(&device_handle, device_ordinal) != MUSA_SUCCESS) {
                throw std::runtime_error(std::string("Unable to get device handle for device #") + std::to_string(device_ordinal));
            }
            handle_to_device_id[device_handle] = device_ordinal;
        }
        return handle_to_device_id.at(stream_device_handle);
    }
    return it->second;
}

} // namespace mtimgcodec