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

#include "code_stream.h"
#include <atomic>
#include <cstring>
#include <iostream>
#include <nvtx3/nvtx3.hpp>
#include <string>
#include "codec.h"
#include "codec_registry.h"
#include "image_parser.h"
#include "imgproc/exception.h"
#include "log.h"

namespace mtimgcodec {

static std::atomic<uint64_t> s_id(0);

CodeStream::CodeStream(ICodecRegistry* codec_registry, std::unique_ptr<IIoStreamFactory> io_stream_factory)
    : codec_registry_(codec_registry)
    , parser_(nullptr)
    , io_stream_factory_(std::move(io_stream_factory))
    , io_stream_(nullptr)
    , io_stream_desc_{MTIMGCODEC_STRUCTURE_TYPE_IO_STREAM_DESC, sizeof(mtimgcodecIoStreamDesc_t), nullptr, this, read_static, write_static,
          putc_static, skip_static, seek_static, tell_static, size_static, reserve_static, flush_static, map_static, unmap_static}
    , code_stream_desc_{MTIMGCODEC_STRUCTURE_TYPE_CODE_STREAM_DESC, sizeof(mtimgcodecCodeStreamDesc_t), nullptr, this,
          s_id.fetch_add(1, std::memory_order_relaxed), &io_stream_desc_, static_get_image_info}
{
}

CodeStream::~CodeStream()
{
}

IImageParser* CodeStream::getParser()
{
    if (parser_ == nullptr) {
        auto parser = codec_registry_->getParser(&code_stream_desc_);
        if (!parser) {
            throw Exception(UNSUPPORTED_FORMAT_STATUS, "The encoded stream did not match any of the available format parsers",
                "CodeStream::parse - Encoded stream parsing");
        }

        parser_ = std::move(parser);
    }
    return parser_.get();
}

void CodeStream::parseFromFile(const std::string& file_name)
{
    io_stream_ = io_stream_factory_->createFileIoStream(file_name, false, true, false);
}

void CodeStream::parseFromMem(const unsigned char* data, size_t size)
{
    io_stream_ = io_stream_factory_->createMemIoStream(data, size);
}
void CodeStream::setOutputToFile(const char* file_name)
{
    io_stream_ = io_stream_factory_->createFileIoStream(file_name, false, false, true);
}

void CodeStream::setOutputToHostMem(void* ctx, mtimgcodecResizeBufferFunc_t resize_buffer_func)
{
    io_stream_ = io_stream_factory_->createMemIoStream(ctx, resize_buffer_func);
}

template <typename T>
void copy(T& dst, const T& src)
{
    void* struct_next = dst.struct_next;
    dst = src;
    dst.struct_next = struct_next;
}

mtimgcodecStatus_t CodeStream::getImageInfo(mtimgcodecImageInfo_t* image_info)
{
    assert(image_info);
    if (parse_status_ == MTIMGCODEC_STATUS_NOT_INITIALIZED) {
        IImageParser* parser = getParser();
        if (parser)
            parse_status_ = parser->getImageInfo(&code_stream_desc_, &image_info_);
    }

    if (parse_status_ != MTIMGCODEC_STATUS_SUCCESS) {
        return parse_status_;
    }

    void* struct_next = image_info->struct_next;
    *image_info = image_info_;
    image_info->struct_next = struct_next;

    while (struct_next) {
        auto* ptr = reinterpret_cast<mtimgcodecImageInfo_t*>(struct_next);
        auto* next_struct_next = ptr->struct_next;
        switch (ptr->struct_type) {
        case MTIMGCODEC_STRUCTURE_TYPE_TILE_GEOMETRY_INFO:
            copy(*reinterpret_cast<mtimgcodecTileGeometryInfo_t*>(ptr), tile_geometry_info_);
            break;
        case MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO:
            copy(*reinterpret_cast<mtimgcodecJpegImageInfo_t*>(ptr), jpeg_info_);
            break;
        default:
            assert(false);
        }
        struct_next = next_struct_next;
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t CodeStream::setImageInfo(const mtimgcodecImageInfo_t* image_info)
{
    void* tmp_struct_next = image_info_.struct_next;
    image_info_ = *image_info;
    image_info_.struct_next = tmp_struct_next;

    void* struct_next = image_info->struct_next;
    while (struct_next) {
        auto* ptr = reinterpret_cast<mtimgcodecImageInfo_t*>(struct_next);
        switch (ptr->struct_type) {
        case MTIMGCODEC_STRUCTURE_TYPE_TILE_GEOMETRY_INFO:
            copy(tile_geometry_info_, *reinterpret_cast<mtimgcodecTileGeometryInfo_t*>(ptr));
            break;
        case MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO:
            copy(jpeg_info_, *reinterpret_cast<mtimgcodecJpegImageInfo_t*>(ptr));
            break;
        default:
            assert(false);
        }
        struct_next = ptr->struct_next;
    }
    parse_status_ = MTIMGCODEC_STATUS_SUCCESS;
    return MTIMGCODEC_STATUS_SUCCESS;
}

std::string CodeStream::getCodecName() const
{
    if (parse_status_ == MTIMGCODEC_STATUS_SUCCESS) {
        return  std::string(image_info_.codec_name);
    } else {
        IImageParser* parser = const_cast<CodeStream*>(this)->getParser();
        if (parser) {
            return parser->getCodecName();
        } else {
            return "";
        }

    }}

ICodec* CodeStream::getCodec() const
{
    return codec_registry_->getCodecByName(getCodecName().c_str());
}

mtimgcodecIoStreamDesc_t* CodeStream::getInputStreamDesc()
{
    return &io_stream_desc_;
}

mtimgcodecCodeStreamDesc_t* CodeStream::getCodeStreamDesc()
{
    return &code_stream_desc_;
}

mtimgcodecStatus_t CodeStream::read(size_t* output_size, void* buf, size_t bytes)
{
    try {
        assert(io_stream_);
        *output_size = io_stream_->read(buf, bytes);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::write(size_t* output_size, void* buf, size_t bytes)
{
    try {
        assert(io_stream_);
        *output_size = io_stream_->write(buf, bytes);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}
mtimgcodecStatus_t CodeStream::putc(size_t* output_size, unsigned char ch)
{
    try {
        assert(io_stream_);
        *output_size = io_stream_->putc(ch);

        return *output_size == 1 ? MTIMGCODEC_STATUS_SUCCESS : MTIMGCODEC_STATUS_BAD_CODESTREAM;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::skip(size_t count)
{
    try {
        assert(io_stream_);
        io_stream_->skip(count);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::seek(ptrdiff_t offset, int whence)
{
    try {
        assert(io_stream_);
        io_stream_->seek(offset, whence);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::tell(ptrdiff_t* offset)
{
    try {
        assert(io_stream_);
        *offset = io_stream_->tell();
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::size(size_t* size)
{
    try {
        assert(io_stream_);
        *size = io_stream_->size();
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::reserve(size_t bytes)
{
    try {
        assert(io_stream_);
        io_stream_->reserve(bytes);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::flush()
{
    try {
        assert(io_stream_);
        io_stream_->flush();
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::map(void** addr, size_t offset, size_t size)
{
    try {
        assert(io_stream_);
        *addr = io_stream_->map(offset, size);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::unmap(void* addr, size_t size)
{
    try {
        assert(io_stream_);
        io_stream_->unmap(addr, size);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (std::exception& e) {
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
}

mtimgcodecStatus_t CodeStream::read_static(void* instance, size_t* output_size, void* buf, size_t bytes)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->read(output_size, buf, bytes);
}

mtimgcodecStatus_t CodeStream::write_static(void* instance, size_t* output_size, void* buf, size_t bytes)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->write(output_size, buf, bytes);
}

mtimgcodecStatus_t CodeStream::putc_static(void* instance, size_t* output_size, unsigned char ch)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->putc(output_size, ch);
}

mtimgcodecStatus_t CodeStream::skip_static(void* instance, size_t count)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->skip(count);
}

mtimgcodecStatus_t CodeStream::seek_static(void* instance, ptrdiff_t offset, int whence)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->seek(offset, whence);
}

mtimgcodecStatus_t CodeStream::tell_static(void* instance, ptrdiff_t* offset)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->tell(offset);
}

mtimgcodecStatus_t CodeStream::size_static(void* instance, size_t* size)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->size(size);
}

mtimgcodecStatus_t CodeStream::reserve_static(void* instance, size_t bytes)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->reserve(bytes);
}

mtimgcodecStatus_t CodeStream::flush_static(void* instance)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->flush();
}

mtimgcodecStatus_t CodeStream::map_static(void* instance, void** addr, size_t offset, size_t size)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->map(addr, offset, size);
}

mtimgcodecStatus_t CodeStream::unmap_static(void* instance, void* addr, size_t size)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    return handle->unmap(addr, size);
}

mtimgcodecStatus_t CodeStream::static_get_image_info(void* instance, mtimgcodecImageInfo_t* result)
{
    assert(instance);
    CodeStream* handle = reinterpret_cast<CodeStream*>(instance);
    handle->getImageInfo(result);
    return MTIMGCODEC_STATUS_SUCCESS;
}

} // namespace mtimgcodec