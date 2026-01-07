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

#include "hw_decoder.h"
#include <mtimgcodec.h>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <numeric>
#include <sstream>
#include <vector>
#include <set>
#include "mtjpeg_utils.h"

#include <nvtx3/nvtx3.hpp>

#include "errors_handling.h"
#include "log.h"
#include "type_convert.h"

#if WITH_DYNAMIC_MTJPEG_ENABLED
    #include "dynlink/dynlink_mtjpeg.h"
#else
    #define mtjpegIsSymbolAvailable(T) (true)
#endif

namespace mtjpeg {
namespace {

struct DecoderImpl
{
    DecoderImpl(const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params,
        const char* options = nullptr);
    ~DecoderImpl();

    static mtimgcodecStatus_t static_destroy(mtimgcodecDecoder_t decoder);

    mtimgcodecProcessingStatus_t canDecode(
        const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecProcessingStatus_t static_can_decode(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t* image,
        const mtimgcodecCodeStreamDesc_t* code_stream, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<DecoderImpl*>(decoder);
            return handle->canDecode(image, code_stream, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_PROCESSING_STATUS_FAIL;
        }
    }

    mtimgcodecStatus_t decodeBatch(const mtimgcodecImageDesc_t** images, const mtimgcodecCodeStreamDesc_t** code_streams, int batch_size,
        const mtimgcodecDecodeParams_t* params, int thread_idx);
    static mtimgcodecStatus_t static_decode_batch(mtimgcodecDecoder_t decoder, const mtimgcodecImageDesc_t** images,
        const mtimgcodecCodeStreamDesc_t** code_streams, int batch_size, const mtimgcodecDecodeParams_t* params, int thread_idx)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<DecoderImpl*>(decoder);
            return handle->decodeBatch(images, code_streams, batch_size, params, thread_idx);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INTERNAL_ERROR;
        }
    }

    mtimgcodecStatus_t getMiniBatchSize(int* batch_size);
    static mtimgcodecStatus_t static_get_mini_batch_size(mtimgcodecDecoder_t decoder, int* batch_size)
    {
        try {
            XM_CHECK_NULL(decoder);
            auto handle = reinterpret_cast<DecoderImpl*>(decoder);
            return handle->getMiniBatchSize(batch_size);
        } catch (const std::runtime_error& e) {
            return MTIMGCODEC_STATUS_INTERNAL_ERROR;
        }
    }

    void parseOptions(const char* options);

    const char* plugin_id_;
    mtjpegHandle_t handle_;
    mtjpegDevAllocatorV2_t device_allocator_;
    mtjpegPinnedAllocatorV2_t pinned_allocator_;
    const mtimgcodecFrameworkDesc_t* framework_;

    mtjpegJpegState_t state_;
    musaEvent_t event_;
    std::vector<mtjpegJpegStream_t> mtjpeg_streams_;

    const mtimgcodecExecutionParams_t* exec_params_;
    unsigned int num_hw_engines_;
    unsigned int num_cores_per_hw_engine_;
    int preallocate_batch_size_ = 1;
    int preallocate_width_ = 1;
    int preallocate_height_ = 1;

    std::vector<const unsigned char*> batched_bitstreams_;
    std::vector<size_t> batched_bitstreams_size_;
    std::vector<mtjpegImage_t> batched_output_;
    std::vector<mtjpegDecodeParams_t> batched_mtjpeg_params_;
    std::vector<size_t> sample_idxs_;

    bool has_batched_ex_api_;
    mtjpegStatus_t hw_dec_info_status_ = MTJPEG_STATUS_IMPLEMENTATION_NOT_SUPPORTED;

    // Used in parallel CanDecode
    struct PerThreadResources {
        mtjpegJpegStream_t mtjpeg_stream_;
        mtjpegDecodeParams_t decode_params_;
        void* pinned_buffer_ = nullptr;
        size_t pinned_buffer_sz_ = 0;
        musaStream_t pinned_buffer_stream_ = 0;

        explicit PerThreadResources(mtjpegHandle_t handle) {
            XM_CHECK_MTJPEG(mtjpegJpegStreamCreate(handle, &mtjpeg_stream_));
            XM_CHECK_MTJPEG(mtjpegDecodeParamsCreate(handle, &decode_params_));
        }

        ~PerThreadResources() {
            if (pinned_buffer_sz_ > 0) {
                musaStreamSynchronize(pinned_buffer_stream_);
                musaFreeHost(pinned_buffer_);
            }
            mtjpegDecodeParamsDestroy(decode_params_);
            mtjpegJpegStreamDestroy(mtjpeg_stream_);
        }
    };
    std::vector<PerThreadResources> per_thread_;

    bool setDecodeParams(bool& need_params, mtimgcodecProcessingStatus_t& processing_status, mtjpegDecodeParams_t& mtjpeg_params,
        const mtimgcodecImageInfo_t& image_info, const mtimgcodecDecodeParams_t* user_params)
    {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        mtjpegDecodeParamsSetExifOrientation(mtjpeg_params, MTJPEG_ORIENTATION_NORMAL);
        if (user_params->apply_exif_orientation) {
            mtjpegExifOrientation_t orientation = mtimgcodec_to_mtjpeg_orientation(image_info.orientation);

            // This is a workaround for a known bug in mtjpeg.
            if (!mtjpeg_at_least(12, 2, 0)) {
                if (orientation == MTJPEG_ORIENTATION_ROTATE_90)
                    orientation = MTJPEG_ORIENTATION_ROTATE_270;
                else if (orientation == MTJPEG_ORIENTATION_ROTATE_270)
                    orientation = MTJPEG_ORIENTATION_ROTATE_90;
            }

            if (orientation == MTJPEG_ORIENTATION_UNKNOWN) {
                processing_status = MTIMGCODEC_PROCESSING_STATUS_ORIENTATION_UNSUPPORTED;
                return false;
            }

            if (orientation != MTJPEG_ORIENTATION_NORMAL) {
                need_params = true;
                MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "Setting up EXIF orientation " << orientation);
                if (MTJPEG_STATUS_SUCCESS != mtjpegDecodeParamsSetExifOrientation(mtjpeg_params, orientation)) {
                    MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "mtjpegDecodeParamsSetExifOrientation failed");
                    processing_status = MTIMGCODEC_PROCESSING_STATUS_ORIENTATION_UNSUPPORTED;
                    return false;
                }
            }
        }

        if (user_params->enable_roi && image_info.region.ndim > 0) {
            need_params = true;
            auto region = image_info.region;
            auto roi_width = region.end[1] - region.start[1];
            auto roi_height = region.end[0] - region.start[0];
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_,
                "Setting up ROI :" << region.start[0] << ", " << region.start[1] << ", " << region.end[0] << ", " << region.end[1]);
            if (MTJPEG_STATUS_SUCCESS !=
                mtjpegDecodeParamsSetROI(mtjpeg_params, region.start[1], region.start[0], roi_width, roi_height)) {
                MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "mtjpegDecodeParamsSetROI failed");
                processing_status = MTIMGCODEC_PROCESSING_STATUS_ROI_UNSUPPORTED;
                return false;
            }
        } else {
            mtjpegDecodeParamsSetROI(mtjpeg_params, 0, 0, -1, -1);
        }
#endif

        return true;
    }
};

}  // namespace

MtJpegHwDecoderPlugin::MtJpegHwDecoderPlugin(const mtimgcodecFrameworkDesc_t* framework)
    : decoder_desc_{MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC, sizeof(mtimgcodecDecoderDesc_t), NULL, this, plugin_id_, "jpeg",
          MTIMGCODEC_BACKEND_KIND_HW_GPU_ONLY, static_create, DecoderImpl::static_destroy, DecoderImpl::static_can_decode, nullptr,
          DecoderImpl::static_decode_batch, DecoderImpl::static_get_mini_batch_size}
    , framework_(framework)
{
}

bool MtJpegHwDecoderPlugin::isPlatformSupported()
{
    mtjpegHandle_t handle;
    mtjpegStatus_t status = mtjpegCreateEx(MTJPEG_BACKEND_HARDWARE, nullptr, nullptr, 0, &handle);
    if (status == MTJPEG_STATUS_SUCCESS) {
        XM_CHECK_MTJPEG(mtjpegDestroy(handle));
        return true;
    } else {
        return false;
    }
}

mtimgcodecDecoderDesc_t* MtJpegHwDecoderPlugin::getDecoderDesc()
{
    return &decoder_desc_;
}

mtimgcodecProcessingStatus_t DecoderImpl::canDecode(const mtimgcodecImageDesc_t* image, const mtimgcodecCodeStreamDesc_t* code_stream,
    const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    auto& t = per_thread_[thread_idx];
    mtimgcodecProcessingStatus_t status = MTIMGCODEC_PROCESSING_STATUS_UNKNOWN;
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "can_decode ");
        XM_CHECK_NULL(code_stream);
        XM_CHECK_NULL(params);

        mtimgcodecImageInfo_t cs_image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        code_stream->getImageInfo(code_stream->instance, &cs_image_info);
        bool is_jpeg = strcmp(cs_image_info.codec_name, "jpeg") == 0;
        if (!is_jpeg) {
            return MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
        }

        XM_CHECK_NULL(image);
        mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
        auto ret = image->getImageInfo(image->instance, &image_info);
        if (ret != MTIMGCODEC_STATUS_SUCCESS)
            return MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR;

        static const std::set<mtimgcodecChromaSubsampling_t> supported_css{MTIMGCODEC_SAMPLING_444, MTIMGCODEC_SAMPLING_422,
            MTIMGCODEC_SAMPLING_420, MTIMGCODEC_SAMPLING_440, MTIMGCODEC_SAMPLING_GRAY};
        if (supported_css.find(cs_image_info.chroma_subsampling) == supported_css.end()) {
            return MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED;
        }

        bool need_params = false;
        if (!setDecodeParams(need_params, status, t.decode_params_, image_info, params)) {
            return status;
        }

        assert(code_stream->io_stream);
        void* encoded_stream_data = nullptr;
        size_t encoded_stream_data_size = 0;
        if (code_stream->io_stream->size(code_stream->io_stream->instance, &encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
        if (code_stream->io_stream->map(code_stream->io_stream->instance, &encoded_stream_data, 0, encoded_stream_data_size) !=
            MTIMGCODEC_STATUS_SUCCESS) {
            image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
            return MTIMGCODEC_STATUS_EXECUTION_FAILED;
        }
        assert(encoded_stream_data != nullptr);
        assert(encoded_stream_data_size > 0);

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        XM_CHECK_MTJPEG(mtjpegJpegStreamParseHeader(
            handle_, static_cast<const unsigned char*>(encoded_stream_data), encoded_stream_data_size, t.mtjpeg_stream_));
#endif

        int isSupported = -1;
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        if (has_batched_ex_api_) {
            XM_CHECK_MTJPEG(mtjpegDecodeBatchedSupportedEx(handle_, t.mtjpeg_stream_, t.decode_params_, &isSupported));
        } else {
            if (need_params) {
                MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "mtjpegDecodeBatchedSupportedEx API is not supported");
                return MTIMGCODEC_PROCESSING_STATUS_FAIL;
            }
            XM_CHECK_MTJPEG(mtjpegDecodeBatchedSupported(handle_, t.mtjpeg_stream_, &isSupported));
        }
#else
        isSupported = 0;
#endif
        if (isSupported == 0) {
            status = MTIMGCODEC_PROCESSING_STATUS_SUCCESS;
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "decoding image on HW is supported");
        } else {
            status = MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED;
            MTIMGCODEC_LOG_DEBUG(framework_, plugin_id_, "decoding image on HW is NOT supported");
        }
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not check if hw mtjpeg can decode - " << e.info());
        return MTIMGCODEC_PROCESSING_STATUS_FAIL;
    }
    return status;
}

void DecoderImpl::parseOptions(const char* options)
{
    std::istringstream iss(options ? options : "");
    std::string token;
    while (std::getline(iss, token, ' ')) {
        std::string::size_type colon = token.find(':');
        std::string::size_type equal = token.find('=');
        if (colon == std::string::npos || equal == std::string::npos || colon > equal)
            continue;
        std::string module = token.substr(0, colon);
        if (module != "" && module != "mtjpeg_hw_decoder")
            continue;
        std::string option = token.substr(colon + 1, equal - colon - 1);
        std::string value_str = token.substr(equal + 1);

        std::istringstream value(value_str);
        if (option == "preallocate_width_hint") {
            value >> preallocate_width_;
        } else if (option == "preallocate_height_hint") {
            value >> preallocate_height_;
        } else if (option == "preallocate_batch_size") {
            value >> preallocate_batch_size_;
        }
    }
}

DecoderImpl::DecoderImpl(
    const char* plugin_id, const mtimgcodecFrameworkDesc_t* framework, const mtimgcodecExecutionParams_t* exec_params, const char* options)
    : plugin_id_(plugin_id)
    , device_allocator_{nullptr, nullptr, nullptr}
    , pinned_allocator_{nullptr, nullptr, nullptr}
    , framework_(framework)
    , exec_params_(exec_params)
{
    parseOptions(options);
    bool use_mtjpeg_create_ex_v2 = false;
    if (mtjpegIsSymbolAvailable("mtjpegCreateExV2")) {
        if (exec_params->device_allocator && exec_params->device_allocator->device_malloc && exec_params->device_allocator->device_free) {
            device_allocator_.dev_ctx = exec_params->device_allocator->device_ctx;
            device_allocator_.dev_malloc = exec_params->device_allocator->device_malloc;
            device_allocator_.dev_free = exec_params->device_allocator->device_free;
        }

        if (exec_params->pinned_allocator && exec_params->pinned_allocator->pinned_malloc && exec_params->pinned_allocator->pinned_free) {
            pinned_allocator_.pinned_ctx = exec_params->pinned_allocator->pinned_ctx;
            pinned_allocator_.pinned_malloc = exec_params->pinned_allocator->pinned_malloc;
            pinned_allocator_.pinned_free = exec_params->pinned_allocator->pinned_free;
        }
        use_mtjpeg_create_ex_v2 =
            device_allocator_.dev_malloc && device_allocator_.dev_free && pinned_allocator_.pinned_malloc && pinned_allocator_.pinned_free;
    }

    unsigned int mtjpeg_flags = get_mtjpeg_flags("mtjpeg_cuda_decoder", options);
    if (use_mtjpeg_create_ex_v2) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
        XM_CHECK_MTJPEG(mtjpegCreateExV2(MTJPEG_BACKEND_HARDWARE, &device_allocator_, &pinned_allocator_, mtjpeg_flags, &handle_));
#endif
    } else {
        XM_CHECK_MTJPEG(mtjpegCreateEx(MTJPEG_BACKEND_HARDWARE, nullptr, nullptr, mtjpeg_flags, &handle_));
    }

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
    if (exec_params->device_allocator && (exec_params->device_allocator->device_mem_padding != 0)) {
        XM_CHECK_MTJPEG(mtjpegSetDeviceMemoryPadding(exec_params->device_allocator->device_mem_padding, handle_));
    }
    if (exec_params->pinned_allocator && (exec_params->pinned_allocator->pinned_mem_padding != 0)) {
        XM_CHECK_MTJPEG(mtjpegSetPinnedMemoryPadding(exec_params->pinned_allocator->pinned_mem_padding, handle_));
    }
#endif

    auto executor = exec_params_->executor;
    int num_threads = executor->getNumThreads(executor->instance) + 1;  // +1 for the caller thread, which can also run canDecode
    per_thread_.reserve(num_threads);
    while (static_cast<int>(per_thread_.size()) < num_threads) {
        per_thread_.emplace_back(handle_);
    }

    hw_dec_info_status_ = MTJPEG_STATUS_IMPLEMENTATION_NOT_SUPPORTED;
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
    if (mtjpeg_at_least(11, 9, 0) && mtjpegIsSymbolAvailable("mtjpegGetHardwareDecoderInfo")) {
        hw_dec_info_status_ = mtjpegGetHardwareDecoderInfo(handle_, &num_hw_engines_, &num_cores_per_hw_engine_);
        if (hw_dec_info_status_ != MTJPEG_STATUS_SUCCESS) {
            MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "mtjpegGetHardwareDecoderInfo failed with return code " << hw_dec_info_status_);
            num_hw_engines_ = 0;
            num_cores_per_hw_engine_ = 0;
        }
    } else {
        num_hw_engines_ = 1;
        num_cores_per_hw_engine_ = 5;
        hw_dec_info_status_ = MTJPEG_STATUS_SUCCESS;
    }
#else
    num_hw_engines_ = 1;
    num_cores_per_hw_engine_ = 4;
    hw_dec_info_status_ = MTJPEG_STATUS_SUCCESS;
#endif


    MTIMGCODEC_LOG_INFO(framework_, plugin_id_,
        "HW decoder available num_hw_engines=" << num_hw_engines_ << " num_cores_per_hw_engine=" << num_cores_per_hw_engine_);

    if (hw_dec_info_status_ == MTJPEG_STATUS_SUCCESS) {
        float hw_load = exec_params->num_backends == 0 ? 1.0f : 0.0f;
        for (int b = 0; b < exec_params->num_backends; b++) {
            auto &backend = exec_params->backends[b];
            if (backend.kind == MTIMGCODEC_BACKEND_KIND_HW_GPU_ONLY) {
                hw_load = backend.params.load_hint;
                break;
            }
        }
        int preferred_mini_batch = 0;
        getMiniBatchSize(&preferred_mini_batch);

        int full_batch_size = preallocate_batch_size_;
        preallocate_batch_size_ = static_cast<int>(std::round(hw_load * full_batch_size));
        if (preferred_mini_batch > 0) {
            int tail = preallocate_batch_size_ % preferred_mini_batch;
            if (tail > 0) {
                preallocate_batch_size_ = preallocate_batch_size_ + preferred_mini_batch - tail;
            }
        }
        MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "adjust preallocate_batch_size " << full_batch_size << " to " << preallocate_batch_size_);
    } else {
        MTIMGCODEC_LOG_INFO(framework_, plugin_id_, "adjust preallocate_batch_size " << preallocate_batch_size_ << " to 0");
        preallocate_batch_size_ = 0;
    }

    XM_CHECK_MTJPEG(mtjpegJpegStateCreate(handle_, &state_));
    XM_CHECK_CUDA(musaEventCreate(&event_));

    has_batched_ex_api_ = mtjpegIsSymbolAvailable("mtjpegDecodeBatchedEx")
        && mtjpegIsSymbolAvailable("mtjpegDecodeBatchedSupportedEx");

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
    // call mtjpegDecodeBatchedPreAllocate to use memory pool for HW decoder even if hint is 0
    // due to considerable performance benefit - >20% for 8GPU training
    if (hw_dec_info_status_ == MTJPEG_STATUS_SUCCESS && mtjpegIsSymbolAvailable("mtjpegDecodeBatchedPreAllocate")) {
        if (preallocate_width_ < 1)
            preallocate_width_ = 1;
        if (preallocate_height_ < 1)
            preallocate_height_ = 1;
        mtjpegChromaSubsampling_t subsampling = MTJPEG_CSS_444;
        mtjpegOutputFormat_t format = MTJPEG_OUTPUT_RGBI;
        std::stringstream ss;
        ss << "mtjpegDecodeBatchedPreAllocate batch_size=" << preallocate_batch_size_ << " width=" << preallocate_width_
           << " height=" << preallocate_height_;
        auto msg = ss.str();
        MTIMGCODEC_LOG_INFO(framework_, plugin_id_, msg);
        nvtx3::scoped_range marker{msg};
        XM_CHECK_MTJPEG(mtjpegDecodeBatchedPreAllocate(handle_, state_, preallocate_batch_size_,
            preallocate_width_, preallocate_height_, subsampling, format));
    }
#endif
}

mtimgcodecStatus_t MtJpegHwDecoderPlugin::create(
    mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_create");
        XM_CHECK_NULL(decoder);
        XM_CHECK_NULL(exec_params);
        if (exec_params->device_id == MTIMGCODEC_DEVICE_CPU_ONLY)
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;

        *decoder = reinterpret_cast<mtimgcodecDecoder_t>(new DecoderImpl(plugin_id_, framework_, exec_params, options));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not create mtjpeg decoder:" << e.info());
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t MtJpegHwDecoderPlugin::static_create(
    void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options)
{
    if (!instance) {
        return MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER;
    }

    MtJpegHwDecoderPlugin* handle = reinterpret_cast<MtJpegHwDecoderPlugin*>(instance);
    return handle->create(decoder, exec_params, options);
}

DecoderImpl::~DecoderImpl()
{
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_destroy");
        for (auto& mtjpeg_param : batched_mtjpeg_params_)
            XM_MTJPEG_LOG_DESTROY(mtjpegDecodeParamsDestroy(mtjpeg_param));
        if (event_)
            XM_CUDA_LOG_DESTROY(musaEventDestroy(event_));
        if (state_)
            XM_MTJPEG_LOG_DESTROY(mtjpegJpegStateDestroy(state_));

        if (handle_)
            XM_MTJPEG_LOG_DESTROY(mtjpegDestroy(handle_));
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not properly destroy mtjpeg decoder - " << e.info());
    }
}

mtimgcodecStatus_t DecoderImpl::static_destroy(mtimgcodecDecoder_t decoder)
{
    try {
        XM_CHECK_NULL(decoder);
        DecoderImpl* handle = reinterpret_cast<DecoderImpl*>(decoder);
        delete handle;
    } catch (const MtJpegException& e) {
        return e.mtimgcodecStatus();
    }
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t DecoderImpl::getMiniBatchSize(int* batch_size)
{
    *batch_size = num_hw_engines_ * num_cores_per_hw_engine_;
    return MTIMGCODEC_STATUS_SUCCESS;
}

mtimgcodecStatus_t DecoderImpl::decodeBatch(const mtimgcodecImageDesc_t** images, const mtimgcodecCodeStreamDesc_t** code_streams,
    int batch_size, const mtimgcodecDecodeParams_t* params, int thread_idx)
{
    if (thread_idx != 0) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Logic error: Implementation not multithreaded");
        return MTIMGCODEC_STATUS_INTERNAL_ERROR;
    }
    try {
        MTIMGCODEC_LOG_TRACE(framework_, plugin_id_, "mtjpeg_hw_decode_batch, " << batch_size << " samples");
        XM_CHECK_NULL(code_streams);
        XM_CHECK_NULL(images)
        XM_CHECK_NULL(params)
        if (batch_size < 1) {
            MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Batch size lower than 1");
            return MTIMGCODEC_STATUS_INVALID_PARAMETER;
        }

        batched_bitstreams_.clear();
        batched_bitstreams_size_.clear();
        batched_output_.clear();
        sample_idxs_.clear();
        size_t pinned_buffer_sz = 0;

        mtjpegOutputFormat_t mtjpeg_format = MTJPEG_OUTPUT_UNCHANGED;
        bool need_params = false;

        batched_mtjpeg_params_.reserve(batch_size);
        while (static_cast<int>(batched_mtjpeg_params_.size()) < batch_size) {
            batched_mtjpeg_params_.emplace_back();
            mtjpegDecodeParamsCreate(handle_, &batched_mtjpeg_params_.back());
        }

        // bool pageable = false;
        musaStream_t stream;
        for (int sample_idx = 0, i = 0; sample_idx < batch_size; sample_idx++) {
            auto* image = images[sample_idx];
            XM_CHECK_NULL(image);

            mtimgcodecImageInfo_t image_info{MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, sizeof(mtimgcodecImageInfo_t), 0};
            auto ret = image->getImageInfo(image->instance, &image_info);
            if (ret != MTIMGCODEC_STATUS_SUCCESS) {
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
                continue;
            }

            unsigned char* device_buffer = reinterpret_cast<unsigned char*>(image_info.buffer);

            if (sample_idx == 0) {
                mtjpeg_format = mtimgcodec_to_mtjpeg_format(image_info.sample_format);
                stream = image_info.cuda_stream;
            } else {
                if (stream != image_info.cuda_stream) {
                    throw std::logic_error("Expected the same CUDA stream for all the samples in the minibatch (" + std::to_string((uint64_t)stream) + "!=" + std::to_string((uint64_t)image_info.cuda_stream) + ")");
                }
                if (mtjpeg_format != mtimgcodec_to_mtjpeg_format(image_info.sample_format)) {
                    throw std::logic_error("Expected the same format for all the samples in the minibatch");
                }
            }

            XM_CHECK_NULL(code_streams[sample_idx]);
            const auto* code_stream = code_streams[sample_idx];
            assert(code_stream->io_stream);
            void* encoded_stream_data = nullptr;
            size_t encoded_stream_data_size = 0;
            if (code_stream->io_stream->size(code_stream->io_stream->instance, &encoded_stream_data_size) != MTIMGCODEC_STATUS_SUCCESS) {
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
                continue;
            }
            if (code_stream->io_stream->map(code_stream->io_stream->instance, &encoded_stream_data, 0, encoded_stream_data_size) !=
                MTIMGCODEC_STATUS_SUCCESS) {
                image->imageReady(image->instance, MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED);
                continue;
            }
            assert(encoded_stream_data != nullptr);
            assert(encoded_stream_data_size > 0);

            // musaPointerAttributes attributes;
            // pageable |= musaPointerGetAttributes(&attributes, encoded_stream_data) == musaErrorInvalidValue ||
            //             attributes.type == musaMemoryTypeUnregistered;

            mtimgcodecProcessingStatus_t tmp_status;
            bool need_params_tmp = false;
            if (!setDecodeParams(need_params_tmp, tmp_status, batched_mtjpeg_params_[i], image_info, params)) {
                image->imageReady(image->instance, tmp_status);
                continue;
            }
            need_params |= need_params_tmp;

            // get output image
            mtjpegImage_t mtjpeg_image;
            unsigned char* ptr = device_buffer;
            for (uint32_t c = 0; c < image_info.num_planes; ++c) {
                mtjpeg_image.channel[c] = ptr;
                mtjpeg_image.pitch[c] = image_info.plane_info[c].row_stride;
                ptr += mtjpeg_image.pitch[c] * image_info.plane_info[c].height;
            }

            batched_bitstreams_.push_back(static_cast<const unsigned char*>(encoded_stream_data));
            batched_bitstreams_size_.push_back(encoded_stream_data_size);
            batched_output_.push_back(mtjpeg_image);
            sample_idxs_.push_back(sample_idx);
            pinned_buffer_sz += encoded_stream_data_size;
            i++;
        }
        if (batched_bitstreams_.size() > 0) {
            // Synchronize with previous iteration
            XM_CHECK_CUDA(musaEventSynchronize(event_));
            XM_CHECK_MTJPEG(mtjpegDecodeBatchedInitialize(handle_, state_, batched_bitstreams_.size(), 1, mtjpeg_format));

            if (has_batched_ex_api_) {
#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
                nvtx3::scoped_range marker{"mtjpegDecodeBatchedEx"};
                XM_CHECK_MTJPEG(mtjpegDecodeBatchedEx(handle_, state_, batched_bitstreams_.data(), batched_bitstreams_size_.data(),
                    batched_output_.data(), batched_mtjpeg_params_.data(), stream));
#endif
            } else {
                if (need_params)
                    throw std::logic_error("Unexpected error");
                nvtx3::scoped_range marker{"mtjpegDecodeBatched"};
                XM_CHECK_MTJPEG(mtjpegDecodeBatched(
                    handle_, state_, batched_bitstreams_.data(), batched_bitstreams_size_.data(), batched_output_.data(), stream));
            }
            XM_CHECK_CUDA(musaEventRecord(event_, stream));
        }
        for (int sample_idx : sample_idxs_)
            images[sample_idx]->imageReady(images[sample_idx]->instance, MTIMGCODEC_PROCESSING_STATUS_SUCCESS);
        return MTIMGCODEC_STATUS_SUCCESS;
    } catch (const MtJpegException& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not decode jpeg batch - " << e.info());
        for (int sample_idx = 0; sample_idx < batch_size; sample_idx++)
            images[sample_idx]->imageReady(images[sample_idx]->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        return e.mtimgcodecStatus();
    } catch (const std::exception& e) {
        MTIMGCODEC_LOG_ERROR(framework_, plugin_id_, "Could not decode jpeg batch - " << e.what());
        for (int sample_idx = 0; sample_idx < batch_size; sample_idx++)
            images[sample_idx]->imageReady(images[sample_idx]->instance, MTIMGCODEC_PROCESSING_STATUS_FAIL);
        return MTIMGCODEC_STATUS_INTERNAL_ERROR;
    }
}

} // namespace mtjpeg
