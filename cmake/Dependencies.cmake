# Copyright (c) 2022-2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
#
# SPDX-FileCopyrightText: NVIDIA CORPORATION & AFFILIATES
# SPDX-License-Identifier: LicenseRef-NvidiaProprietary
#
# NVIDIA CORPORATION, its affiliates and licensors retain all intellectual
# property and proprietary rights in and to this material, related
# documentation and any modifications thereto. Any use, reproduction,
# disclosure or distribution of this material and related documentation
# without an express license agreement from NVIDIA CORPORATION or
# its affiliates is strictly prohibited.

find_package(Python COMPONENTS Interpreter)
set(PYTHONINTERP_FOUND ${Python_Interpreter_FOUND})
set(PYTHON_EXECUTABLE ${Python_EXECUTABLE})

##################################################################
# Google C++ testing framework
##################################################################
if (BUILD_TEST)
  set(BUILD_GTEST ON CACHE INTERNAL "Build gtest submodule")
  set(BUILD_GMOCK ON CACHE INTERNAL "Build gmock submodule")
  check_and_add_cmake_submodule(${PROJECT_SOURCE_DIR}/external/googletest EXCLUDE_FROM_ALL)
  include_directories(SYSTEM ${PROJECT_SOURCE_DIR}/external/googletest/googletest/include)
  include_directories(SYSTEM ${PROJECT_SOURCE_DIR}/external/googletest/googlemock/include)
  set_target_properties(gtest gmock PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

function(MUSA_find_library out_path lib_name)
    find_library(${out_path} ${lib_name} PATHS ${CMAKE_CUDA_IMPLICIT_LINK_DIRECTORIES}
                 PATH_SUFFIXES lib lib64)
endfunction()

find_path(MTJPEG_INCLUDE
    NAMES mtjpeg.h
    PATHS ${MUSA_INC_PATH}
)
include_directories(SYSTEM ${MTJPEG_INCLUDE})

include_directories(SYSTEM ${PROJECT_SOURCE_DIR}/external/NVTX/c/include)
include_directories(SYSTEM ${PROJECT_SOURCE_DIR}/external/dlpack/include)

# Linking with static mtjpeg2k until there is a python package for it
if (BUILD_MTJPEG2K_EXT)
    if (NOT WITH_DYNAMIC_MTJPEG2K)
        MUSA_find_library(MTJPEG2K_LIBRARY mtjpeg2k_static)
        if (${MTJPEG2K_LIBRARY} STREQUAL "MTJPEG2K_LIBRARY-NOTFOUND")
            message(WARNING "mtjpeg2k not found - disabled")
            set(BUILD_MTJPEG2K_EXT OFF CACHE BOOL INTERNAL)
            set(BUILD_MTJPEG2K_EXT OFF)
        else()
            message(STATUS "Found mtjpeg2k: " ${MTJPEG2K_LIBRARY})
        endif()
    else()
        # Note: We are getting the x86_64 tarball, but we are only interested in the headers.
        # include(FetchContent)
        # FetchContent_Declare(
        #     mtjpeg2k_headers
        #     URL      https://developer.download.nvidia.com/compute/mtjpeg2000/redist/libmtjpeg_2k/linux-x86_64/libmtjpeg_2k-linux-x86_64-0.8.0.38-archive.tar.xz
        #     URL_HASH SHA512=21acc1bfa7b6967fc2240dac9c9041faa6c10c9fe356f754748b6a6154e92031b0e4d8d1a0a1d1cdfb5c68b929126d548e7ea3d321609d339c2a6668281d2180
        # )
        # FetchContent_Populate(mtjpeg2k_headers)
        # set(mtjpeg2k_SEARCH_PATH "${mtjpeg2k_headers_SOURCE_DIR}/include")
    endif()

    if(NOT DEFINED MTJPEG2K_INCLUDE)
        find_path(MTJPEG2K_INCLUDE
            NAMES mtjpeg2k.h
            PATHS ${MUSA_INC_PATH}
        )
    endif()
endif()

if (BUILD_MTJPEG2K_EXT)
    message(STATUS "MTJPEG2K_INCLUDE=${MTJPEG2K_INCLUDE}")
    include_directories(SYSTEM ${MTJPEG2K_INCLUDE})
else()
    message(STATUS "mtjpeg2k extension build disabled")
endif()

if (BUILD_MTTIFF_EXT)
    if (WITH_DYNAMIC_MTTIFF)
        message(STATUS "Dynamic mtTIFF extension build")
        # Note: We are getting the x86_64 tarball, but we are only interested in the headers.
        include(FetchContent)
        FetchContent_Declare(
            mttiff_headers
            URL      https://developer.download.nvidia.com/compute/mttiff/redist/libmttiff/linux-x86_64/libmttiff-linux-x86_64-0.5.0.67_cuda12-archive.tar.xz
            URL_HASH SHA512=62dea5c9b72aa3f4e18b306e3f1e60a00082e67c6cedc95442413b39aa48e41ae4b9371a5ff210a37a6cb3008ed308aeb78cbf2a7b9df55bc5ee7a6da0899832 
        )
        FetchContent_Populate(mttiff_headers)
        set(mttiff_SEARCH_PATH "${mttiff_headers_SOURCE_DIR}/include")

        find_path(MTTIFF_INCLUDE
            NAMES mttiff.h
            PATHS ${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}
                ${CMAKE_CUDA_COMPILER_TOOLKIT_ROOT}/include
                ${mttiff_SEARCH_PATH}
        )
    else()
        find_library(MTTIFF_LIB mttiff_static PATH_SUFFIXES lib lib64)
        if(NOT MTTIFF_LIB)
            message(WARNING, "mtTIFF library not found. Disabling its extensions and tests build.")
            set(BUILD_MTTIFF_EXT OFF CACHE BOOL INTERNAL)
            set(BUILD_MTTIFF_EXT OFF)
        else()
            message(STATUS "Found mtTIFF: ${MTTIFF_LIB}")
            find_path(MTTIFF_INCLUDE NAMES mttiff.h)
            if(NOT MTTIFF_INCLUDE)
                message(FATAL_ERROR,
                " Found mtTIFF library file but not header file, please check your install"
                " or disable mtTIFF extension build with -DBUILD_MTTIFF_EXT=OFF")
            endif()
        endif()
    endif()
endif()
if (BUILD_MTTIFF_EXT)
    message(STATUS "Using MTTIFF_INCLUDE=${MTTIFF_INCLUDE}")
    include_directories(SYSTEM ${MTTIFF_INCLUDE})
else()
    message(STATUS "mttiff extension build disabled")
endif()

set(TIFF_LIBRARY_DEPS)

find_package(ZLIB)
if(NOT DEFINED ZLIB_LIBRARY)
    message(STATUS "zlib not found - disabled")
else()
    message(STATUS "Using zlib at ${ZLIB_LIBRARY}")
    list(APPEND TIFF_LIBRARY_DEPS ${ZLIB_LIBRARY})
endif()

find_package(ZSTD)
if(NOT DEFINED ZSTD_LIBRARY)
    message(FATAL_ERROR "zstd not found - disabled")
else()
    message(STATUS "Using zstd at ${ZSTD_LIBRARY}")
    list(APPEND TIFF_LIBRARY_DEPS ${ZSTD_LIBRARY})
endif()

find_package(JPEG 62) # 1.5.3 version
if(NOT DEFINED JPEG_LIBRARY)
    message(STATUS "libjpeg-turbo not found - disabled")
    set(BUILD_LIBJPEG_TURBO_EXT OFF CACHE BOOL INTERNAL)
    set(BUILD_LIBJPEG_TURBO_EXT OFF)
else()
    message(STATUS "Using libjpeg-turbo at ${JPEG_LIBRARY}")
    include_directories(SYSTEM ${JPEG_INCLUDE_DIR})
    list(APPEND TIFF_LIBRARY_DEPS ${JPEG_LIBRARY})
endif()

find_package(TIFF)
if(NOT TIFF_FOUND)
    message(STATUS "libtiff not found - disabled")
    set(BUILD_LIBTIFF_EXT OFF CACHE BOOL INTERNAL)
    set(BUILD_LIBTIFF_EXT OFF)
else()
    if(NOT TARGET CMath::CMath)
        add_library(CMath::CMath INTERFACE IMPORTED)
    endif()
    message(STATUS "TIFF_INCLUDE_DIR: ${TIFF_INCLUDE_DIR}")
    message(STATUS "TIFF_LIBRARIES: ${TIFF_LIBRARIES}")
    include_directories(SYSTEM ${TIFF_INCLUDE_DIR})
    message(STATUS "libtiff dependencies: ${TIFF_LIBRARY_DEPS}")
endif()

if (NOT DEFINED OpenCV_VERSION AND (BUILD_OPENCV_EXT OR BUILD_TEST))
    if (WIN32)
        set(OpenCV_STATIC ON)
    endif()
    find_package(OpenCV 4.9 QUIET COMPONENTS core imgproc imgcodecs)

    if(NOT OpenCV_FOUND)
        message(STATUS "OpenCV not found - disabled")
        set(BUILD_OPENCV_EXT OFF CACHE BOOL INTERNAL)
        set(BUILD_OPENCV_EXT OFF)

        if (BUILD_TEST)
            message(WARNING "Native tests need OpenCV to run - Disabling tests")
            set(BUILD_TEST OFF CACHE BOOL INTERNAL)
            set(BUILD_TEST OFF)
        endif()
    else()
        message(STATUS "Found OpenCV: ${OpenCV_INCLUDE_DIRS} (found suitable version \"${OpenCV_VERSION}\", minimum required is \"4.9\")")
        message(STATUS "OpenCV libraries: ${OpenCV_LIBRARIES}")
        include_directories(SYSTEM ${OpenCV_INCLUDE_DIRS})
    endif()
endif()

# #################################################################
# Boost preprocessor
# #################################################################
include_directories(${PROJECT_SOURCE_DIR}/external/boost/preprocessor/include)

set(MTIMGCODEC_COMMON_DEPENDENCIES "")
list(APPEND MTIMGCODEC_COMMON_DEPENDENCIES rt)
list(APPEND MTIMGCODEC_COMMON_DEPENDENCIES pthread)
list(APPEND MTIMGCODEC_COMMON_DEPENDENCIES m)
list(APPEND MTIMGCODEC_COMMON_DEPENDENCIES dl)
