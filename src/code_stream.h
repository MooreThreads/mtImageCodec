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
#include <string>
#include <memory>
#include "io_stream.h"
#include "iimage_parser.h"
#include "icode_stream.h"
#include "iiostream_factory.h"

namespace mtimgcodec {

class ICodecRegistry;
class ICodec;

class CodeStream : public ICodeStream
{
  public:
    explicit CodeStream(ICodecRegistry* codec_registry, std::unique_ptr<IIoStreamFactory> io_stream_factory);
    ~CodeStream();
    void parseFromFile(const std::string& file_name) override;
    void parseFromMem(const unsigned char* data, size_t size) override;
    void setOutputToFile(const char* file_name) override;
    void setOutputToHostMem(void* ctx, mtimgcodecResizeBufferFunc_t get_buffer_func) override;
    mtimgcodecStatus_t getImageInfo(mtimgcodecImageInfo_t* image_info) override;
    mtimgcodecStatus_t setImageInfo(const mtimgcodecImageInfo_t* image_info) override;
    std::string getCodecName() const override;
    ICodec* getCodec() const override;
    mtimgcodecIoStreamDesc_t* getInputStreamDesc() override;
    mtimgcodecCodeStreamDesc_t* getCodeStreamDesc() override;

  private:
    IImageParser* getParser();
    mtimgcodecStatus_t read(size_t* output_size, void* buf, size_t bytes);
    mtimgcodecStatus_t write(size_t* output_size, void* buf, size_t bytes);
    mtimgcodecStatus_t putc(size_t* output_size, unsigned char ch);
    mtimgcodecStatus_t skip(size_t count);
    mtimgcodecStatus_t seek(ptrdiff_t offset, int whence);
    mtimgcodecStatus_t tell(ptrdiff_t* offset);
    mtimgcodecStatus_t size(size_t* size);
    mtimgcodecStatus_t reserve(size_t bytes);
    mtimgcodecStatus_t flush();
    mtimgcodecStatus_t map(void** addr, size_t offset, size_t size);
    mtimgcodecStatus_t unmap(void* addr, size_t size);

    static mtimgcodecStatus_t read_static(void* instance, size_t* output_size, void* buf, size_t bytes);
    static mtimgcodecStatus_t write_static(
        void* instance, size_t* output_size, void* buf, size_t bytes);
    static mtimgcodecStatus_t putc_static(void* instance, size_t* output_size, unsigned char ch);
    static mtimgcodecStatus_t skip_static(void* instance, size_t count);
    static mtimgcodecStatus_t seek_static(void* instance, ptrdiff_t offset, int whence);
    static mtimgcodecStatus_t tell_static(void* instance, ptrdiff_t* offset);
    static mtimgcodecStatus_t size_static(void* instance, size_t* size);
    static mtimgcodecStatus_t reserve_static(void* instance, size_t bytes);
    static mtimgcodecStatus_t flush_static(void* instance);
    static mtimgcodecStatus_t map_static(void* instance, void** addr, size_t offset, size_t size);
    static mtimgcodecStatus_t unmap_static(void* instance, void* addr, size_t size);

    static mtimgcodecStatus_t static_get_image_info(void* instance, mtimgcodecImageInfo_t* result);

    ICodecRegistry* codec_registry_;
    std::unique_ptr<IImageParser> parser_;
    std::unique_ptr<IIoStreamFactory> io_stream_factory_;
    std::unique_ptr<IoStream> io_stream_;
    mtimgcodecIoStreamDesc_t io_stream_desc_;
    mtimgcodecCodeStreamDesc_t code_stream_desc_;

    mtimgcodecStatus_t parse_status_ = MTIMGCODEC_STATUS_NOT_INITIALIZED;
    mtimgcodecTileGeometryInfo_t tile_geometry_info_{MTIMGCODEC_STRUCTURE_TYPE_TILE_GEOMETRY_INFO, sizeof(mtimgcodecTileGeometryInfo_t), nullptr};
    mtimgcodecJpegImageInfo_t jpeg_info_{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), &tile_geometry_info_};
    mtimgcodecImageInfo_t image_info_{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), &jpeg_info_};
};
} // namespace mtimgcodec