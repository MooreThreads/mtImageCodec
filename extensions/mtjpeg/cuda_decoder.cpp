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
#define NOMINMAX
#include "cuda_decoder.h"
#include <library_types.h>
#include <mtimgcodec.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <memory>
#include <numeric>
#include <nvtx3/nvtx3.hpp>
#include <set>
#include <vector>
#include "errors_handling.h"
#include "log.h"
#include "mtjpeg_utils.h"
#include "type_convert.h"

#define DEFAULT_GPU_HYBRID_HUFFMAN_THRESHOLD 1000u * 1000u

#if WITH_DYNAMIC_MTJPEG_ENABLED
    #include "dynlink/dynlink_mtjpeg.h"
#else
    #define mtjpegIsSymbolAvailable(T) (true)
#endif

namespace mtjpeg {

struct Decoder
{
    Decoder(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params,
        const char* options = nullptr);
    ~Decoder();

    mtimgcodecProcessingStatus_t canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecProcessingStatus_t static_can_decode(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<Decoder*>(decoder);
            return handle->canDecode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_PROCESSING_STATUS_FAIL;
        }
    }

    mtimgcodecStatus_t decode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
        const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecStatus_t static_decode_sample(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<Decoder*>(decoder);
            return handle->decode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            ;
        }
    }

    static mtimgcodecStatus_t static_destroy(mtimgcodecDecoder_t decoder)
    {
        try {
            XM_CHECK_NULL(decoder);
            Decoder* handle = reinterpret_cast<Decoder*>(decoder);
            delete handle;
        } catch (const MtJpegException& e) {
            return e.mtimgcodecStatus();
        }
        return MTIMGCODEC_STATUS_SUCCESS;
    }

    void parseOptions(const char* options);

    const char* plugin_id_;
    mtjpegHandle_t handle_;
    mtjpegDevAllocatorV2_t device_allocator_;
    mtjpegPinnedAllocatorV2_t pinned_allocator_;
    const mtimgcodecFrameworkDesc_t* framework_;

    struct ParseState
    {
        std::optional<uint64_t> parsed_stream_id_;
        mtjpegJpegStream_t mtjpeg_stream_;
    };

    struct DecoderData
    {
        mtjpegJpegDecoder_t decoder = nullptr;
        mtjpegJpegState_t state = nullptr;
    };

    // Set of resources per-thread.
    // Some of them are double-buffered, so that we can simultaneously decode
    // the host part of the next sample, while the GPU part of the previous
    // is still consuming the data from the previous iteration pinned buffer.
    struct PerThreadResources
    {

        // double-buffered
        struct Page
        {
            // indexing via mtjpegBackend_t (MTJPEG_BACKEND_GPU_HYBRID and MTJPEG_BACKEND_HYBRID)
            std::array<DecoderData, 3> decoder_data;
            mtjpegBufferPinned_t pinned_buffer_;
            ParseState parse_state_;
        };
        std::array<Page, 2> pages_;
        int current_page_idx = 0;
        musaEvent_t event_;
        mtjpegBufferDevice_t device_buffer_;
    };
    std::vector<PerThreadResources> per_thread_;

    const mtimgcodecExecutionParams_t* exec_params_;
    size_t gpu_hybrid_huffman_threshold_ = DEFAULT_GPU_HYBRID_HUFFMAN_THRESHOLD;
    bool preallocate_buffers_ = true;
    std::optional<size_t> device_mem_padding_;
    std::optional<size_t> pinned_mem_padding_;
};

MtJpegCudaDecoderPlugin::MtJpegCudaDecoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : decoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC, sizeof(mtimgcodecDecoderDesc_t), NULL, this, plugin_id_, "jpeg",
          MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU, static_create, Decoder::static_destroy, Decoder::static_can_decode,
          Decoder::static_decode_sample, nullptr, nullptr}
    , framework_(framework)
{
}

mtimgcodecDecoderDesc_t* MtJpegCudaDecoderPlugin::getDecoderDesc()
{
    return &decoder_desc_;
}

void Decoder::parseOptions(const char* options)
{
    gpu_hybrid_huffman_threshold_ = DEFAULT_GPU_HYBRID_HUFFMAN_THRESHOLD;
    std::istringstream iss(options ? options : "");
    std::string token;
    while (std::getline(iss, token, ' ')) {
        std::string::size_type colon = token.find(':');
        std::string::size_type equal = token.find('=');
        if (colon == std::string::npos || equal == std::string::npos || colon > equal)
            continue;
        std::string module = token.substr(0, colon);
        if (module != "" && module != "mtjpeg_cuda_decoder")
            continue;
        std::string option = token.substr(colon + 1, equal - colon - 1);
        std::string value_str = token.substr(equal + 1);

        std::istringstream value(value_str);
        if (option == "hybrid_huffman_threshold") {
            value >> gpu_hybrid_huffman_threshold_;
        } else if (option == "device_memory_padding") {
            size_t padding_value = 0;
            value >> padding_value;
            device_mem_padding_ = padding_value;
        } else if (option == "host_memory_padding") {
            size_t padding_value = 0;
            value >> padding_value;
            pinned_mem_padding_ = padding_value;
        } else if (option == "preallocate_buffers") {
            value >> preallocate_buffers_;
        }
    }
}

Decoder::Decoder(
    const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : plugin_id_(plugin_id)
    , device_allocator_{nullptr, nullptr, nullptr}
    , pinned_allocator_{nullptr, nullptr, nullptr}
    , framework_(framework)
    , exec_params_(exec_params)
{
    parseOptions(options);

    if (!device_mem_padding_.has_value() && exec_params_->device_allocator && exec_params_->device_allocator->device_mem_padding != 0)
        device_mem_padding_ = exec_params_->device_allocator->device_mem_padding;
    if (!pinned_mem_padding_.has_value() && exec_params_->device_allocator && exec_params_->pinned_allocator->pinned_mem_padding != 0)
        pinned_mem_padding_ = exec_params_->pinned_allocator->pinned_mem_padding;

    bool use_mtjpeg_create_ex_v2 = false;
    if (mtjpegIsSymbolAvailable("mtjpegCreateExV2")) {
        if (exec_params_->device_allocator && exec_params_->device_allocator->device_malloc &&
            exec_params_->device_allocator->device_free) {
            device_allocator_.dev_ctx = exec_params_->device_allocator->device_ctx;
            device_allocator_.dev_malloc = exec_params_->device_allocator->device_malloc;
            device_allocator_.dev_free = exec_params_->device_allocator->device_free;
        } else {
            device_mem_padding_ = 0;
        }

        if (exec_params_->pinned_allocator && exec_params_->pinned_allocator->pinned_malloc &&
            exec_params_->pinned_allocator->pinned_free) {
            pinned_allocator_.pinned_ctx = exec_params_->pinned_allocator->pinned_ctx;
            pinned_allocator_.pinned_malloc = exec_params_->pinned_allocator->pinned_malloc;
            pinned_allocator_.pinned_free = exec_params_->pinned_allocator->pinned_free;
        } else {
            device_mem_padding_ = 0;
        }
        use_mtjpeg_create_ex_v2 =
            device_allocator_.dev_malloc && device_allocator_.dev_free && pinned_allocator_.pinned_malloc && pinned_allocator_.pinned_free;
    }

    unsigned int mtjpeg_flags = get_mtjpeg_flags("mtjpeg_cuda_decoder", options);

    if (use_mtjpeg_create_ex_v2) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        XM_CHECK_MTJPEG(mtjpegCreateExV2(MTJPEG_BACKEND_DEFAULT, &device_allocator_, &pinned_allocator_, mtjpeg_flags, &handle_));
#endif
    } else {
        XM_CHECK_MTJPEG(mtjpegCreateEx(MTJPEG_BACKEND_DEFAULT, nullptr, nullptr, mtjpeg_flags, &handle_));
    }

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
    if (device_mem_padding_.has_value() && device_mem_padding_.value() > 0) {
        XM_CHECK_MTJPEG(mtjpegSetDeviceMemoryPadding(device_mem_padding_.value(), handle_));
    }
    if (pinned_mem_padding_.has_value() && pinned_mem_padding_.value() > 0) {
        XM_CHECK_MTJPEG(mtjpegSetPinnedMemoryPadding(pinned_mem_padding_.value(), handle_));
    }
#endif

    auto executor = exec_params_->executor;
    int num_threads = executor->getNumThreads(executor->instance) + 1; // +1 for the caller thread, which can also run decoding

    per_thread_.reserve(num_threads);
    for (int i = 0; i < num_threads; i++) {
        per_thread_.emplace_back();
        auto& res = per_thread_.back();
        const int npages = res.pages_.size();

        XM_CHECK_CUDA(musaEventCreate(&res.event_));

        for (int page_idx = 0; page_idx < npages; page_idx++) {
            auto& p = res.pages_[page_idx];
            for (auto backend : {MTJPEG_BACKEND_DEFAULT, MTJPEG_BACKEND_HARDWARE}) {
                auto& decoder = p.decoder_data[backend].decoder;
                auto& state = p.decoder_data[backend].state;
                XM_CHECK_MTJPEG(mtjpegDecoderCreate(handle_, backend, &decoder));
                XM_CHECK_MTJPEG(mtjpegDecoderStateCreate(handle_, decoder, &state));
            }
            if (pinned_allocator_.pinned_malloc && pinned_allocator_.pinned_free) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
                XM_CHECK_MTJPEG(mtjpegBufferPinnedCreateV2(handle_, &pinned_allocator_, &p.pinned_buffer_));
#endif
#if MTJPEG_BUFFER_RESIZE_API
                if (preallocate_buffers_ && pinned_mem_padding_ > 0) {
                    if (mtjpegIsSymbolAvailable("mtjpegBufferPinnedResize")) {
                        MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_,
                            "Preallocating pinned buffer (thread#" << i << " page#" << page_idx
                                                                   << ") size=" << pinned_mem_padding_.value());
                        XM_CHECK_MTJPEG(mtjpegBufferPinnedResize(p.pinned_buffer_, pinned_mem_padding_.value(), res.stream_));
                    } else {
                        MTIMGCODEC_LOG_WARNING(framework_, plugin_id_, "mtjpegBufferPinnedResize not available. Skip preallocation");
                    }
                }
#endif
            } else {
                XM_CHECK_MTJPEG(mtjpegBufferPinnedCreate(handle_, nullptr, &p.pinned_buffer_));
            }
            XM_CHECK_MTJPEG(mtjpegJpegStreamCreate(handle_, &p.parse_state_.mtjpeg_stream_));
        }
        if (device_allocator_.dev_malloc && device_allocator_.dev_free) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
            XM_CHECK_MTJPEG(mtjpegBufferDeviceCreateV2(handle_, &device_allocator_, &res.device_buffer_));
#endif
#if MTJPEG_BUFFER_RESIZE_API
            if (preallocate_buffers_ && pinned_mem_padding_ > 0) {
                if (mtjpegIsSymbolAvailable("mtjpegBufferDeviceResize")) {
                    MTIMGCODEC_LOG_DEBUG(
                        framework_, plugin_id_, "Preallocating device buffer (thread#" << i << ") size=" << device_mem_padding_.value());
                    XM_CHECK_MTJPEG(mtjpegBufferDeviceResize(res.device_buffer_, device_mem_padding_.value(), res.stream_));
                } else {
                    MTIMGCODEC_LOG_WARNING(framework_, plugin_id_, "mtjpegBufferDeviceResize not available. Skip preallocation");
                }
            }
#endif
        } else {
            XM_CHECK_MTJPEG(mtjpegBufferDeviceCreate(handle_, nullptr, &res.device_buffer_));
        }
    }
}

mtimgcodecStatus_t MtJpegCudaDecoderPlugin::create(
    mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_create");
        XM_CHECK_NULL(decoder);
        XM_CHECK_NULL(exec_params);
        if (exec_params->device_id == MTIMGCODEC_DEVICE_CPU_ONLY)
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;

        *decoder = reinterpret_cast<mtimgcodecDecoder_t>(new Decoder(plugin_id_, framework_, exec_params, options));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtjpeg decoder:" << e.info());
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t MtJpegCudaDecoderPlugin::static_create(
    void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    MtJpegCudaDecoderPlugin* handle = reinterpret_cast<MtJpegCudaDecoderPlugin*>(instance);
    return handle->create(decoder, exec_params, options);
}

Decoder::~Decoder()
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_destroy");

        for (auto& res : per_thread_) {
            const int npages = res.pages_.size();
            for (int page_idx = 0; page_idx < npages; page_idx++) {
                auto& p = res.pages_[page_idx];
                if (p.parse_state_.mtjpeg_stream_) {
                    XM_MTJPEG_LOG_DESTROY(mtjpegJpegStreamDestroy(p.parse_state_.mtjpeg_stream_));
                }
                if (p.pinned_buffer_) {
                    XM_MTJPEG_LOG_DESTROY(mtjpegBufferPinnedDestroy(p.pinned_buffer_));
                }
                for (auto& decoder_data : p.decoder_data) {
                    if (decoder_data.state) {
                        XM_MTJPEG_LOG_DESTROY(mtjpegJpegStateDestroy(decoder_data.state));
                    }
                    if (decoder_data.decoder) {
                        XM_MTJPEG_LOG_DESTROY(mtjpegDecoderDestroy(decoder_data.decoder));
                    }
                }
            }
            if (res.device_buffer_) {
                XM_MTJPEG_LOG_DESTROY(mtjpegBufferDeviceDestroy(res.device_buffer_));
            }
            if (res.event_) {
                XM_CUDA_LOG_DESTROY(musaEventDestroy(res.event_));
            }
        }
        per_thread_.clear();

        if (handle_)
            XM_MTJPEG_LOG_DESTROY(mtjpegDestroy(handle_));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not properly destroy mtjpeg decoder - " << e.info());
    }
}

mtimgcodecProcessingStatus_t Decoder::canDecode(
    const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int tid)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "can_decode ");
        XM_CHECK_NULL(image);
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        mtimgcodecJpegImageInfo_t cs_jpeg_image_info{MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO, sizeof(mtimgcodecJpegImageInfo_t), nullptr};
        mtimgcodecImageInfo_t cs_image_info{
            MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), static_cast<void*>(&cs_jpeg_image_info)};

        code_stream->getImageInfo(code_stream->instance, &cs_image_info);

        bool is_jpeg = strcmp(cs_image_info.codec_name, "jpeg") == 0;
        if (!is_jpeg) {
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }

        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        static const std::set<mtimgcodecJpegEncoding_t> encodings_{MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT,
            MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN, MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN};
        bool supported_encoding = encodings_.find(cs_jpeg_image_info.encoding) != encodings_.end();
        if (!supported_encoding) {
            return MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED;
        }

        mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
        static const std::set<mtimgcodecColorSpec_t> supported_color_space{MTIMGCODEC_COLORSPEC_UNCHANGED, MTIMGCODEC_COLORSPEC_SRGB,
            MTIMGCODEC_COLORSPEC_GRAY, MTIMGCODEC_COLORSPEC_SYCC, MTIMGCODEC_COLORSPEC_CMYK, MTIMGCODEC_COLORSPEC_YCCK};
        if (supported_color_space.find(image_info.color_spec) == supported_color_space.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED;
        }

        static const std::set<mtimgcodecChromaSubsampling_t> supported_css{MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_422,
            MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_411, MTIMGCODEC_SAMPLING_410, MTIMGCODEC_SAMPLING_GRAY,
            MTIMGCODEC_SAMPLING_410V};
        if (supported_css.find(image_info.chroma_subsampling) == supported_css.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }

        static const std::set<mtimgcodecSampleFormat_t> supported_sample_format{
            MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED,
            MTIMGCODEC_SAMPLEFORMAT_P_RGB,
            MTIMGCODEC_SAMPLEFORMAT_I_RGB,
            MTIMGCODEC_SAMPLEFORMAT_P_BGR,
            MTIMGCODEC_SAMPLEFORMAT_I_BGR,
            MTIMGCODEC_SAMPLEFORMAT_P_Y,
            MTIMGCODEC_SAMPLEFORMAT_P_YUV,
        };
        if (supported_sample_format.find(image_info.sample_format) == supported_sample_format.end()) {
            status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED;
        }

        for (uint32_t p = 0; p < image_info.num_planes; ++p) {
            auto sample_type = image_info.plane_info[p].sample_type;
            if (sample_type != MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8) {
                status |= MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED;
            }
        }
        return status;
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if mtjpeg can decode - " << e.info());
    }
    return MTIMGCODEC_PROCESSING_STATUS_FAIL;
}

mtimgcodecStatus_t Decoder::decode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    assert(code_stream->io_stream);
    void* encoded_stream_data_raw = nullptr;
    uint8_t* encoded_stream_data = nullptr;
    size_t encoded_stream_data_size = 0;
    if (code_stream->io_stream->size(code_stream->io_stream->instance, &encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
    if (code_stream->io_stream->map(code_stream->io_stream->instance, &encoded_stream_data_raw, 0, encoded_stream_data_size) !=
        MTIMGCODEC_STATUS_SUCCESS) {
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
        return MTIMGCODEC_STATUS_EXECUTION_FAILED;
    }
    encoded_stream_data = static_cast<uint8_t*>(encoded_stream_data_raw);
    assert(encoded_stream_data != nullptr);
    assert(encoded_stream_data_size > 0);

    PerThreadResources& t = per_thread_[thread_idx];
    t.current_page_idx = (t.current_page_idx + 1) % 2;
    int page_idx = t.current_page_idx;
    auto& p = t.pages_[page_idx];

    try {
        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return ret;
        }

        unsigned char* device_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

        mtjpegDecodeParams_t mtjpeg_params_;
        XM_CHECK_MTJPEG(mtjpegDecodeParamsCreate(handle_, &mtjpeg_params_));
        std::unique_ptr<std::remove_pointer<mtjpegDecodeParams_t>::type, decltype(&mtjpegDecodeParamsDestroy)> mtjpeg_params(
            mtjpeg_params_, &mtjpegDecodeParamsDestroy);
        int num_channels = std::max(image_info.num_planes, image_info.plane_info[0].num_channels);
        auto sample_format = num_channels == 1 ? MTIMGCODEC_SAMPLEFORMAT_P_Y : image_info.sample_format;
        mtjpegOutputFormat_t mtjpeg_format = mtimgcodec_to_mtjpeg_format(sample_format);
        XM_CHECK_MTJPEG(mtjpegDecodeParamsSetOutputFormat(mtjpeg_params.get(), mtjpeg_format));

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        int allow_cmyk = (image_info.color_spec != MTIMGCODEC_COLORSPEC_UNCHANGED) &&
                         (image_info.color_spec != MTIMGCODEC_COLORSPEC_CMYK) && ((image_info.color_spec != MTIMGCODEC_COLORSPEC_YCCK));
        XM_CHECK_MTJPEG(mtjpegDecodeParamsSetAllowCMYK(mtjpeg_params.get(), allow_cmyk));

        if (params->apply_exif_orientation) {
            mtjpegExifOrientation_t orientation = mtimgcodec_to_mtjpeg_orientation(image_info.orientation);

            // This is a workaround for a known bug in mtjpeg.
            if (!mtjpeg_at_least(12, 2, 0)) {
                if (orientation == MTJPEG_ORIENTATION_ROTATE_90)
                    orientation = MTJPEG_ORIENTATION_ROTATE_270;
                else if (orientation == MTJPEG_ORIENTATION_ROTATE_270)
                    orientation = MTJPEG_ORIENTATION_ROTATE_90;
            }

            if (orientation == MTJPEG_ORIENTATION_UNKNOWN) {
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_ORIENTATION_UNSUPPORTED);
                return MTIMGCODEC_STATUS_EXECUTION_FAILED;
            }

            if (orientation != MTJPEG_ORIENTATION_NORMAL) {
                if (!mtjpegIsSymbolAvailable("mtjpegDecodeParamsSetExifOrientation")) {
                    image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_ORIENTATION_UNSUPPORTED);
                    return MTIMGCODEC_STATUS_EXECUTION_FAILED;
                }
                MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "Setting up EXIF orientation " << orientation);
                XM_CHECK_MTJPEG(mtjpegDecodeParamsSetExifOrientation(mtjpeg_params.get(), orientation));
            }
        }

        if (params->enable_roi && image_info.region.ndim > 0) {
            auto region = image_info.region;
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_,
                "Setting up ROI :" << region.start[0] << ", " << region.start[1] << ", " << region.end[0] << ", " << region.end[1]);
            auto roi_width = region.end[1] - region.start[1];
            auto roi_height = region.end[0] - region.start[0];
            XM_CHECK_MTJPEG(mtjpegDecodeParamsSetROI(mtjpeg_params.get(), region.start[1], region.start[0], roi_width, roi_height));
        } else {
            XM_CHECK_MTJPEG(mtjpegDecodeParamsSetROI(mtjpeg_params.get(), 0, 0, -1, -1));
        }
#endif
        {
            nvtx3::scoped_range marker{"mtjpegJpegStreamParse"};
            XM_CHECK_MTJPEG(mtjpegJpegStreamParse(handle_, encoded_stream_data, encoded_stream_data_size,
                false, false, p.parse_state_.mtjpeg_stream_));
        }

        int is_gpu_hybrid_supported = -1;                    // zero means is supported
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        mtjpegJpegEncoding_t jpeg_encoding;
        mtjpegJpegStreamGetJpegEncoding(p.parse_state_.mtjpeg_stream_, &jpeg_encoding);

        if (jpeg_encoding == MTJPEG_ENCODING_BASELINE_DCT) { //gpu hybrid is not supported for progressive
            XM_CHECK_MTJPEG(mtjpegDecoderJpegSupported(p.decoder_data[MTJPEG_BACKEND_GPU_HYBRID].decoder, p.parse_state_.mtjpeg_stream_,
                mtjpeg_params.get(), &is_gpu_hybrid_supported));
        }
#endif

        bool is_gpu_hybrid = (image_info.plane_info[0].height * image_info.plane_info[0].width) > gpu_hybrid_huffman_threshold_ &&
                             is_gpu_hybrid_supported == 0;
        auto& decoder_data = is_gpu_hybrid ? p.decoder_data[MTJPEG_BACKEND_GPU_HYBRID] : p.decoder_data[MTJPEG_BACKEND_DEFAULT];
        auto& decoder = decoder_data.decoder;
        auto& state = decoder_data.state;

        XM_CHECK_MTJPEG(mtjpegStateAttachPinnedBuffer(state, p.pinned_buffer_));

        {
            nvtx3::scoped_range marker{"mtjpegDecodeJpegHost (is_gpu_hybrid=" + std::to_string(is_gpu_hybrid) + ")"};
            XM_CHECK_MTJPEG(mtjpegDecodeJpegHost(handle_, decoder, state, mtjpeg_params.get(), p.parse_state_.mtjpeg_stream_));
        }

        mtjpegImage_t mtjpeg_image;
        unsigned char* ptr = device_buffer;
        for (uint32_t c = 0; c < image_info.num_planes; ++c) {
            mtjpeg_image.channel[c] = ptr;
            mtjpeg_image.pitch[c] = image_info.plane_info[c].row_stride;
            ptr += mtjpeg_image.pitch[c] * image_info.plane_info[c].height;
        }

        // Waits for GPU stage from previous iteration (on this thread)
        XM_CHECK_CUDA(musaEventSynchronize(t.event_));

        XM_CHECK_MTJPEG(mtjpegStateAttachDeviceBuffer(state, t.device_buffer_));

        XM_CHECK_MTJPEG(mtjpegDecodeJpegTransferToDevice(handle_, decoder, state, p.parse_state_.mtjpeg_stream_, image_info.cuda_stream));

        {
            nvtx3::scoped_range marker{"mtjpegDecodeJpegDevice"};
            XM_CHECK_MTJPEG(mtjpegDecodeJpegDevice(handle_, decoder, state, &mtjpeg_image, image_info.cuda_stream));
        }
        // this captures the state of image_info.cuda_stream in the musa event t.event_
        XM_CHECK_CUDA(musaEventRecord(t.event_, image_info.cuda_stream));

        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not decode jpeg code stream - " << e.info());
        image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        return MTIMGCODEC_STATUS_SUCCESS;
    }
}

} // namespace mtjpeg
