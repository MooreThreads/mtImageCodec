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

#include <mtimgcodec.h>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "code_stream.h"
#include "codec_registry.h"
#include "imgproc/exception.h"
#include "file_ext_codec.h"
#include "icodec.h"
#include "iimage_decoder.h"
#include "iimage_encoder.h"
#include "image.h"
#include "image_generic_decoder.h"
#include "image_generic_encoder.h"
#include "log.h"
#include "mtimgcodec_director.h"
#include "mtimgcodec_type_utils.h"
#include "plugin_framework.h"
#include "processing_results.h"

namespace fs = std::filesystem;

using namespace mtimgcodec;

__inline__ mtimgcodecStatus_t getCAPICode(Status status)
{
    mtimgcodecStatus_t code = MTIMGCODEC_STATUS_SUCCESS;
    switch (status) {
    case STATUS_OK:
        code = MTIMGCODEC_STATUS_SUCCESS;
        break;
    case NOT_VALID_FORMAT_STATUS:
    case PARSE_STATUS:
    case BAD_FORMAT_STATUS:
        code = MTIMGCODEC_STATUS_BAD_CODESTREAM;
        break;
    case UNSUPPORTED_FORMAT_STATUS:
        code = MTIMGCODEC_STATUS_CODESTREAM_UNSUPPORTED;
        break;
    case CUDA_CALL_ERROR:
        code = MTIMGCODEC_STATUS_EXECUTION_FAILED;
        break;
    case ALLOCATION_ERROR:
        code = MTIMGCODEC_STATUS_ALLOCATOR_FAILURE;
        break;
    case INTERNAL_ERROR:
        code = MTIMGCODEC_STATUS_INTERNAL_ERROR;
        break;
    case INVALID_PARAMETER:
        code = MTIMGCODEC_STATUS_INVALID_PARAMETER;
        break;
    default:
        code = MTIMGCODEC_STATUS_INTERNAL_ERROR;
        break;
    }
    return code;
}

#ifndef NDEBUG
    #define VERBOSE_ERRORS
#endif

#define MTIMGCODECAPI_TRY try

#ifndef VERBOSE_ERRORS
    #define MTIMGCODECAPI_CATCH(a)                                                   \
        catch (const Exception& e)                                                   \
        {                                                                            \
            a = getCAPICode(e.status());                                             \
        }                                                                            \
        catch (const std::exception& e)                                              \
        {                                                                            \
            MTIMGCODEC_LOG_ERROR(Logger::get_default(), e.what());                   \
            a = MTIMGCODEC_STATUS_INTERNAL_ERROR;                                    \
        }                                                                            \
        catch (...)                                                                  \
        {                                                                            \
            MTIMGCODEC_LOG_ERROR(Logger::get_default(), "Unknown MTIMGCODEC error"); \
            a = MTIMGCODEC_STATUS_INTERNAL_ERROR;                                    \
        }
#else
    #define MTIMGCODECAPI_CATCH(a)                                                                                                  \
        catch (const Exception& e)                                                                                                  \
        {                                                                                                                           \
            MTIMGCODEC_LOG_ERROR(Logger::get_default(),                                                                             \
                "Error status: " << e.status() << " Where: " << e.where() << " Message: " << e.message() << " What: " << e.what()); \
            a = getCAPICode(e.status());                                                                                            \
        }                                                                                                                           \
        catch (const std::exception& e)                                                                                             \
        {                                                                                                                           \
            MTIMGCODEC_LOG_ERROR(Logger::get_default(), e.what());                                                                  \
            a = MTIMGCODEC_STATUS_INTERNAL_ERROR;                                                                                   \
        }                                                                                                                           \
        catch (...)                                                                                                                 \
        {                                                                                                                           \
            MTIMGCODEC_LOG_ERROR(Logger::get_default(), "Unknown MTIMGCODEC error");                                                \
            a = MTIMGCODEC_STATUS_INTERNAL_ERROR;                                                                                   \
        }
#endif

#define CHECK_STRUCT_TYPE(obj_ptr, enum_type)                                                                                              \
    if (obj_ptr->struct_type != enum_type) {                                                                                               \
        throw Exception(                                                                                                                   \
            INTERNAL_ERROR, "Expected an object of type " + std::string(#enum_type) + "(" + std::to_string(static_cast<int>(enum_type)) +  \
                                "), but got an object of type " + std::to_string(obj_ptr->struct_type) +                                   \
                                ". The application was probably built against an mtImageCodec version that is not compatible with the "    \
                                "one currently installed (" +                                                                              \
                                std::to_string(MTIMGCODEC_VER_MAJOR) + "." + std::to_string(MTIMGCODEC_VER_MINOR) + "." +                  \
                                std::to_string(MTIMGCODEC_VER_PATCH) +                                                                     \
                                "). Please downgrade or upgrade your mtimagecodec version to match the one required by the application."); \
    }

#define CHECK_STRUCT_SIZE(obj_ptr, type)                                                                                                   \
    if (obj_ptr->struct_size != sizeof(type)) {                                                                                            \
        throw Exception(                                                                                                                   \
            INTERNAL_ERROR, "obj_ptr->struct_size(" + std::to_string(obj_ptr->struct_size) + ") != sizeof(" + std::string(#type) + ") (" + \
                                std::to_string(sizeof(type)) +                                                                             \
                                ". The application was probably built against an mtImageCodec version that is not compatible with the "    \
                                "one currently installed (" +                                                                              \
                                std::to_string(MTIMGCODEC_VER_MAJOR) + "." + std::to_string(MTIMGCODEC_VER_MINOR) + "." +                  \
                                std::to_string(MTIMGCODEC_VER_PATCH) +                                                                     \
                                "). Please downgrade or upgrade your mtimagecodec version to match the one required by the application."); \
    }

#define CHECK_STRUCT(obj_ptr, enum_type, type) \
    CHECK_STRUCT_TYPE(obj_ptr, enum_type); \
    CHECK_STRUCT_SIZE(obj_ptr, type);

#define CHECK_NULL_AND_STRUCT(obj_ptr, enum_type, type) \
    CHECK_NULL(obj_ptr);                   \
    CHECK_STRUCT(obj_ptr, enum_type, type);

struct mtimgcodecInstance
{
    mtimgcodecInstance(const mtimgcodecInstanceCreateInfo_t* create_info)
        : director_(create_info)
    {
    }
    MtImgCodecDirector director_;
};

struct mtimgcodecFuture
{
    ProcessingResultsPromise::FutureImpl handle_;
};

struct mtimgcodecDecoder
{
    mtimgcodecInstance_t instance_;
    std::unique_ptr<ImageGenericDecoder> image_decoder_;
};

struct mtimgcodecEncoder
{
    mtimgcodecInstance_t instance_;
    std::unique_ptr<ImageGenericEncoder> image_encoder_;
};

struct mtimgcodecDebugMessenger
{
    mtimgcodecInstance_t instance_;
    mtimgcodecDebugMessenger(const mtimgcodecDebugMessengerDesc_t* desc)
        : debug_messenger_(desc)
    {
    }
    DebugMessenger debug_messenger_;
};

struct mtimgcodecExtension
{
    mtimgcodecInstance_t mtimgcodec_instance_;
    mtimgcodecExtension_t extension_ext_handle_;
};

struct mtimgcodecCodeStream
{
    mtimgcodecInstance_t mtimgcodec_instance_;
    std::unique_ptr<CodeStream> code_stream_;
};

struct mtimgcodecImage
{
    mtimgcodecInstance_t mtimgcodec_instance_;
    Image image_;
};

mtimgcodecStatus_t mtimgcodecGetProperties(mtimgcodecProperties_t* properties)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(properties);
            if (properties->struct_type != MTIMGCODEC_STRUCTURE_TYPE_PROPERTIES) {
                return MTIMGCODEC_STATUS_INVALID_PARAMETER;
            }
            properties->version = MTIMGCODEC_VER;
            properties->ext_api_version = MTIMGCODEC_EXT_API_VER;
            properties->cudart_version = MUSART_VERSION;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecInstanceCreate(mtimgcodecInstance_t* instance, const mtimgcodecInstanceCreateInfo_t* create_info)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    mtimgcodecInstance_t mtimgcodec = nullptr;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL_AND_STRUCT(create_info, MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, mtimgcodecInstanceCreateInfo_t);
            mtimgcodec = new mtimgcodecInstance(create_info);
            *instance = mtimgcodec;
        }
    MTIMGCODECAPI_CATCH(ret)

    if (ret != MTIMGCODEC_STATUS_SUCCESS) {
        if (mtimgcodec) {
            delete mtimgcodec;
        }
    }

    return ret;
}

mtimgcodecStatus_t mtimgcodecInstanceDestroy(mtimgcodecInstance_t instance)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            delete instance;
        }
    MTIMGCODECAPI_CATCH(ret)

    return ret;
}

mtimgcodecStatus_t mtimgcodecExtensionCreate(
    mtimgcodecInstance_t instance, mtimgcodecExtension_t* extension, mtimgcodecExtensionDesc_t* extension_desc)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(extension);
            CHECK_NULL_AND_STRUCT(extension_desc, MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC, mtimgcodecExtensionDesc_t);
            mtimgcodecExtension_t extension_ext_handle;
            ret = instance->director_.plugin_framework_.registerExtension(&extension_ext_handle, extension_desc);
            if (ret == MTIMGCODEC_STATUS_SUCCESS) {
                *extension = new mtimgcodecExtension();
                (*extension)->mtimgcodec_instance_ = instance;
                (*extension)->extension_ext_handle_ = extension_ext_handle;
            }
        }
    MTIMGCODECAPI_CATCH(ret)

    return ret;
}

mtimgcodecStatus_t mtimgcodecExtensionDestroy(mtimgcodecExtension_t extension)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(extension);
            ret = extension->mtimgcodec_instance_->director_.plugin_framework_.unregisterExtension(extension->extension_ext_handle_);
            delete extension;
        }
    MTIMGCODECAPI_CATCH(ret)

    return ret;
}



static mtimgcodecStatus_t mtimgcodecStreamCreate(mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(code_stream);
            *code_stream = new mtimgcodecCodeStream();
            (*code_stream)->code_stream_ = instance->director_.createCodeStream();
            (*code_stream)->mtimgcodec_instance_ = instance;
   
        }
    MTIMGCODECAPI_CATCH(ret)

    if (ret != MTIMGCODEC_STATUS_SUCCESS) {
        if (*code_stream) {
            delete *code_stream;
        }
    }
    return ret;
}

mtimgcodecStatus_t mtimgcodecCodeStreamCreateFromFile(mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, const char* file_name)
{
    mtimgcodecStatus_t ret = mtimgcodecStreamCreate(instance, code_stream);

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(code_stream);
            CHECK_NULL(file_name);
            if (ret == MTIMGCODEC_STATUS_SUCCESS) {
                (*code_stream)->code_stream_->parseFromFile(std::string(file_name));
            }
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecCodeStreamCreateFromHostMem(
    mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, const unsigned char* data, size_t size)
{
    mtimgcodecStatus_t ret = mtimgcodecStreamCreate(instance, code_stream);

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(code_stream);
            CHECK_NULL(data);
            if (ret == MTIMGCODEC_STATUS_SUCCESS) {
                (*code_stream)->code_stream_->parseFromMem(data, size);
            }
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecCodeStreamCreateToFile(
    mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, const char* file_name, const mtimgcodecImageInfo_t* image_info)
{
    mtimgcodecStatus_t ret = mtimgcodecStreamCreate(instance, code_stream);
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(code_stream);
            CHECK_NULL(file_name);
            CHECK_NULL_AND_STRUCT(image_info, MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, mtimgcodecImageInfo_t);
            if (ret == MTIMGCODEC_STATUS_SUCCESS) {
                (*code_stream)->code_stream_->setOutputToFile(file_name);
                (*code_stream)->code_stream_->setImageInfo(image_info);
            }
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecCodeStreamCreateToHostMem(mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, void* ctx,
    mtimgcodecResizeBufferFunc_t get_buffer_func, const mtimgcodecImageInfo_t* image_info)
{
    mtimgcodecStatus_t ret = mtimgcodecStreamCreate(instance, code_stream);
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(code_stream);
            CHECK_NULL(get_buffer_func);
            CHECK_NULL_AND_STRUCT(image_info, MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, mtimgcodecImageInfo_t);

            if (ret == MTIMGCODEC_STATUS_SUCCESS) {
                (*code_stream)->code_stream_->setOutputToHostMem(ctx, get_buffer_func);
                (*code_stream)->code_stream_->setImageInfo(image_info);
            }
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecCodeStreamDestroy(mtimgcodecCodeStream_t code_stream)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(code_stream);
            delete code_stream;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecCodeStreamGetImageInfo(mtimgcodecCodeStream_t code_stream, mtimgcodecImageInfo_t* image_info)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(code_stream);
            CHECK_NULL_AND_STRUCT(image_info, MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, mtimgcodecImageInfo_t);
            return code_stream->code_stream_->getImageInfo(image_info);
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

namespace v0_3_0_api {

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    const void* struct_next;
    void* instance;
    mtimgcodecStatus_t (*launch)(void* instance, int device_id, int sample_idx, void* task_context,
        void (*task)(int thread_id, int sample_idx, void* task_context));
    int (*getNumThreads)(void* instance);
} mtimgcodecExecutorDesc_t;

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    void* struct_next;
    mtimgcodecDeviceAllocator_t* device_allocator;
    mtimgcodecPinnedAllocator_t* pinned_allocator;
    int max_num_cpu_threads;
    mtimgcodecExecutorDesc_t* executor;
    int device_id;
    int pre_init;
    int num_backends;
    const mtimgcodecBackend_t* backends;
} mtimgcodecExecutionParams_t;

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    void* struct_next;
    float load_hint;
} mtimgcodecBackendParams_t;

typedef struct
{
    mtimgcodecStructureType_t struct_type;
    size_t struct_size;
    void* struct_next;
    mtimgcodecBackendKind_t kind;
    mtimgcodecBackendParams_t params;
} mtimgcodecBackend_t;

} // namespace v0_3_0_api

// This is a patch to maintain backward compatibility with versions <0.4.0:
// - If an old executor API was given, reinterpret all the parameters.
inline void updateExecutionParams(mtimgcodecExecutionParams_t* out_exec_params, const mtimgcodecExecutionParams_t* in_exec_params, std::vector<mtimgcodecBackend_t>& backends_buf)
{
    if (in_exec_params->executor && in_exec_params->executor->struct_size == sizeof(v0_3_0_api::mtimgcodecExecutorDesc_t)) {
        MTIMGCODEC_LOG_WARNING(Logger::get_default(), "Incompatible executor instance, will use the default executor instead");
        // Also, assume reinterpret the whole thing to the new struct
        const v0_3_0_api::mtimgcodecExecutionParams_t* in_exec_params_v0_3_0 =
            reinterpret_cast<const v0_3_0_api::mtimgcodecExecutionParams_t*>(in_exec_params);
        out_exec_params->struct_type = in_exec_params_v0_3_0->struct_type;
        out_exec_params->struct_size = sizeof(mtimgcodecExecutionParams_t);
        out_exec_params->struct_next = in_exec_params_v0_3_0->struct_next;
        out_exec_params->device_allocator = in_exec_params_v0_3_0->device_allocator;
        out_exec_params->pinned_allocator = in_exec_params_v0_3_0->pinned_allocator;
        out_exec_params->max_num_cpu_threads = in_exec_params_v0_3_0->max_num_cpu_threads;
        out_exec_params->executor = nullptr; // dropping the executor, as it is not compatible
        out_exec_params->device_id = in_exec_params_v0_3_0->device_id;
        out_exec_params->pre_init = in_exec_params_v0_3_0->pre_init;
        out_exec_params->skip_pre_sync = 0; // not present in the old API
        out_exec_params->num_backends = in_exec_params_v0_3_0->num_backends;
        backends_buf.resize(out_exec_params->num_backends);
        for (int b = 0; b < in_exec_params_v0_3_0->num_backends; b++) {
            const auto& in_backend = in_exec_params_v0_3_0->backends[b];
            backends_buf[b] =
                mtimgcodecBackend_t{in_backend.struct_type, sizeof(mtimgcodecBackend_t), in_backend.struct_next, in_backend.kind,
                    mtimgcodecBackendParams_t{in_backend.params.struct_type, sizeof(mtimgcodecBackendParams_t),
                        in_backend.params.struct_next, in_backend.params.load_hint, MTIMGCODEC_LOAD_HINT_POLICY_FIXED}};
        }
        out_exec_params->backends = backends_buf.data();
    } else {
        *out_exec_params = *in_exec_params;
    }
}

inline void checkExecutionParams(const mtimgcodecExecutionParams_t* exec_params) {
    CHECK_NULL_AND_STRUCT(exec_params, MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, mtimgcodecExecutionParams_t);
    if (exec_params->device_allocator) {
        CHECK_STRUCT(exec_params->device_allocator, MTIMGCODEC_STRUCTURE_TYPE_DEVICE_ALLOCATOR, mtimgcodecDeviceAllocator_t);
    }
    if (exec_params->pinned_allocator) {
        CHECK_STRUCT(exec_params->pinned_allocator, MTIMGCODEC_STRUCTURE_TYPE_PINNED_ALLOCATOR, mtimgcodecPinnedAllocator_t);
    }
    if (exec_params->executor) {
        CHECK_STRUCT(exec_params->executor, MTIMGCODEC_STRUCTURE_TYPE_EXECUTOR_DESC, mtimgcodecExecutorDesc_t);
    }

    if (exec_params->num_backends > 0) {
        for (int b = 0; b < exec_params->num_backends; b++) {
            const auto* backend = exec_params->backends + b;
            const auto* params = &backend->params;
            CHECK_STRUCT(backend, MTIMGCODEC_STRUCTURE_TYPE_BACKEND, mtimgcodecBackend_t);
            CHECK_STRUCT(params, MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS, mtimgcodecBackendParams_t);
        }
    }
}

MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDecoderCreate(
    mtimgcodecInstance_t instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* in_exec_params, const char* options)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(decoder);
            CHECK_NULL(in_exec_params);

            mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
            std::vector<mtimgcodecBackend_t> backends_buf;
            updateExecutionParams(&exec_params, in_exec_params, backends_buf);  // this is a backward compatibility fix for <v0.4.0

            checkExecutionParams(&exec_params);

            std::unique_ptr<ImageGenericDecoder> image_decoder =
                instance->director_.createGenericDecoder(&exec_params, options);
            *decoder = new mtimgcodecDecoder();
            (*decoder)->image_decoder_ = std::move(image_decoder);
            (*decoder)->instance_ = instance;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecDecoderDestroy(mtimgcodecDecoder_t decoder)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(decoder);
            delete decoder;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDecoderCanDecode(mtimgcodecDecoder_t decoder, const mtimgcodecCodeStream_t* streams,
    const mtimgcodecImage_t* images, int batch_size, const mtimgcodecDecodeParams_t* params, mtimgcodecProcessingStatus_t* processing_status,
    int force_format)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(decoder);
            CHECK_NULL(streams);
            CHECK_NULL(images);
            CHECK_NULL_AND_STRUCT(params, MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, mtimgcodecDecodeParams_t);

            if (batch_size <= 0)
                return MTIMGCODEC_STATUS_INVALID_PARAMETER;

            std::vector<mtimgcodec::ICodeStream*> internal_code_streams;
            std::vector<mtimgcodec::IImage*> internal_images;

            for (int i = 0; i < batch_size; ++i) {
                internal_code_streams.push_back(streams[i]->code_stream_.get());
                internal_images.push_back(&images[i]->image_);
            }

            decoder->image_decoder_->canDecode(internal_code_streams, internal_images, params, processing_status, force_format);
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecDecoderDecode(mtimgcodecDecoder_t decoder, const mtimgcodecCodeStream_t* streams, const mtimgcodecImage_t* images,
    int batch_size, const mtimgcodecDecodeParams_t* params, mtimgcodecFuture_t* future)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(decoder);
            CHECK_NULL(streams);
            CHECK_NULL(images);
            CHECK_NULL_AND_STRUCT(params, MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS, mtimgcodecDecodeParams_t);
            CHECK_NULL(future);

            if (batch_size <= 0)
                return MTIMGCODEC_STATUS_INVALID_PARAMETER;

            std::vector<mtimgcodec::ICodeStream*> internal_code_streams;
            std::vector<mtimgcodec::IImage*> internal_images;

            for (int i = 0; i < batch_size; ++i) {
                internal_code_streams.push_back(streams[i]->code_stream_.get());
                internal_images.push_back(&images[i]->image_);
            }
            *future = new mtimgcodecFuture();

            (*future)->handle_ = std::move(decoder->image_decoder_->decode(internal_code_streams, internal_images, params));
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecImageCreate(mtimgcodecInstance_t instance, mtimgcodecImage_t* image, const mtimgcodecImageInfo_t* image_info)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(image);
            CHECK_NULL(instance);
            CHECK_NULL_AND_STRUCT(image_info, MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, mtimgcodecImageInfo_t)
            CHECK_NULL(image_info->buffer);
            if (image_info->buffer_kind == MTIMGCODEC_IMAGE_BUFFER_KIND_UNKNOWN ||
                image_info->buffer_kind == MTIMGCODEC_IMAGE_BUFFER_KIND_UNSUPPORTED) {
                MTIMGCODEC_LOG_ERROR(Logger::get_default(), "Unknown or unsupported buffer kind");
                return MTIMGCODEC_STATUS_INVALID_PARAMETER;
            }

            *image = new mtimgcodecImage();
            (*image)->image_.setImageInfo(image_info);
            (*image)->mtimgcodec_instance_ = instance;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecImageDestroy(mtimgcodecImage_t image)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(image)
            delete image;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecImageGetImageInfo(mtimgcodecImage_t image, mtimgcodecImageInfo_t* image_info)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(image);
            CHECK_NULL_AND_STRUCT(image_info, MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO, mtimgcodecImageInfo_t)
            image->image_.getImageInfo(image_info);
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecEncoderCreate(mtimgcodecInstance_t instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* in_exec_params, const char* options)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(encoder);
            CHECK_NULL(in_exec_params);

            mtimgcodecExecutionParams_t exec_params{MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS, sizeof(mtimgcodecExecutionParams_t), 0};
            std::vector<mtimgcodecBackend_t> backends_buf;
            updateExecutionParams(&exec_params, in_exec_params, backends_buf);  // this is a backward compatibility fix for <v0.4.0

            checkExecutionParams(&exec_params);
            std::unique_ptr<ImageGenericEncoder> image_encoder =
                instance->director_.createGenericEncoder(&exec_params, options);
            *encoder = new mtimgcodecEncoder();
            (*encoder)->image_encoder_ = std::move(image_encoder);
            (*encoder)->instance_ = instance;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecEncoderDestroy(mtimgcodecEncoder_t encoder)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(encoder)
            delete encoder;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecEncoderCanEncode(mtimgcodecEncoder_t encoder, const mtimgcodecImage_t* images,
    const mtimgcodecCodeStream_t* streams, int batch_size, const mtimgcodecEncodeParams_t* params,
    mtimgcodecProcessingStatus_t* processing_status, int force_format)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(encoder);
            CHECK_NULL(streams);
            CHECK_NULL(images);
            CHECK_NULL_AND_STRUCT(params, MTIMGCODEC_STRUCTURE_TYPE_ENCODE_PARAMS, mtimgcodecEncodeParams_t)

            std::vector<mtimgcodec::ICodeStream*> internal_code_streams;
            std::vector<mtimgcodec::IImage*> internal_images;

            for (int i = 0; i < batch_size; ++i) {
                internal_code_streams.push_back(streams[i]->code_stream_.get());
                internal_images.push_back(&images[i]->image_);
            }

            encoder->image_encoder_->canEncode(internal_images, internal_code_streams, params, processing_status, force_format);
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecEncoderEncode(mtimgcodecEncoder_t encoder, const mtimgcodecImage_t* images, const mtimgcodecCodeStream_t* streams,
    int batch_size, const mtimgcodecEncodeParams_t* params, mtimgcodecFuture_t* future)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;

    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(encoder);
            CHECK_NULL(streams);
            CHECK_NULL(images);
            CHECK_NULL_AND_STRUCT(params, MTIMGCODEC_STRUCTURE_TYPE_ENCODE_PARAMS, mtimgcodecEncodeParams_t)
            CHECK_NULL(future);

            std::vector<mtimgcodec::ICodeStream*> internal_code_streams;
            std::vector<mtimgcodec::IImage*> internal_images;

            for (int i = 0; i < batch_size; ++i) {
                internal_code_streams.push_back(streams[i]->code_stream_.get());
                internal_images.push_back(&images[i]->image_);
            }

            *future = new mtimgcodecFuture();

            (*future)->handle_ = std::move(encoder->image_encoder_->encode(internal_images, internal_code_streams, params));
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecDebugMessengerCreate(
    mtimgcodecInstance_t instance, mtimgcodecDebugMessenger_t* dbgMessenger, const mtimgcodecDebugMessengerDesc_t* messengerDesc)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(instance);
            CHECK_NULL(messengerDesc);
            CHECK_NULL_AND_STRUCT(messengerDesc, MTIMGCODEC_STRUCTURE_TYPE_DEBUG_MESSENGER_DESC, mtimgcodecDebugMessengerDesc_t);
            *dbgMessenger = new mtimgcodecDebugMessenger(messengerDesc);
            (*dbgMessenger)->instance_ = instance;
            instance->director_.registerDebugMessenger(&(*dbgMessenger)->debug_messenger_);
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecDebugMessengerDestroy(mtimgcodecDebugMessenger_t dbgMessenger)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(dbgMessenger);
            dbgMessenger->instance_->director_.unregisterDebugMessenger(&dbgMessenger->debug_messenger_);
            delete dbgMessenger;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecFutureWaitForAll(mtimgcodecFuture_t future)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(future)
            future->handle_.wait();
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecFutureDestroy(mtimgcodecFuture_t future)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(future)
            delete future;
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}

mtimgcodecStatus_t mtimgcodecFutureGetProcessingStatus(mtimgcodecFuture_t future, mtimgcodecProcessingStatus_t* processing_status, size_t* size)
{
    mtimgcodecStatus_t ret = MTIMGCODEC_STATUS_SUCCESS;
    MTIMGCODECAPI_TRY
        {
            CHECK_NULL(future)
            CHECK_NULL(size)
            auto results = future->handle_.get();
            *size = results.size();
            if (processing_status) {
                auto ptr = processing_status;
                for (auto r : results)
                    *ptr++ = r;
            }
        }
    MTIMGCODECAPI_CATCH(ret)
    return ret;
}
