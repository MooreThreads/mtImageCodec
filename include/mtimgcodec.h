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
 * 
 */

/** 
 * @brief The mtImageCodec library and extension API
 * 
 * @file mtimgcodec.h
 *   
 */

#ifndef MTIMGCODEC_HEADER
#define MTIMGCODEC_HEADER

#include <musa_runtime_api.h>
#include <musa_runtime_api.h>
#include <stdint.h>
#include <stdlib.h>
#include "mtimgcodec_version.h"

#ifndef MTIMGCODECAPI
    #ifdef _WIN32
        #define MTIMGCODECAPI __declspec(dllexport)
    #elif __GNUC__ >= 4
        #define MTIMGCODECAPI __attribute__((visibility("default")))
    #else
        #define MTIMGCODECAPI
    #endif
#endif

#if defined(__cplusplus)
extern "C"
{
#endif

/**
 * @brief Maximal size of codec name
 */
#define MTIMGCODEC_MAX_CODEC_NAME_SIZE 256

/**
 * @brief Defines device id as current device
 */
#define MTIMGCODEC_DEVICE_CURRENT -1

/**
 * @brief Defines device id as a CPU only 
 */
#define MTIMGCODEC_DEVICE_CPU_ONLY -99999

/**
 * @brief Maximal number of dimensions.
 */
#define MTIMGCODEC_MAX_NUM_DIM 5

/**
 * @brief Maximum number of image planes.
 */
#define MTIMGCODEC_MAX_NUM_PLANES 32

/**
 * @brief Maximum number of JPEG2000 resolutions.
 */
#define MTIMGCODEC_JPEG2K_MAXRES 33

    /**
     * @brief Opaque mtImageCodec library instance type.
     */
    struct mtimgcodecInstance;

    /**
     * @brief Handle to opaque mtImageCodec library instance type.
     */
    typedef struct mtimgcodecInstance* mtimgcodecInstance_t;

    /**
     * @brief Opaque Image type.
     */
    struct mtimgcodecImage;

    /**
     * @brief Handle to opaque Image type.
     */
    typedef struct mtimgcodecImage* mtimgcodecImage_t;

    /**
     * @brief Opaque Code Stream type.
     */
    struct mtimgcodecCodeStream;

    /**
     * @brief Handle to opaque Code Stream type.
     */
    typedef struct mtimgcodecCodeStream* mtimgcodecCodeStream_t;

    /**
     * @brief Opaque Parser type.
     */
    struct mtimgcodecParser;

    /**
     * @brief Handle to opaque Parser type.
     */
    typedef struct mtimgcodecParser* mtimgcodecParser_t;

    /**
     * @brief Opaque Encoder type.
     */
    struct mtimgcodecEncoder;

    /**
     * @brief Handle to opaque Encoder type.
     */
    typedef struct mtimgcodecEncoder* mtimgcodecEncoder_t;

    /**
     * @brief Opaque Decoder type.
     */
    struct mtimgcodecDecoder;

    /**
     * @brief Handle to opaque Decoder type.
     */
    typedef struct mtimgcodecDecoder* mtimgcodecDecoder_t;

    /**
     * @brief Opaque Debug Messenger type.
     */
    struct mtimgcodecDebugMessenger;

    /**
     * @brief Handle to opaque Debug Messenger type.
     */
    typedef struct mtimgcodecDebugMessenger* mtimgcodecDebugMessenger_t;

    /**
     * @brief Opaque Extension type.
     */
    struct mtimgcodecExtension;

    /**
     * @brief Handle to opaque Extension type.
     */
    typedef struct mtimgcodecExtension* mtimgcodecExtension_t;

    /**
     * @brief Opaque Future type.
     */
    struct mtimgcodecFuture;

    /**
     * @brief Handle to opaque Future type.
     */
    typedef struct mtimgcodecFuture* mtimgcodecFuture_t;

    /**
     * @brief Structure types supported by the mtImageCodec API.
     * 
     * Each value corresponds to a particular structure with a type member and matching  structure name.
     */
    typedef enum
    {
        MTIMGCODEC_STRUCTURE_TYPE_PROPERTIES,
        MTIMGCODEC_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        MTIMGCODEC_STRUCTURE_TYPE_DEVICE_ALLOCATOR,
        MTIMGCODEC_STRUCTURE_TYPE_PINNED_ALLOCATOR,
        MTIMGCODEC_STRUCTURE_TYPE_DECODE_PARAMS,
        MTIMGCODEC_STRUCTURE_TYPE_ENCODE_PARAMS,
        MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION,
        MTIMGCODEC_STRUCTURE_TYPE_REGION,
        MTIMGCODEC_STRUCTURE_TYPE_IMAGE_INFO,
        MTIMGCODEC_STRUCTURE_TYPE_IMAGE_PLANE_INFO,
        MTIMGCODEC_STRUCTURE_TYPE_JPEG_IMAGE_INFO,
        MTIMGCODEC_STRUCTURE_TYPE_JPEG_ENCODE_PARAMS,
        MTIMGCODEC_STRUCTURE_TYPE_TILE_GEOMETRY_INFO,
        MTIMGCODEC_STRUCTURE_TYPE_JPEG2K_ENCODE_PARAMS,
        MTIMGCODEC_STRUCTURE_TYPE_BACKEND,
        MTIMGCODEC_STRUCTURE_TYPE_IO_STREAM_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_FRAMEWORK_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_DECODER_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_ENCODER_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_PARSER_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_IMAGE_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_CODE_STREAM_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_DEBUG_MESSENGER_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_DEBUG_MESSAGE_DATA,
        MTIMGCODEC_STRUCTURE_TYPE_EXTENSION_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_EXECUTOR_DESC,
        MTIMGCODEC_STRUCTURE_TYPE_BACKEND_PARAMS,
        MTIMGCODEC_STRUCTURE_TYPE_EXECUTION_PARAMS,
        MTIMGCODEC_STRUCTURE_TYPE_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecStructureType_t;

    /**
     * @brief The mtImageCodec properties.
     * 
     * @see mtimgcodecGetProperties
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        uint32_t version;         /**< The mtImageCodec library version. */
        uint32_t ext_api_version; /**< The mtImageCodec extension API version. */
        uint32_t cudart_version;  /**< The version of CUDA Runtime with which mtImageCodec library was built. */

    } mtimgcodecProperties_t;

    /** 
     * @brief Function type for device memory resource allocation.
     *
     * @param [in] ctx Pointer to user context.
     * @param [in] ptr Pointer where to write pointer to allocated memory.
     * @param [in] size How many bytes to allocate.
     * @param [in] stream CUDA stream    
     * @returns They will return 0 in case of success, and non-zero otherwise
     */
    typedef int (*mtimgcodecDeviceMalloc_t)(void* ctx, void** ptr, size_t size, musaStream_t stream);

    /** 
     * @brief Function type for device memory deallocation.
     *
     * @param [in] ctx Pointer to user context.
     * @param [in] ptr Pointer to memory buffer to be deallocated.
     *                 If NULL, the operation must do nothing, successfully.
     * @param [in] size How many bytes was allocated (size passed during allocation).
     * @param [in] stream CUDA stream   
     * @returns They will return 0 in case of success, and non-zero otherwise
     */
    typedef int (*mtimgcodecDeviceFree_t)(void* ctx, void* ptr, size_t size, musaStream_t stream);

    /** 
     * @brief Function type for host pinned memory resource allocation.
     *
     * @param [in] ctx Pointer to user context.
     * @param [in] ptr Pointer where to write pointer to allocated memory.
     * @param [in] size How many bytes to allocate.
     * @param [in] stream CUDA stream    
     * @returns They will return 0 in case of success, and non-zero otherwise
     */
    typedef int (*mtimgcodecPinnedMalloc_t)(void* ctx, void** ptr, size_t size, musaStream_t stream);

    /** 
     * @brief Function type for host pinned memory deallocation.
     *
     * @param [in] ctx Pointer to user context.
     * @param [in] ptr Pointer to memory buffer to be deallocated.
     *                 If NULL, the operation must do nothing, successfully.
     * @param [in] size How many bytes was allocated (size passed during allocation). 
     * @param [in] stream CUDA stream   
     * @returns They will return 0 in case of success, and non-zero otherwise
     */
    typedef int (*mtimgcodecPinnedFree_t)(void* ctx, void* ptr, size_t size, musaStream_t stream);

    /**
     * @brief Device memory allocator.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        mtimgcodecDeviceMalloc_t device_malloc; /**< Allocate memory on the device. */
        mtimgcodecDeviceFree_t device_free;     /**< Frees memory on the device.*/
        void* device_ctx;                       /**< When invoking the allocators, this context will 
                                                    be pass as input to allocator functions.*/
        size_t device_mem_padding;              /**< Any device memory allocation 
                                                    would be padded to the multiple of specified number of bytes */
    } mtimgcodecDeviceAllocator_t;

    /** 
     * @brief Host pinned memory allocator. 
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        mtimgcodecPinnedMalloc_t pinned_malloc; /**< Allocate host pinned memory: memory directly 
                                                    accessible by both CPU and musa-enabled GPU. */
        mtimgcodecPinnedFree_t pinned_free;     /**< Frees host pinned memory.*/
        void* pinned_ctx;                       /**< When invoking the allocators, this context will
                                                    be pass as input to allocator functions.*/
        size_t pinned_mem_padding;              /**< Any pinned host memory allocation
                                                    would be padded to the multiple of specified number of bytes */
    } mtimgcodecPinnedAllocator_t;

    /** 
     * @brief The return status codes of the mtImageCodec API
     */
    typedef enum
    {
        MTIMGCODEC_STATUS_SUCCESS = 0,
        MTIMGCODEC_STATUS_NOT_INITIALIZED = 1,
        MTIMGCODEC_STATUS_INVALID_PARAMETER = 2,
        MTIMGCODEC_STATUS_BAD_CODESTREAM = 3,
        MTIMGCODEC_STATUS_CODESTREAM_UNSUPPORTED = 4,
        MTIMGCODEC_STATUS_ALLOCATOR_FAILURE = 5,
        MTIMGCODEC_STATUS_EXECUTION_FAILED = 6,
        MTIMGCODEC_STATUS_ARCH_MISMATCH = 7,
        MTIMGCODEC_STATUS_INTERNAL_ERROR = 8,
        MTIMGCODEC_STATUS_IMPLEMENTATION_UNSUPPORTED = 9,
        MTIMGCODEC_STATUS_MISSED_DEPENDENCIES = 10,
        MTIMGCODEC_STATUS_EXTENSION_NOT_INITIALIZED = 11,
        MTIMGCODEC_STATUS_EXTENSION_INVALID_PARAMETER = 12,
        MTIMGCODEC_STATUS_EXTENSION_BAD_CODE_STREAM = 13,
        MTIMGCODEC_STATUS_EXTENSION_CODESTREAM_UNSUPPORTED = 14,
        MTIMGCODEC_STATUS_EXTENSION_ALLOCATOR_FAILURE = 15,
        MTIMGCODEC_STATUS_EXTENSION_ARCH_MISMATCH = 16,
        MTIMGCODEC_STATUS_EXTENSION_INTERNAL_ERROR = 17,
        MTIMGCODEC_STATUS_EXTENSION_IMPLEMENTATION_NOT_SUPPORTED = 18,
        MTIMGCODEC_STATUS_EXTENSION_INCOMPLETE_BITSTREAM = 19,
        MTIMGCODEC_STATUS_EXTENSION_EXECUTION_FAILED = 20,
        MTIMGCODEC_STATUS_EXTENSION_MUSA_CALL_ERROR = 21,
        MTIMGCODEC_STATUS_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecStatus_t;

    /**
     * @brief Describes type sample of data. 
     * 
     * Meaning of bits:
     * 0 bit      -> 0 - unsigned, 1- signed
     * 1..7 bits  -> define type
     * 8..15 bits -> type bitdepth
     * 
     */
    typedef enum
    {
        MTIMGCODEC_SAMPLE_DATA_TYPE_UNKNOWN = 0,
        MTIMGCODEC_SAMPLE_DATA_TYPE_INT8 = 0x0801,
        MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8 = 0x0802,
        MTIMGCODEC_SAMPLE_DATA_TYPE_INT16 = 0x1003,
        MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16 = 0x1004,
        MTIMGCODEC_SAMPLE_DATA_TYPE_INT32 = 0x2005,
        MTIMGCODEC_SAMPLE_DATA_TYPE_UINT32 = 0x2006,
        MTIMGCODEC_SAMPLE_DATA_TYPE_INT64 = 0x4007,
        MTIMGCODEC_SAMPLE_DATA_TYPE_UINT64 = 0x4008,
        MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT16 = 0x1009,
        MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT32 = 0x200B,
        MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT64 = 0x400D,
        MTIMGCODEC_SAMPLE_DATA_TYPE_UNSUPPORTED = -1,
        MTIMGCODEC_SAMPLE_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecSampleDataType_t;

    /** 
     * @brief Chroma subsampling.
    */
    typedef enum
    {
        MTIMGCODEC_SAMPLING_NONE = 0,
        MTIMGCODEC_SAMPLING_444 = MTIMGCODEC_SAMPLING_NONE,
        MTIMGCODEC_SAMPLING_422 = 2,
        MTIMGCODEC_SAMPLING_420 = 3,
        MTIMGCODEC_SAMPLING_440 = 4,
        MTIMGCODEC_SAMPLING_411 = 5,
        MTIMGCODEC_SAMPLING_410 = 6,
        MTIMGCODEC_SAMPLING_GRAY = 7,
        MTIMGCODEC_SAMPLING_410V = 8,
        MTIMGCODEC_SAMPLING_UNSUPPORTED = -1,
        MTIMGCODEC_SAMPLING_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecChromaSubsampling_t;

    /**
     * @brief Provides information how color components are matched to channels in given order and channels are matched to planes.
     */
    typedef enum
    {
        MTIMGCODEC_SAMPLEFORMAT_UNKNOWN = 0,
        MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED = 1, //**< unchanged planar */
        MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED = 2, //**< unchanged interleaved */
        MTIMGCODEC_SAMPLEFORMAT_P_RGB = 3,       //**< planar RGB */
        MTIMGCODEC_SAMPLEFORMAT_I_RGB = 4,       //**< interleaved RGB */
        MTIMGCODEC_SAMPLEFORMAT_P_BGR = 5,       //**< planar BGR */
        MTIMGCODEC_SAMPLEFORMAT_I_BGR = 6,       //**< interleaved BGR */
        MTIMGCODEC_SAMPLEFORMAT_P_Y = 7,         //**< Y component only */
        MTIMGCODEC_SAMPLEFORMAT_P_YUV = 9,       //**< YUV planar format */
        MTIMGCODEC_SAMPLEFORMAT_UNSUPPORTED = -1,
        MTIMGCODEC_SAMPLEFORMAT_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecSampleFormat_t;

    /** 
     * @brief Defines color specification.
     */
    typedef enum
    {
        MTIMGCODEC_COLORSPEC_UNKNOWN = 0,
        MTIMGCODEC_COLORSPEC_UNCHANGED = MTIMGCODEC_COLORSPEC_UNKNOWN,
        MTIMGCODEC_COLORSPEC_SRGB = 1,
        MTIMGCODEC_COLORSPEC_GRAY = 2,
        MTIMGCODEC_COLORSPEC_SYCC = 3,
        MTIMGCODEC_COLORSPEC_CMYK = 4,
        MTIMGCODEC_COLORSPEC_YCCK = 5,
        MTIMGCODEC_COLORSPEC_UNSUPPORTED = -1,
        MTIMGCODEC_COLORSPEC_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecColorSpec_t;

    /** 
     *  @brief Defines orientation of an image.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        int rotated; /**< Rotation angle in degrees (clockwise). Only multiples of 90 are allowed. */
        int flip_x;  /**< Flip horizontal 0 or 1*/
        int flip_y;  /**< Flip vertical 0 or 1*/
    } mtimgcodecOrientation_t;

    /**
     * @brief Defines plane of an image.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        uint32_t width;                         /**< Plane width. First plane defines width of image. */
        uint32_t height;                        /**< Plane height. First plane defines height of image.*/
        size_t row_stride;                      /**< Number of bytes need to offset to next row of plane. */
        uint32_t num_channels;                  /**< Number of channels. Color components, are always first
                                                    but there can be more channels than color components.*/
        mtimgcodecSampleDataType_t sample_type; /**< Sample data type. @see  mtimgcodecSampleDataType_t */
        uint8_t precision;                      /**< Value 0 means that precision is equal to sample type bitdepth */
    } mtimgcodecImagePlaneInfo_t;

    /**
     * @brief Defines region of an image.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        int ndim;                          /**< Number of dimensions, 0 value means no region. */
        int start[MTIMGCODEC_MAX_NUM_DIM]; /**< Region start position at the particular dimension. */
        int end[MTIMGCODEC_MAX_NUM_DIM];   /**< Region end position at the particular dimension. */
    } mtimgcodecRegion_t;

    /**
     * @brief Defines buffer kind in which image data is stored.
     */
    typedef enum
    {
        MTIMGCODEC_IMAGE_BUFFER_KIND_UNKNOWN = 0,
        MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_DEVICE = 1, /**< GPU-accessible with planes in pitch-linear layout. */
        MTIMGCODEC_IMAGE_BUFFER_KIND_STRIDED_HOST = 2,   /**< Host-accessible with planes in pitch-linear layout. */
        MTIMGCODEC_IMAGE_BUFFER_KIND_UNSUPPORTED = -1,
        MTIMGCODEC_IMAGE_BUFFER_KIND_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecImageBufferKind_t;

    /**
     * @brief Defines information about an image.
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        char codec_name[MTIMGCODEC_MAX_CODEC_NAME_SIZE]; /**< Information about codec used. Only valid when used with code stream. */

        mtimgcodecColorSpec_t color_spec;                 /**< Image color specification. */
        mtimgcodecChromaSubsampling_t chroma_subsampling; /**< Image chroma subsampling. Only valid with chroma components. */
        mtimgcodecSampleFormat_t sample_format; /**< Defines how color components are matched to channels in given order and channels
                                                    are matched to planes. */
        mtimgcodecOrientation_t orientation;    /**< Image orientation. */
        mtimgcodecRegion_t region;              /**< Region of interest. */

        uint32_t num_planes;                                              /**< Number of image planes. */
        mtimgcodecImagePlaneInfo_t plane_info[MTIMGCODEC_MAX_NUM_PLANES]; /**< Array with information about image planes. */

        void* buffer;                            /**< Pointer to buffer in which image data is stored. */
        size_t buffer_size;                      /**< Size of buffer in which image data is stored. */
        mtimgcodecImageBufferKind_t buffer_kind; /**< Buffer kind in which image data is stored.*/

        musaStream_t cuda_stream; /**< CUDA stream to synchronize with */
    } mtimgcodecImageInfo_t;

    /** 
     * @brief JPEG Encoding
     *  
     * Currently parseable JPEG encodings (SOF markers)
     * https://www.w3.org/Graphics/JPEG/itu-t81.pdf
     * Table B.1 Start of Frame markers
     */
    typedef enum
    {
        MTIMGCODEC_JPEG_ENCODING_UNKNOWN = 0x0,
        MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT = 0xc0,
        MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN = 0xc1,
        MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN = 0xc2,
        MTIMGCODEC_JPEG_ENCODING_LOSSLESS_HUFFMAN = 0xc3,
        MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_SEQUENTIAL_DCT_HUFFMAN = 0xc5,
        MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_PROGRESSIVE_DCT_HUFFMAN = 0xc6,
        MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_LOSSLESS_HUFFMAN = 0xc7,
        MTIMGCODEC_JPEG_ENCODING_RESERVED_FOR_JPEG_EXTENSIONS = 0xc8,
        MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_ARITHMETIC = 0xc9,
        MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_ARITHMETIC = 0xca,
        MTIMGCODEC_JPEG_ENCODING_LOSSLESS_ARITHMETIC = 0xcb,
        MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_SEQUENTIAL_DCT_ARITHMETIC = 0xcd,
        MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_PROGRESSIVE_DCT_ARITHMETIC = 0xce,
        MTIMGCODEC_JPEG_ENCODING_DIFFERENTIAL_LOSSLESS_ARITHMETIC = 0xcf,
        MTIMGCODEC_JPEG_ENCODING_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecJpegEncoding_t;

    /** 
     * @brief Defines image information related to JPEG format.
     * 
     * This structure extends information provided in mtimgcodecImageInfo_t
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        mtimgcodecJpegEncoding_t encoding; /**< JPEG encoding type. */
    } mtimgcodecJpegImageInfo_t;

    /**
     * @brief Defines image information related to JPEG2000 format.
     *
     * This structure extends information provided in mtimgcodecImageInfo_t
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        uint32_t num_tiles_y;                  /**< Number of tile rows. */
        uint32_t num_tiles_x;                  /**< Number of tile columns. */
        uint32_t tile_height;                  /**< Height of the tile. */
        uint32_t tile_width;                   /**< Width of the tile. */
    } mtimgcodecTileGeometryInfo_t;

    /**
     * @brief Defines decoding/encoding backend kind.
     */
    typedef enum
    {
        MTIMGCODEC_BACKEND_KIND_CPU_ONLY = 1,       /**< Decoding/encoding is executed only on CPU. */
        MTIMGCODEC_BACKEND_KIND_GPU_ONLY = 2,       /**< Decoding/encoding is executed only on GPU. */
        MTIMGCODEC_BACKEND_KIND_HYBRID_CPU_GPU = 3, /**< Decoding/encoding is executed on both CPU and GPU.*/
        MTIMGCODEC_BACKEND_KIND_HW_GPU_ONLY = 4,    /**< Decoding/encoding is executed on GPU dedicated hardware engine. */
    } mtimgcodecBackendKind_t;

    /**
     * @brief Defines how to interpret the load hint parameter.
     */
    typedef enum
    {
        MTIMGCODEC_LOAD_HINT_POLICY_IGNORE = 1, /**< Load hint is not taken into account. */
        MTIMGCODEC_LOAD_HINT_POLICY_FIXED = 2,  /**< Load hint is used to calculate the backend batch size once */
        MTIMGCODEC_LOAD_HINT_POLICY_ADAPTIVE_MINIMIZE_IDLE_TIME =
            3, /**< Load hint is used as an initial hint, and it is recalculated on every iteration to reduce the idle time of threads */
    } mtimgcodecLoadHintPolicy_t;


    /** 
     * @brief Defines decoding/encoding backend parameters.
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        /** 
         * Hint to calculate the fraction of the batch items that will be picked by this backend.
         * This is just a hint and a particular implementation can choose to ignore it.
         * Different policies can be selected, see `mtimgcodecLoadHintPolicy_t`
         */
        float load_hint;

        /**
         * If true, the backend load will be adapted on every iteration to minize idle time of the threads.
         */
        mtimgcodecLoadHintPolicy_t load_hint_policy;
    } mtimgcodecBackendParams_t;

    /** 
     * @brief Defines decoding/encoding backend.
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        mtimgcodecBackendKind_t kind;     /**< Decoding/encoding backend kind. */
        mtimgcodecBackendParams_t params; /**< Decoding/encoding backend parameters. */
    } mtimgcodecBackend_t;

    /**
     * @brief Processing status bitmask for decoding or encoding . 
     */
    typedef enum
    {
        MTIMGCODEC_PROCESSING_STATUS_UNKNOWN = 0x0,
        MTIMGCODEC_PROCESSING_STATUS_SUCCESS = 0x1,   /**< Processing finished with success. */
        MTIMGCODEC_PROCESSING_STATUS_SATURATED = 0x2, /**< Decoder/encoder could potentially process 
                                                                          image but is saturated. 
                                                                          @see mtimgcodecBackendParams_t load_hint. */

        MTIMGCODEC_PROCESSING_STATUS_FAIL = 0x3,                    /**< Processing failed because unknown reason. */
        MTIMGCODEC_PROCESSING_STATUS_IMAGE_CORRUPTED = 0x7,         /**< Processing failed because compressed image stream is corrupted. */
        MTIMGCODEC_PROCESSING_STATUS_CODEC_UNSUPPORTED = 0xb,       /**< Processing failed because codec is unsupported */
        MTIMGCODEC_PROCESSING_STATUS_BACKEND_UNSUPPORTED = 0x13,    /**< Processing failed because no one from allowed
                                                                          backends is supported. */
        MTIMGCODEC_PROCESSING_STATUS_ENCODING_UNSUPPORTED = 0x23,   /**< Processing failed because codec encoding is unsupported. */
        MTIMGCODEC_PROCESSING_STATUS_RESOLUTION_UNSUPPORTED = 0x43, /**< Processing failed because image resolution is unsupported. */
        MTIMGCODEC_PROCESSING_STATUS_CODESTREAM_UNSUPPORTED =
            0x83, /**< Processing failed because some feature of compressed stream is unsupported */

        //These values below describe cases when processing could be possible but with different image format or parameters
        MTIMGCODEC_PROCESSING_STATUS_COLOR_SPEC_UNSUPPORTED = 0x5,     /**< Color specification unsupported. */
        MTIMGCODEC_PROCESSING_STATUS_ORIENTATION_UNSUPPORTED = 0x9,    /**< Apply orientation was enabled but it is unsupported. */
        MTIMGCODEC_PROCESSING_STATUS_ROI_UNSUPPORTED = 0x11,           /**< Decoding region of interest is unsupported. */
        MTIMGCODEC_PROCESSING_STATUS_SAMPLING_UNSUPPORTED = 0x21,      /**< Selected unsupported chroma subsampling . */
        MTIMGCODEC_PROCESSING_STATUS_SAMPLE_TYPE_UNSUPPORTED = 0x41,   /**< Selected unsupported sample type. */
        MTIMGCODEC_PROCESSING_STATUS_SAMPLE_FORMAT_UNSUPPORTED = 0x81, /**< Selected unsupported sample format. */
        MTIMGCODEC_PROCESSING_STATUS_NUM_PLANES_UNSUPPORTED = 0x101,   /**< Unsupported number of planes to decode/encode. */
        MTIMGCODEC_PROCESSING_STATUS_NUM_CHANNELS_UNSUPPORTED = 0x201, /**< Unsupported number of channels to decode/encode. */

        MTIMGCODEC_PROCESSING_STATUS_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecProcessingStatus;

    /**
     * @brief Processing status type which combine processing status bitmasks
    */
    typedef uint32_t mtimgcodecProcessingStatus_t;

    /**
     * @brief Decode parameters
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        int apply_exif_orientation; /**<  Apply exif orientation if available. Valid values 0 or 1. */
        int enable_roi;             /**<  Enables region of interest. Valid values 0 or 1. */

    } mtimgcodecDecodeParams_t;

    /**
     * @brief Encode parameters
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        /** 
         * Float value of quality which interpretation depends of particular codec.
         * 
         * For JPEG codec it is expected to be integer values between 1 and 100, where 100 is the highest quality.
         *
         * For WebP codec, value greater than 100 means lossless.
         *
         * For OpenCV JPEG2000 backend this value is multiplied by 10 and used as IMWRITE_JPEG2000_COMPRESSION_X1000,
         * when compression is irreversible.
         *
         * @warning For mtJPEG2000 backend it is unsupported and target_psnr should be used instead.
         */
        float quality;

        /** 
         * Float value of target PSNR (Peak Signal to Noise Ratio)
         * 
         * @warning It is valid only for lossy encoding.
         * @warning It not supported by all codec.
        */
        float target_psnr;
    } mtimgcodecEncodeParams_t;

    /**
     * @brief Progression orders defined in the JPEG2000 standard.
     */
    typedef enum
    {
        MTIMGCODEC_JPEG2K_PROG_ORDER_LRCP = 0, //**< Layer-Resolution-Component-Position progression order. */
        MTIMGCODEC_JPEG2K_PROG_ORDER_RLCP = 1, //**< Resolution-Layer-Component-Position progression order. */
        MTIMGCODEC_JPEG2K_PROG_ORDER_RPCL = 2, //**< Resolution-Position-Component-Layer progression order. */
        MTIMGCODEC_JPEG2K_PROG_ORDER_PCRL = 3, //**< Position-Component-Resolution-Layer progression order. */
        MTIMGCODEC_JPEG2K_PROG_ORDER_CPRL = 4, //**< Component-Position-Resolution-Layer progression order. */
        MTIMGCODEC_JPEG2K_PROG_ORDER_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecJpeg2kProgOrder_t;

    /**
     * @brief JPEG2000 code stream type
     */
    typedef enum
    {
        MTIMGCODEC_JPEG2K_STREAM_J2K = 0, /**< Corresponds to the JPEG2000 code stream.*/
        MTIMGCODEC_JPEG2K_STREAM_JP2 = 1, /**< Corresponds to the .jp2 container.*/
        MTIMGCODEC_JPEG2K_STREAM_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecJpeg2kBitstreamType_t;

    /** 
     * @brief JPEG2000 Encode parameters
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        mtimgcodecJpeg2kBitstreamType_t stream_type; /**< JPEG2000 code stream type. */
        mtimgcodecJpeg2kProgOrder_t prog_order;      /**< JPEG2000 progression order. */
        uint32_t num_resolutions;                    /**< Number of resolutions. */
        uint32_t code_block_w;                       /**< Code block width. Allowed values 32, 64 */
        uint32_t code_block_h;                       /**< Code block height. Allowed values 32, 64 */
        int irreversible;                            /**< Sets whether or not to use irreversible encoding. Valid values 0 or 1. */
    } mtimgcodecJpeg2kEncodeParams_t;

    /**
     * @brief JPEG Encode parameters
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        /**
         * Sets whether or not to use optimized Huffman. Valid values 0 or 1.
         * 
         * @note  Using optimized Huffman produces smaller JPEG bitstream sizes with the same quality, but with slower performance.
         */
        int optimized_huffman;
    } mtimgcodecJpegEncodeParams_t;

    /**
     * @brief Bitmask specifying which severities of events cause a debug messenger callback
     */
    typedef enum
    {
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_NONE = 0x00000000,
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_TRACE = 0x00000001,   /**< Diagnostic message useful for developers */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEBUG = 0x00000010,   /**< Diagnostic message useful for developers */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_INFO = 0x00000100,    /**< Informational message like the creation of a resource */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_WARNING = 0x00001000, /**< Message about behavior that is not necessarily an error,
                                                                but very likely a bug in your application */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ERROR = 0x00010000,   /**< Message about behavior that is invalid and may cause
                                                                improper execution or result of operation (e.g. can't open file)
                                                                but not application */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_FATAL = 0x00100000,   /**< Message about behavior that is invalid and may cause crashes
                                                                and forcing to shutdown application */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ALL = 0x0FFFFFFF,     /**< Used in case filtering out by message severity */
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_DEFAULT =
            MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_WARNING | MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ERROR | MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_FATAL,
        MTIMGCODEC_DEBUG_MESSAGE_SEVERITY_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecDebugMessageSeverity_t;

    /**
     * @brief Bitmask specifying which category of events cause a debug messenger callback
     */
    typedef enum
    {
        MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_NONE = 0x00000000,
        MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_GENERAL =
            0x00000001, /**< Some event has happened that is unrelated to the specification or performance */
        MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_VALIDATION = 0x00000010,  /**< Something has happened that indicates a possible mistake */
        MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_PERFORMANCE = 0x00000100, /**< Potential non-optimal use */
        MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_ALL = 0x0FFFFFFF,         /**< Used in case filtering out by message category */
        MTIMGCODEC_DEBUG_MESSAGE_CATEGORY_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecDebugMessageCategory_t;

    /**
     * @brief Describing debug message passed to debug callback function
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        const char* message;         /**< Null-terminated string detailing the trigger conditions */
        uint32_t internal_status_id; /**< It is internal codec status id */
        const char* codec;           /**< Codec name if codec is rising message or NULL otherwise (e.g framework) */
        const char* codec_id;        /**< Codec id if codec is rising message or NULL otherwise */
        uint32_t codec_version;      /**< Codec version if codec is rising message or 0 otherwise */
    } mtimgcodecDebugMessageData_t;

    /**
     * @brief Debug callback function type.
     * 
     * @param message_severity [in] Message severity
     * @param message_category [in] Message category
     * @param callback_data [in] Debug message data 
     * @param user_data [in] Pointer that was specified during the setup of the callback 
     * @returns 1 if message should not be passed further to other callbacks and 0 otherwise 
     */
    typedef int (*mtimgcodecDebugCallback_t)(const mtimgcodecDebugMessageSeverity_t message_severity,
        const mtimgcodecDebugMessageCategory_t message_category, const mtimgcodecDebugMessageData_t* callback_data, void* user_data);

    /**
     * @brief Debug messenger description.
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        uint32_t message_severity;               /**< Bitmask of message severity to listen for e.g. error or warning.  */
        uint32_t message_category;               /**< Bitmask of message category to listen for e.g. general or performance related. */
        mtimgcodecDebugCallback_t user_callback; /**< Debug callback function */
        void* user_data;                         /**< Pointer to user data which will be passed back to debug callback function. */
    } mtimgcodecDebugMessengerDesc_t;

    /** 
     * @brief Executor description.
     *
     * Codec plugins can use executor available via execution parameters to schedule execution of asynchronous task.  
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        const void* struct_next;               /**< Is NULL or a pointer to an extension structure type. */

        void* instance; /**< Executor instance pointer which will be passed back in functions */

        /**
         * @brief Schedule execution of asynchronous task.
         * 
         * @param instance [in] Pointer to mtimgcodecExecutorDesc_t instance. 
         * @param device_id [in] Device id on which task will be executed.
         * @param sample_idx [in] Index of batch sample to process task on; It will be passed back as an argument in task function. 
         * @param task_context [in] Pointer to task context which will be passed back as an argument in task function.
         * @param task [in] Pointer to task function to schedule.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*schedule)(void* instance, int device_id, int sample_idx, void* task_context,
            void (*task)(int thread_id, int sample_idx, void* task_context));

        /**
         * @brief Starts the execution of all the queued work
         */
        mtimgcodecStatus_t (*run)(void* instance, int device_id);

        /**
         * @brief Blocks until all work issued earlier is complete
         * @remarks It must be called only after `run`
         */
        mtimgcodecStatus_t (*wait)(void* instance, int device_id);

        /** 
         * @brief Gets number of threads.
         * 
         * @param instance [in] Pointer to mtimgcodecExecutorDesc_t instance. 
         * @return Number of threads in executor.
        */
        int (*getNumThreads)(void* instance);
    } mtimgcodecExecutorDesc_t;

    /** 
     * @brief Execution parameters
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        mtimgcodecDeviceAllocator_t* device_allocator; /**< Custom allocator for device memory */
        mtimgcodecPinnedAllocator_t* pinned_allocator; /**< Custom allocator for pinned memory */
        int max_num_cpu_threads;                       /**< Max number of CPU threads in default executor 
                                                           (0 means default value equal to number of cpu cores) */
        mtimgcodecExecutorDesc_t* executor;            /**< Points an executor. If NULL default executor will be used. 
                                                           @note At plugin level API it always points to executor, either custom or default. */
        int device_id;                                 /**< Device id to process decoding on. It can be also specified 
                                                           using defines MTIMGCODEC_DEVICE_CURRENT or MTIMGCODEC_DEVICE_CPU_ONLY. */
        int pre_init;                                  /**< If true, all relevant resources are initialized at creation of the instance */
        int skip_pre_sync;                             /**< If true, synchronization between user stream and per-thread streams is skipped before
                                                           decoding (we only synchronize after decoding). This can be useful when we are sure that
                                                           there are no actions that need synchronization (e.g. a CUDA async allocation on
                                                           the user stream) */
        int num_backends;                              /**< Number of allowed backends passed (if any)
                                                           in backends parameter. For 0, all backends are allowed.*/
        const mtimgcodecBackend_t* backends;           /**< Points a mtimgcodecBackend_t array with defined allowed backends.
                                                           For nullptr, all backends are allowed. */
    } mtimgcodecExecutionParams_t;

    /**
     * @brief Input/Output stream description.
     * 
     * This abstracts source or sink for code stream bytes.
     *  
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance; /**< I/O stream description instance pointer which will be passed back in functions */

        /**
         * @brief Reads all requested data from the stream.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param output_size [in/out] Pointer to where to return number of read bytes.
         * @param buf [in]   Pointer to output buffer
         * @param bytes [in] Number of bytes to read
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*read)(void* instance, size_t* output_size, void* buf, size_t bytes);

        /**
         * @brief Writes all requested data to the stream.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param output_size [in/out] Pointer to where to return number of written bytes.
         * @param buf [in]   Pointer to input buffer
         * @param bytes [in] Number of bytes to write
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*write)(void* instance, size_t* output_size, void* buf, size_t bytes);

        /**
         * @brief Writes one character to the stream.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param output_size [in/out] Pointer to where to return number of written bytes.
         * @param ch [in] Character to write.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*putc)(void* instance, size_t* output_size, unsigned char ch);

        /**
         * @brief Skips `count` objects in the stream
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param count [in] Number bytes to skip
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*skip)(void* instance, size_t count);

        /**
         * @brief Moves the read pointer in the stream.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param offset  [in] Offset to move.
         * @param whence  [in] Beginning - SEEK_SET, SEEK_CUR or SEEK_END.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*seek)(void* instance, ptrdiff_t offset, int whence);

        /**
         * @brief Retrieves current position, in bytes from the beginning, in the stream.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param offset  [in/out] Pointer where to return current position.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*tell)(void* instance, ptrdiff_t* offset);

        /**
         * @brief Retrieves the length, in bytes, of the stream.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param size  [in/out] Pointer where to return length of the stream.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*size)(void* instance, size_t* size);

        /**
         * @brief Provides expected bytes which are going to be written.  
         * 
         *  This function gives possibility to pre/re-allocate map function.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param bytes [in] Number of expected bytes which are going to be written.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*reserve)(void* instance, size_t bytes);

        /**
         * @brief Requests all data to be written to the output.
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*flush)(void* instance);

        /**
         * @brief Maps data into host memory  
         * 
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.
         * @param buffer [in/out] Points where to return pointer to mapped data. If data cannot be mapped, NULL will be returned.
         * @param offset [in] Offset in the stream to begin mapping.
         * @param size [in] Length of the mapping
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*map)(void* instance, void** buffer, size_t offset, size_t size);

        /**
         * @brief Unmaps previously mapped data
         *  
         * @param instance [in] Pointer to mtimgcodecIoStreamDesc_t instance.         * 
         * @param buffer [in] Pointer to mapped data
         * @param size [in] Length of data to unmap 
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*unmap)(void* instance, void* buffer, size_t size);
    } mtimgcodecIoStreamDesc_t;

    /**
     * @brief Code stream description.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance; /**< Code stream description instance pointer which will be passed back in functions */
        uint64_t id;  /** <Generated id that uniquely identifies the instance */

        mtimgcodecIoStreamDesc_t* io_stream; /**< I/O stream which works as a source or sink of code stream bytes */

        /**
         * @brief Retrieves image information.
         * 
         * @param instance [in] Pointer to mtimgcodecCodeStreamDesc_t instance.
         * @param image_info [in/out] Points where to return image information.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*getImageInfo)(void* instance, mtimgcodecImageInfo_t* image_info);
    } mtimgcodecCodeStreamDesc_t;

    /**
     * @brief Image description.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance; /**< Image instance pointer which will be passed back in functions */

        /**
         * @brief Retrieves image info information.
         * 
         * @param instance [in] Pointer to mtimgcodecImageDesc_t instance.
         * @param image_info [in/out] Points where to return image information.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*getImageInfo)(void* instance, mtimgcodecImageInfo_t* image_info);

        /**
         * @brief Informs that host side of processing of image is ready.
         * 
         * @param instance [in] Pointer to mtimgcodecImageDesc_t instance.
         * @param processing_status [in] Processing status.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
         */
        mtimgcodecStatus_t (*imageReady)(void* instance, mtimgcodecProcessingStatus_t processing_status);
    } mtimgcodecImageDesc_t;

    /**
     * @brief Parser description.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void*
            instance; /**<mtimgcodecStatus_t (*size)(void* instance, size_t* size); Parser description instance pointer which will be passed back in functions */
        const char* id;    /**< Codec named identifier e.g. mtJpeg2000 */
        const char* codec; /**< Codec name e.g. jpeg2000 */

        /** 
         * @brief Checks whether parser can parse given code stream.
         * 
         * @param instance [in] Pointer to mtimgcodecParserDesc_t instance.
         * @param result [in/out] Points where to return result of parsing check. Valid values 0 or 1.
         * @param code_stream [in] Code stream to parse check.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*canParse)(void* instance, int* result, mtimgcodecCodeStreamDesc_t* code_stream);

        /**
         * Creates parser.
         * 
         * @param [in] Pointer to mtimgcodecParserDesc_t instance.
         * @param [in/out] Points where to return handle to created parser.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*create)(void* instance, mtimgcodecParser_t* parser);

        /** 
         * Destroys parser.
         * 
         * @param parser [in] Parser handle to destroy.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*destroy)(mtimgcodecParser_t parser);

        /**
         * @brief Parses given code stream and returns image information.
         * 
         * @param parser [in] Parser handle.
         * @param image_info [in/out] Points where to return image information.
         * @param code_stream [in] Code stream to parse.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*getImageInfo)(
            mtimgcodecParser_t parser, mtimgcodecImageInfo_t* image_info, mtimgcodecCodeStreamDesc_t* code_stream);
    } mtimgcodecParserDesc_t;

    /**
     * @brief Encoder description.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance;                       /**< Encoder description instance pointer which will be passed back in functions */
        const char* id;                       /**< Codec named identifier e.g. mtJpeg2000 */
        const char* codec;                    /**< Codec name e.g. jpeg2000 */
        mtimgcodecBackendKind_t backend_kind; /**< What kind of backend this encoder is using */

        /**
         * @brief Creates encoder.
         * 
         * @param instance [in] Pointer to mtimgcodecEncoderDesc_t instance.
         * @param encoder [in/out] Points where to return handle to created encoder.
         * @param exec_params [in] Points an execution parameters.
         * @param options [in] String with optional, space separated, list of parameters for encoders, in format 
         *                     "<encoder_id>:<parameter_name>=<parameter_value>".
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*create)(
            void* instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options);

        /** 
         * Destroys encoder.
         * 
         * @param encoder [in] Encoder handle to destroy.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*destroy)(mtimgcodecEncoder_t encoder);

        /**
         * @brief Checks whether encoder can encode given image to code stream with provided parameters.
         * 
         * @param encoder [in] Encoder handle.
         * @param code_stream [in] Encoded stream.
         * @param image [in] Image descriptor.
         * @param params [in] Encode parameters which will be used with check.
         * @param thread_idx [in] Index of the caller thread (can be from 0 to the executor's number of threads, or -1 for non-threaded execution)
         * @return mtimgcodecProcessingStatus_t - Processing status
         */
        mtimgcodecProcessingStatus_t (*canEncode)(
            mtimgcodecEncoder_t encoder,
            const mtimgcodecCodeStreamDesc_t* code_stream,
            const mtimgcodecImageDesc_t* image,
            const mtimgcodecEncodeParams_t* params,
            int thread_idx);

        /**
         * @brief Encode given image to code stream with provided parameters.
         * 
         * @param encoder [in] Encoder handle.
         ** @param image [in] Image descriptor.
         * @param code_stream [in] Encoded stream.
         * @param params [in] Encode parameters.
         * @param thread_idx [in] Index of the caller thread (can be from 0 to the executor's number of threads, or -1 for non-threaded execution)
         * @return mtimgcodecProcessingStatus_t - Processing status
         */
        mtimgcodecStatus_t (*encode)(
            mtimgcodecEncoder_t encoder,
            const mtimgcodecCodeStreamDesc_t* code_stream,
            const mtimgcodecImageDesc_t* image,
            const mtimgcodecEncodeParams_t* params,
            int thread_idx);
    } mtimgcodecEncoderDesc_t;

    /**
     * Decoder description.
    */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance;                       /**< Decoder description instance pointer which will be passed back in functions */
        const char* id;                       /**< Codec named identifier e.g. mtJpeg2000 */
        const char* codec;                    /**< Codec name e.g. jpeg2000 */
        mtimgcodecBackendKind_t backend_kind; /**< Backend kind */

        /**
         * @brief Creates decoder.
         * 
         * @param instance [in] Pointer to mtimgcodecDecoderDesc_t instance.
         * @param decoder [in/out] Points where to return handle to created decoder.
         * @param exec_params [in] Points an execution parameters.
         * @param options [in] String with optional, space separated, list of parameters for decoders, in format 
         *                     "<encoder_id>:<parameter_name>=<parameter_value>".
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*create)(
            void* instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options);

        /**
         * @brief Destroys decoder.
         * 
         * @param decoder [in] Decoder handle to destroy.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*destroy)(mtimgcodecDecoder_t decoder);

        /**
         * @brief Checks whether decoder can decode given code stream to image with provided parameters.
         * 
         * @param decoder [in] Decoder handle to use for check.
         * @param info [in] Image information, including requested format.
         * @param code_stream [in] Encoded stream.
         * @param params [in] Decode parameters which will be used with check.
         * @param thread_idx [in] Index of the caller thread (can be from 0 to the executor's number of threads, or -1 for non-threaded execution)
         * @return mtimgcodecStatus_t
         */
        mtimgcodecProcessingStatus_t (*canDecode)(
            mtimgcodecDecoder_t decoder,
            const mtimgcodecImageDesc_t* image,
            const mtimgcodecCodeStreamDesc_t* code_stream,
            const mtimgcodecDecodeParams_t* params,
            int thread_idx);

        /**
         * @brief Decode given code stream to image with provided parameters.
         * 
         * @param decoder [in] Decoder handle to use for decoding.
         * @param image [in/out] Image descriptor.
         * @param code_stream [in] Encoded stream.
         * @param params [in] Decode parameters.
         * @param thread_idx [in] Index of the caller thread (can be from 0 to the executor's number of threads, or -1 for non-threaded execution)
         * @return mtimgcodecStatus_t
         */
        mtimgcodecStatus_t (*decode)(
            mtimgcodecDecoder_t decoder,
            const mtimgcodecImageDesc_t* image,
            const mtimgcodecCodeStreamDesc_t* code_stream,
            const mtimgcodecDecodeParams_t* params,
            int thread_idx);

        /**
         * @brief Decode given batch of code streams to images with provided parameters.
         * @param decoder [in] Decoder handle to use for decoding.
         * @param images [in/out] Pointer to array of pointers of batch size with image descriptors.
         * @param code_streams [in] Pointer to array of batch size of pointers to encoded stream instances.
         * @param batch_size [in] Number of items in batch to decode.
         * @param params [in] Decode parameters.
         * @param thread_idx [in] Index of the caller thread (can be from 0 to the executor's number of threads, or -1 for non-threaded execution)
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*decodeBatch)(
            mtimgcodecDecoder_t decoder,
            const mtimgcodecImageDesc_t** images,
            const mtimgcodecCodeStreamDesc_t** code_streams,
            int batch_size,
            const mtimgcodecDecodeParams_t* params,
            int thread_idx);

        /**
         * @brief  Retrieve preferred minibatch size. The library will try to use batch sizes that are multiples of this value.
         * @param decoder [in] Decoder handle to use.
         * @param batch_size [out] Preferred minibatch size.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*getMiniBatchSize)(mtimgcodecDecoder_t decoder, int* batch_size);

    } mtimgcodecDecoderDesc_t;

    /**
     * @brief Defines decoder or encoder priority in codec.
     * 
     * For each codec there can be more decoders and encoders registered. Every decoder and encoder is registered with defined priority.
     * Decoding process starts with selecting highest priority decoder and checks whether it can decode particular code stream. In case
     * decoding could not be handled by selected decoder, there is fallback mechanism which selects next in priority decoder. There can be 
     * more decoders registered with the same priority. In such case decoders with the same priority are selected in order of registration.
     */
    typedef enum
    {
        MTIMGCODEC_PRIORITY_HIGHEST = 0,
        MTIMGCODEC_PRIORITY_VERY_HIGH = 100,
        MTIMGCODEC_PRIORITY_HIGH = 200,
        MTIMGCODEC_PRIORITY_NORMAL = 300,
        MTIMGCODEC_PRIORITY_LOW = 400,
        MTIMGCODEC_PRIORITY_VERY_LOW = 500,
        MTIMGCODEC_PRIORITY_LOWEST = 1000,
        MTIMGCODEC_PRIORITY_ENUM_FORCE_INT = INT32_MAX
    } mtimgcodecPriority_t;

    /**
     * @brief Pointer to logging function.
     * 
     * @param instance [in] Plugin framework instance pointer
     * @param message_severity [in] Message severity e.g. error or warning.
     * @param message_category [in]  Message category e.g. general or performance related.
     * @param data [in] Debug message data i.e. message string, status, codec etc.
     */
    typedef mtimgcodecStatus_t (*mtimgcodecLogFunc_t)(void* instance, const mtimgcodecDebugMessageSeverity_t message_severity,
        const mtimgcodecDebugMessageCategory_t message_category, const mtimgcodecDebugMessageData_t* data);

    /**
     * @brief Plugin Framework
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance;           /**< Plugin framework instance pointer which will be passed back in functions */
        const char* id;           /**< Plugin framework named identifier e.g. mtImageCodec */
        uint32_t version;         /**< Plugin framework version. */
        uint32_t ext_api_version; /**< The mtImageCodec extension API version. */
        uint32_t cudart_version;  /**< The version of CUDA Runtime with which plugin framework was built. */
        mtimgcodecLogFunc_t log;  /**< Pointer to logging function. @see mtimgcodecLogFunc_t */

        /**
         * @brief Registers encoder plugin.
         * 
         * @param instance [in] Pointer to mtimgcodecFrameworkDesc_t instance.
         * @param desc [in] Pointer to encoder description.
         * @param priority [in] Priority of encoder. @see mtimgcodecPriority_t
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*registerEncoder)(void* instance, const mtimgcodecEncoderDesc_t* desc, float priority);

        /**
         * @brief Unregisters encoder plugin.
         *
         * @param instance [in] Pointer to mtimgcodecFrameworkDesc_t instance.
         * @param desc [in] Pointer to encoder description to unregister.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*unregisterEncoder)(void* instance, const mtimgcodecEncoderDesc_t* desc);

        /**
         * @brief Registers decoder plugin.
         * 
         * @param instance [in] Pointer to mtimgcodecFrameworkDesc_t instance.
         * @param desc [in] Pointer to decoder description.
         * @param priority [in] Priority of decoder. @see mtimgcodecPriority_t
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*registerDecoder)(void* instance, const mtimgcodecDecoderDesc_t* desc, float priority);

        /**
         * @brief Unregisters decoder plugin.
         *
         * @param instance [in] Pointer to mtimgcodecFrameworkDesc_t instance.
         * @param desc [in] Pointer to decoder description to unregister.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*unregisterDecoder)(void* instance, const mtimgcodecDecoderDesc_t* desc);

        /**
         * @brief Registers parser plugin.
         * 
         * @param instance [in] Pointer to mtimgcodecFrameworkDesc_t instance.
         * @param desc [in] Pointer to parser description.
         * @param priority [in] Priority of decoder. @see mtimgcodecPriority_t
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*registerParser)(void* instance, const mtimgcodecParserDesc_t* desc, float priority);

        /**
         * @brief Unregisters parser plugin.
         *
         * @param instance [in] Pointer to mtimgcodecFrameworkDesc_t instance.
         * @param desc [in] Pointer to parser description to unregister.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
         */
        mtimgcodecStatus_t (*unregisterParser)(void* instance, const mtimgcodecParserDesc_t* desc);

    } mtimgcodecFrameworkDesc_t;

    /**
     * @brief Extension description
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        void* instance;           /**< Extension instance pointer which will be passed back in functions */
        const char* id;           /**< Extension named identifier e.g. mtjpeg_ext */
        uint32_t version;         /**< Extension version. Used when registering extension to check if there are newer.*/
        uint32_t ext_api_version; /**< The version of mtImageCodec extension API with which the extension was built. */

        /**
         * @brief Creates extension.
         * 
         * @param instance [in] Pointer to mtimgcodecExtensionDesc_t instance.
         * @param extension [in/out] Points where to return handle to created extension. 
         * @param framework [in] Pointer to framework description which can be use to register plugins.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*create)(void* instance, mtimgcodecExtension_t* extension, const mtimgcodecFrameworkDesc_t* framework);

        /** 
         * Destroys extension.
         * 
         * @param extension [in] Extension handle to destroy.
         * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
        */
        mtimgcodecStatus_t (*destroy)(mtimgcodecExtension_t extension);
    } mtimgcodecExtensionDesc_t;

    /**
     * @brief Extension module entry function type
     * 
     * @param ext_desc [in/out] Points a mtimgcodecExtensionDesc_t handle in which the extension description is returned.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    typedef mtimgcodecStatus_t (*mtimgcodecExtensionModuleEntryFunc_t)(mtimgcodecExtensionDesc_t* ext_desc);

    /**
     * @brief Extension shared module exported entry function.
     * 
     * @param ext_desc [in/out] Points a mtimgcodecExtensionDesc_t handle in which the extension description is returned.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecExtensionModuleEntry(mtimgcodecExtensionDesc_t* ext_desc);

    /**
     * @brief Provides mtImageCodec library properties.
     * 
     * @param properties [in/out] Points a mtimgcodecProperties_t handle in which the properties are returned.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecGetProperties(mtimgcodecProperties_t* properties);

    /** 
     * @brief The mtImageCodec library instance create information structure.
     */
    typedef struct
    {
        mtimgcodecStructureType_t struct_type; /**< The type of the structure. */
        size_t struct_size;                    /**< The size of the structure, in bytes. */
        void* struct_next;                     /**< Is NULL or a pointer to an extension structure type. */

        int load_builtin_modules;           /**< Load default modules. Valid values 0 or 1. */
        int load_extension_modules;         /**< Discover and load extension modules on start. Valid values 0 or 1. */
        const char* extension_modules_path; /**< There may be several paths separated by ':' on Linux or ';' on Windows */
        int create_debug_messenger;         /**< Create debug messenger during instance creation. Valid values 0 or 1. */
        /** Pointer to description to use when creating debug messenger. If NULL, default internal description will be used,
         *  together with following message_severity and message_category fields. */
        const mtimgcodecDebugMessengerDesc_t* debug_messenger_desc;
        uint32_t message_severity; /**< Severity for default debug messenger */
        uint32_t message_category; /**< Message category for default debug messenger */
    } mtimgcodecInstanceCreateInfo_t;

    /**
     * @brief Creates an instance of the library using the input arguments.
     * 
     * @param instance [in/out] Points a mtimgcodecInstance_t handle in which the resulting instance is returned.
     * @param create_info [in] Pointer to a mtimgcodecInstanceCreateInfo_t structure controlling creation of the instance.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecInstanceCreate(
        mtimgcodecInstance_t* instance, const mtimgcodecInstanceCreateInfo_t* create_info);

    /**
     * @brief Destroys the mtImageCodec library instance.
     * 
     * @param instance [in] The library instance handle to destroy 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecInstanceDestroy(mtimgcodecInstance_t instance);

    /**
     * @brief Creates library extension.
     *  
     * @param instance [in] The library instance handle the extension will be used with.
     * @param extension [in/out] Points a mtimgcodecExtension_t handle in which the resulting extension is returned.
     * @param extension_desc [in] Pointer to a mtimgcodecExtensionDesc_t structure which defines extension to create.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecExtensionCreate(
        mtimgcodecInstance_t instance, mtimgcodecExtension_t* extension, mtimgcodecExtensionDesc_t* extension_desc);

    /**
     * @brief Destroys library extension.
     * 
     * @param extension [in] The extension handle to destroy 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecExtensionDestroy(mtimgcodecExtension_t extension);

    /**
     * @brief Creates a debug messenger.
     *  
     * @param instance [in] The library instance handle the messenger will be used with.
     * @param dbg_messenger [in/out] Points a mtimgcodecDebugMessenger_t handle in which the resulting debug messenger is returned.
     * @param messenger_desc [in]  Pointer to mtimgcodecDebugMessengerDesc_t structure which defines debug messenger to create.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDebugMessengerCreate(
        mtimgcodecInstance_t instance, mtimgcodecDebugMessenger_t* dbg_messenger, const mtimgcodecDebugMessengerDesc_t* messenger_desc);

    /**
     * @brief Destroys debug messenger.
     * 
     * @param dbg_messenger [in] The debug messenger handle to destroy 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDebugMessengerDestroy(mtimgcodecDebugMessenger_t dbg_messenger);

    /**
     * @brief Waits for processing items to be finished.
     *  
     * @param future [in] Handle to future object created by decode or encode functions.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     * @warning Please note that when future is ready, it only means that all host work was done and it can be that
     *          some work was scheduled to be executed on device (depending on codec). To further synchronize work on 
     *          device, there is cuda_stream field available in mtimgcodecImageInfo_t which can be used to specify 
     *          cuda_stream to synchronize with.
     * @see  mtimgcodecImageInfo_t cuda_stream field.
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecFutureWaitForAll(mtimgcodecFuture_t future);

    /**
     * @brief Destroys future.
     * 
     * @param future [in] The future handle to destroy 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecFutureDestroy(mtimgcodecFuture_t future);

    /**
     * @brief Receives processing statuses of batch items scheduled for decoding or encoding 
     * 
     * @param future [in] The future handle returned by decode or encode function for given batch items.
     * @param processing_status [in/out] Points a mtimgcodecProcessingStatus_t handle in which the processing statuses is returned.
     * @param size [in/out]  Points a size_t in which the size of processing statuses returned.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecFutureGetProcessingStatus(
        mtimgcodecFuture_t future, mtimgcodecProcessingStatus_t* processing_status, size_t* size);

    /**
     * @brief Creates Image which wraps sample buffer together with format information.
     * 
     * @param instance [in] The library instance handle the image will be used with.
     * @param image [in/out] Points a mtimgcodecImage_t handle in which the resulting image is returned.
     * @param image_info [in] Points a mtimgcodecImageInfo_t struct which describes sample buffer together with format.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecImageCreate(
        mtimgcodecInstance_t instance, mtimgcodecImage_t* image, const mtimgcodecImageInfo_t* image_info);

    /**
     * @brief Destroys image.
     * 
     * @param image [in] The image handle to destroy 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecImageDestroy(mtimgcodecImage_t image);

    /**
     * @brief Retrieves image information from provided opaque image object. 
     *  
     * @param image [in] The image handle to retrieve information from.
     * @param image_info [in/out] Points a mtimgcodecImageInfo_t handle in which the image information is returned.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecImageGetImageInfo(mtimgcodecImage_t image, mtimgcodecImageInfo_t* image_info);

    /**
     * @brief Creates code stream which wraps file source of compressed data 
     *  
     * @param instance  [in] The library instance handle the code stream will be used with.
     * @param code_stream [in/out] Points a mtimgcodecCodeStream_t handle in which the resulting code stream is returned.
     * @param file_name [in] File name with compressed image data to wrap.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecCodeStreamCreateFromFile(
        mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, const char* file_name);

    /**
     * @brief Creates code stream which wraps host memory source of compressed data.
     * 
     * @param instance  [in] The library instance handle the code stream will be used with.
     * @param code_stream [in/out] Points a mtimgcodecCodeStream_t handle in which the resulting code stream is returned.
     * @param data [in] Pointer to buffer with compressed data.
     * @param length [in] Length of compressed data in provided buffer.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecCodeStreamCreateFromHostMem(
        mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, const unsigned char* data, size_t length);

    /**
     * @brief Creates code stream which wraps file sink for compressed data with given format.
     * 
     * @param instance  [in] The library instance handle the code stream will be used with.
     * @param code_stream [in/out] Points a mtimgcodecCodeStream_t handle in which the resulting code stream is returned.
     * @param file_name [in] File name sink for compressed image data to wrap.
     * @param image_info [in] Points a mtimgcodecImageInfo_t struct which describes output image format.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecCodeStreamCreateToFile(
        mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream, const char* file_name, const mtimgcodecImageInfo_t* image_info);

    /**
     * @brief Function type to resize and provide host buffer.
     * 
     * @param ctx [in] Pointer to context provided together with function.
     * @param req_size [in] Requested size of buffer.
     * @return Pointer to requested buffer.
     * 
     * @note This function can be called multiple times and requested size can be lower at the end so buffer can be shrinked.
     */
    typedef unsigned char* (*mtimgcodecResizeBufferFunc_t)(void* ctx, size_t req_size);

    /**
     * @brief Creates code stream which wraps host memory sink for compressed data with given format.
     *  
     * @param instance  [in] The library instance handle the code stream will be used with.
     * @param code_stream [in/out] Points a mtimgcodecCodeStream_t handle in which the resulting code stream is returned.
     * @param ctx [in] Pointer to user defined context with which get buffer function will be called back.
     * @param resize_buffer_func [in] Points a mtimgcodecResizeBufferFunc_t function handle which will be used to resize and providing host output buffer.
     * @param image_info [in] Points a mtimgcodecImageInfo_t struct which describes output image format.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecCodeStreamCreateToHostMem(mtimgcodecInstance_t instance, mtimgcodecCodeStream_t* code_stream,
        void* ctx, mtimgcodecResizeBufferFunc_t resize_buffer_func, const mtimgcodecImageInfo_t* image_info);

    /**
     * @brief Destroys code stream.
     * 
     * @param code_stream [in] The code stream handle to destroy 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecCodeStreamDestroy(mtimgcodecCodeStream_t code_stream);

    /**
     * @brief Retrieves compressed image information from code stream. 
     *  
     * @param code_stream [in] The code stream handle to retrieve information from.
     * @param image_info [in/out] Points a mtimgcodecImageInfo_t handle in which the image information is returned.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes}
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecCodeStreamGetImageInfo(
        mtimgcodecCodeStream_t code_stream, mtimgcodecImageInfo_t* image_info);

    /**
     * @brief Creates generic image decoder.
     * 
     * @param instance  [in] The library instance handle the decoder will be used with.
     * @param decoder  [in/out] Points a mtimgcodecDecoder_t handle in which the decoder is returned.
     * @param exec_params [in] Points an execution parameters.
     * @param options [in] String with optional space separated list of parameters for specific decoders in format 
     *                     "<decoder_id>:<parameter_name>=<parameter_value>". For example  "mtjpeg:fancy_upsampling=1"
     * @return mtimgcodecStatus_t - An error code as specified in
     {
        @link mtimgcodecStatus_t API Return Status Codes
     }
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDecoderCreate(
        mtimgcodecInstance_t instance, mtimgcodecDecoder_t* decoder, const mtimgcodecExecutionParams_t* exec_params, const char* options);

    /**
     * @brief Destroys decoder.
     * 
     * @param decoder [in] The decoder handle to destroy
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDecoderDestroy(mtimgcodecDecoder_t decoder);

    /**
     * @brief Checks if decoder can decode provided code stream to given output images with specified parameters.
     *  
     * @param decoder [in] The decoder handle to use for checks. 
     * @param streams [in] Pointer to input mtimgcodecCodeStream_t array to check decoding with.
     * @param images [in] Pointer to output mtimgcodecImage_t array to check decoding with.
     * @param batch_size [in] Batch size of provided code streams and images.
     * @param params [in] Pointer to mtimgcodecDecodeParams_t struct to check decoding with.
     * @param processing_status [in/out] Points a mtimgcodecProcessingStatus_t handle in which the processing statuses is returned.
     * @param force_format [in] Valid values 0 or 1. If 1 value, and high priority codec does not support provided format it will
     *                          fallback to lower priority codec for further checks. For 0 value, when high priority codec does not
     *                          support provided format or parameters but it can process input in general, it will stop check and
     *                          return processing status with flags which shows what format or parameters need to be changed to 
     *                          avoid fallback to lower priority codec. 
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDecoderCanDecode(mtimgcodecDecoder_t decoder, const mtimgcodecCodeStream_t* streams,
        const mtimgcodecImage_t* images, int batch_size, const mtimgcodecDecodeParams_t* params,
        mtimgcodecProcessingStatus_t* processing_status, int force_format);

    /**
     * @brief Decode batch of provided code streams to given output images with specified parameters.
     *  
     * @param decoder [in] The decoder handle to use for decoding. 
     * @param streams [in] Pointer to input mtimgcodecCodeStream_t array to decode.
     * @param images [in] Pointer to output mtimgcodecImage_t array to decode to.
     * @param batch_size [in] Batch size of provided code streams and images.
     * @param params [in] Pointer to mtimgcodecDecodeParams_t struct to decode with.
     * @param future [in/out] Points a mtimgcodecFuture_t handle in which the future is returned. 
     *               The future object can be used to waiting and getting processing statuses.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     * 
     * @see mtimgcodecFutureGetProcessingStatus
     * @see mtimgcodecFutureWaitForAll
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecDecoderDecode(mtimgcodecDecoder_t decoder, const mtimgcodecCodeStream_t* streams,
        const mtimgcodecImage_t* images, int batch_size, const mtimgcodecDecodeParams_t* params, mtimgcodecFuture_t* future);

    /**
     * @brief Creates generic image encoder.
     *  
     * @param instance [in] The library instance handle the encoder will be used with.
     * @param encoder [in/out] Points a mtimgcodecEncoder_t handle in which the decoder is returned.
     * @param exec_params [in] Points an execution parameters.
     * @param options [in] String with optional, space separated, list of parameters for specific encoders, in format 
     *                     "<encoder_id>:<parameter_name>=<parameter_value>."
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecEncoderCreate(
        mtimgcodecInstance_t instance, mtimgcodecEncoder_t* encoder, const mtimgcodecExecutionParams_t* exec_params, const char* options);

    /**
     * @brief Destroys encoder.
     *  
     * @param encoder [in] The encoder handle to destroy
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecEncoderDestroy(mtimgcodecEncoder_t encoder);

    /**
     * @brief Checks if encoder can encode provided images to given output code streams with specified parameters.
     *  
     * @param encoder [in] The encoder handle to use for checks. 
     * @param images [in] Pointer to input mtimgcodecImage_t array to check encoding with.
     * @param streams [in] Pointer to output mtimgcodecCodeStream_t array to check encoding with.
     * @param batch_size [in] Batch size of provided code streams and images.
     * @param params [in] Pointer to mtimgcodecEncodeParams_t struct to check decoding with.
     * @param processing_status [in/out] Points a mtimgcodecProcessingStatus_t handle in which the processing statuses is returned.
     * @param force_format [in] Valid values 0 or 1. If 1 value, and high priority codec does not support provided format it will 
     *                          fallback to lower priority codec for further checks. For 0 value, when high priority codec does not
     *                          support provided format or parameters but it can process input in general, it will stop check and
     *                          return processing status with flags which shows what format or parameters need to be changed to 
     *                          avoid fallback to lower priority codec.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecEncoderCanEncode(mtimgcodecEncoder_t encoder, const mtimgcodecImage_t* images,
        const mtimgcodecCodeStream_t* streams, int batch_size, const mtimgcodecEncodeParams_t* params,
        mtimgcodecProcessingStatus_t* processing_status, int force_format);

    /**
     * @brief Encode batch of provided images to given output code streams with specified parameters.
     * 
     * @param encoder [in] The encoder handle to use for encoding. 
     * @param images [in] Pointer to input mtimgcodecImage_t array to encode.
     * @param streams [in] Pointer to output mtimgcodecCodeStream_t array to encode to.
     * @param batch_size [in] Batch size of provided code streams and images.
     * @param params [in] Pointer to  mtimgcodecEncodeParams_t struct to encode with.
     * @param future  [in/out] Points a mtimgcodecFuture_t handle in which the future is returned. 
     *                 The future object can be used to waiting and getting processing statuses.
     * @return mtimgcodecStatus_t - An error code as specified in {@link mtimgcodecStatus_t API Return Status Codes} 
     * 
     * @see mtimgcodecFutureGetProcessingStatus
     * @see mtimgcodecFutureWaitForAll
     */
    MTIMGCODECAPI mtimgcodecStatus_t mtimgcodecEncoderEncode(mtimgcodecEncoder_t encoder, const mtimgcodecImage_t* images,
        const mtimgcodecCodeStream_t* streams, int batch_size, const mtimgcodecEncodeParams_t* params, mtimgcodecFuture_t* future);

#if defined(__cplusplus)
}
#endif

#endif
