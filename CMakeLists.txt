# SPDX-FileCopyrightText: Copyright (c) 2022-2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

cmake_minimum_required(VERSION 3.18 FATAL_ERROR)

include(CMakeDependentOption)

set(MTIMGCODEC_PROJECT_NAME "mtimgcodec")
set(MTIMGCODEC_VERSION "0.5.0")

if (MTIMGCODEC_FLAVOR)
    set(MTIMGCODEC_FLAVOR "${MTIMGCODEC_FLAVOR}")  # could be nightly, weekly, etc if necessary
    set(MTIMGCODEC_FLAVOR_MINUS "-${MTIMGCODEC_FLAVOR}")  # -nightly, -weekly, etc
endif()

# Used when creating special builds
set(PROJECT_VERSION_SUFFIX "")

if (NOT ARCH)
    set(ARCH "x86_64")
endif()

if (NOT MTIMGCODEC_WHL_PLATFORM_NAME)
    if(UNIX)
        set(MTIMGCODEC_WHL_PLATFORM_NAME "manylinux2014_${ARCH}")
    else()
        set(MTIMGCODEC_WHL_PLATFORM_NAME "win_amd64")
    endif()
endif()

if(NOT BUILD_ID)
    set (BUILD_ID 0)
endif()

set(MTIMGCODEC_VERSION_WITH_BUILD "${MTIMGCODEC_VERSION}.${BUILD_ID}")
project(${MTIMGCODEC_PROJECT_NAME} VERSION ${MTIMGCODEC_VERSION} LANGUAGES CXX)

# Include custom cmake modules/scripts
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake/)

include(Utils)

if(UNIX)
    set(MTIMGCODEC_SYSTEM_NAME "${CMAKE_SYSTEM_PROCESSOR}-linux")
else()
    set(MTIMGCODEC_SYSTEM_NAME "${CMAKE_SYSTEM_PROCESSOR}-win")
endif()

set(MTIMGCODEC_BUILD_SUFFIX "musa-${MTIMGCODEC_SYSTEM_NAME}")
set(MUSA_INC_PATH            /usr/local/musa/include)
set(MUSA_LIB_PATH            /usr/local/musa/lib)

find_file(MTJPEG2K_HDR mtjpeg2k.h  PATHS ${MUSA_INC_PATH})
find_library(MTJPEG2K_LIB mtjpeg2k PATHS ${MUSA_LIB_PATH})
if (MTJPEG2K_HDR AND MTJPEG2K_LIB)
    set(MTJPEG2K_ENABLE true)
endif()

# Set a default build type if none was specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "Setting build type to 'Debug' as none was specified.")
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "" "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

if(WIN32)
  # XXX: cmake appends /MT after /MD that produces D9025 warnings about overriding flags, hence...
  string(REGEX REPLACE "/MD " "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
  string(REGEX REPLACE "/MDd " "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

option(BUILD_LIBRARY "Build library" ON)
log_option_value(BUILD_LIBRARY)
option(BUILD_TEST "Build tests" ON)
log_option_value(BUILD_TEST)
option(BUILD_SAMPLES "Build samples" ON)
log_option_value(BUILD_SAMPLES)
option(BUILD_CVCUDA_SAMPLES "Build CVCUDA samples" OFF)
log_option_value(BUILD_CVCUDA_SAMPLES)
option(BUILD_DOCS "Build documentation" OFF)
log_option_value(BUILD_DOCS)
option(BUILD_EXTENSIONS "Build extensions modules" ON)
log_option_value(BUILD_EXTENSIONS)

option(BUILD_MTJPEG_EXT "Build mtjpeg extensions module" ON)
if (MTJPEG2K_ENABLE)
    option(BUILD_MTJPEG2K_EXT "Build mtjpeg2k extensions module" ON)
else()
    option(BUILD_MTJPEG2K_EXT "Build mtjpeg2k extensions module" OFF)
endif()
option(BUILD_MTTIFF_EXT "Build mttiff extensions module" OFF)
option(BUILD_MTBMP_EXT "Build mtbmp extensions module" ON)
option(BUILD_MTPNM_EXT "Build mtpnm extensions module" ON)
option(BUILD_LIBJPEG_TURBO_EXT "Build libjpeg-turbo extensions module" ON)
option(BUILD_LIBTIFF_EXT "Build libtiff extensions module" ON)
option(BUILD_OPENCV_EXT "Build opencv extensions module" ON)

if (NOT BUILD_EXTENSIONS)
    set(BUILD_MTJPEG_EXT OFF CACHE BOOL "Disable BUILD_MTJPEG_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_MTJPEG2K_EXT OFF CACHE BOOL "Disable BUILD_MTJPEG2K_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_MTTIFF_EXT OFF CACHE BOOL "Disable BUILD_MTTIFF_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_MTBMP_EXT OFF CACHE BOOL "Disable BUILD_MTBMP_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_MTPNM_EXT OFF CACHE BOOL "Disable BUILD_MTPNM_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_LIBJPEG_TURBO_EXT OFF CACHE BOOL "Disable BUILD_LIBJPEG_TURBO_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_LIBTIFF_EXT OFF CACHE BOOL "Disable BUILD_LIBTIFF_EXT because BUILD_EXTENSIONS is disabled" FORCE)
    set(BUILD_OPENCV_EXT OFF CACHE BOOL "Disable BUILD_OPENCV_EXT because BUILD_EXTENSIONS is disabled" FORCE)
endif()
log_option_value(BUILD_MTJPEG_EXT)
log_option_value(BUILD_MTJPEG2K_EXT)
log_option_value(BUILD_MTTIFF_EXT)
log_option_value(BUILD_MTBMP_EXT)
log_option_value(BUILD_MTPNM_EXT)
log_option_value(BUILD_LIBJPEG_TURBO_EXT)
log_option_value(BUILD_LIBTIFF_EXT)
log_option_value(BUILD_OPENCV_EXT)

option(SKIP_MTTIFF_WITH_NVCOMP_TESTS "Skip mtTIFF extension tests that require nvCOMP" OFF)
if (NOT BUILD_MTTIFF_EXT)
    set(SKIP_MTTIFF_WITH_NVCOMP_TESTS ON CACHE BOOL "Enable SKIP_MTTIFF_WITH_NVCOMP_TESTS because BUILD_MTTIFF_EXT is disabled" FORCE)
endif()
log_option_value(SKIP_MTTIFF_WITH_NVCOMP_TESTS)
expose_via_preprocessor_macro(SKIP_MTTIFF_WITH_NVCOMP_TESTS)

option(BUILD_PYTHON "Build Python binding" ON)
log_option_value(BUILD_PYTHON)

option(MTIMGCODEC_COPY_LIBS_TO_PYTHON_DIR "Move mtimgcodec from install prefix to the python directory" ON)
option(BUILD_WHEEL "Build python wheel package" ON)
option(MTIMGCODEC_BUILD_DLPACK "Build dlpack from source. If disabled, it will use system installed dlpack" ON)
option(MTIMGCODEC_BUILD_PYBIND11 "Build pybind11 from source. If disabled, it will use system installed pybind11" ON)
if (NOT BUILD_PYTHON)
    set(MTIMGCODEC_COPY_LIBS_TO_PYTHON_DIR OFF CACHE BOOL "Disable MTIMGCODEC_COPY_LIBS_TO_PYTHON_DIR because BUILD_PYTHON is disabled" FORCE)
    set(BUILD_WHEEL OFF CACHE BOOL "Disable BUILD_WHEEL because BUILD_PYTHON is disabled" FORCE)
    set(MTIMGCODEC_BUILD_DLPACK OFF CACHE BOOL "Disable MTIMGCODEC_BUILD_DLPACK because BUILD_PYTHON is disabled" FORCE)
    set(MTIMGCODEC_BUILD_PYBIND11 OFF CACHE BOOL "Disable MTIMGCODEC_BUILD_PYBIND11 because BUILD_PYTHON is disabled" FORCE)
endif()
log_option_value(MTIMGCODEC_COPY_LIBS_TO_PYTHON_DIR)
log_option_value(BUILD_WHEEL)
log_option_value(MTIMGCODEC_BUILD_DLPACK)
log_option_value(MTIMGCODEC_BUILD_PYBIND11)

option(WITH_DYNAMIC_LINK "Dynamically load MUSA libs (MUSA driver, mtjpeg, mtjpeg2k) at runtime via dlopen. If disabled, link with the system libraries" ON)
option(WITH_DYNAMIC_CUDA "Dynamically loads MUSA driver at runtime (via dlopen) vs. linking with the system libs (static or shared-object)" OFF) # FIXME
option(WITH_DYNAMIC_MTJPEG "Dynamically loads mtjpeg at runtime (via dlopen) vs. linking with the system libs (static or shared-object)" ON)
option(WITH_DYNAMIC_MTJPEG2K "Dynamically loads mtjpeg2k at runtime (via dlopen) vs. linking with the system libs (static or shared-object)" ON)
option(WITH_DYNAMIC_MTTIFF "Dynamically loads mttiff at runtime (via dlopen) vs. linking with the system libs (static or shared-object)" ON)

if (NOT WITH_DYNAMIC_LINK)
    set(WITH_DYNAMIC_CUDA OFF CACHE BOOL "Disable WITH_DYNAMIC_CUDA because WITH_DYNAMIC_LINK is disabled" FORCE)
    set(WITH_DYNAMIC_MTJPEG OFF CACHE BOOL "Disable WITH_DYNAMIC_MTJPEG because WITH_DYNAMIC_LINK is disabled" FORCE)
    set(WITH_DYNAMIC_MTJPEG2K OFF CACHE BOOL "Disable WITH_DYNAMIC_MTJPEG2K because WITH_DYNAMIC_LINK is disabled" FORCE)
    set(WITH_DYNAMIC_MTTIFF OFF CACHE BOOL "Disable WITH_DYNAMIWITH_DYNAMIC_MTTIFFC_CUDA because WITH_DYNAMIC_LINK is disabled" FORCE)
else()
    if (NOT BUILD_MTJPEG_EXT)
        set(WITH_DYNAMIC_MTJPEG OFF CACHE BOOL "Disable WITH_DYNAMIC_MTJPEG because BUILD_MTJPEG_EXT is disabled" FORCE)
    endif()

    if (NOT BUILD_MTJPEG2K_EXT)
        set(WITH_DYNAMIC_MTJPEG2K OFF CACHE BOOL "Disable WITH_DYNAMIC_MTJPEG2K because BUILD_MTJPEG2K_EXT is disabled" FORCE)
    endif()

    if (NOT BUILD_MTTIFF_EXT)
        set(WITH_DYNAMIC_MTTIFF OFF CACHE BOOL "Disable WITH_DYNAMIC_MTTIFF because BUILD_MTTIFF_EXT is disabled" FORCE)
    endif()
endif()

log_option_value(WITH_DYNAMIC_CUDA)
expose_via_preprocessor_macro(WITH_DYNAMIC_CUDA)

log_option_value(WITH_DYNAMIC_MTJPEG)
expose_via_preprocessor_macro(WITH_DYNAMIC_MTJPEG)

log_option_value(WITH_DYNAMIC_MTJPEG2K)
expose_via_preprocessor_macro(WITH_DYNAMIC_MTJPEG2K)

log_option_value(WITH_DYNAMIC_MTTIFF)
expose_via_preprocessor_macro(WITH_DYNAMIC_MTTIFF)

string(TOLOWER ${CMAKE_SYSTEM_NAME} SYS_NAME)

# Introduce variables:
# * CMAKE_INSTALL_LIBDIR
# * CMAKE_INSTALL_BINDIR
# * CMAKE_INSTALL_INCLUDEDIR
if(NOT DEFINED CMAKE_INSTALL_LIBDIR)
    if(UNIX)
        set(CMAKE_INSTALL_LIBDIR "lib64")  # use lib64 instead of lib
    else()
        set(CMAKE_INSTALL_LIBDIR "lib")
    endif()
endif()
include(GNUInstallDirs)

if(WIN32)
    set(CPACK_GENERATOR "ZIP")
    if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
        set(CMAKE_INSTALL_PREFIX "C:\\Program Files\\NVIDIA mtImageCodec\\v${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}\\${CUDA_VERSION_MAJOR}" CACHE PATH "where mtImageCodec will be installed" FORCE)
    endif()
else()
    set(CPACK_GENERATOR "TGZ;DEB")

    if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
        set(CMAKE_INSTALL_PREFIX "/opt/nvidia/mtimgcodec_cuda${CUDA_VERSION_MAJOR}" CACHE PATH "where mtImageCodec will be installed" FORCE)
    endif()

    set(CPACK_COMPONENTS_GROUPING IGNORE)

    # Debian options
    set(CPACK_DEBIAN_ENABLE_COMPONENT_DEPENDS true)
    set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION ON)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS off)
    set(CPACK_DEBIAN_COMPRESSION_TYPE xz)

    # Create several .debs, one for each component
    set(CPACK_DEB_COMPONENT_INSTALL ON)

    # Archive options
    set(CPACK_ARCHIVE_THREADS 0) # use all cores
    set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
endif()

set(CPACK_PACKAGE_NAME "${PROJECT_NAME}")
set(CPACK_PACKAGE_VENDOR "NVIDIA CORPORATION")
set(CPACK_PACKAGE_CONTACT "mtImageCodec Support https://github.com/NVIDIA/mtImageCodec")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "GPU Accelerated Image Codecs library")
set(CPACK_PACKAGE_VERSION "${MTIMGCODEC_VERSION_WITH_BUILD}${PROJECT_VERSION_SUFFIX}")
set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
set(CPACK_PACKAGE_VERSION_TWEAK "${BUILD_ID}")
set(CPACK_PACKAGE_VERSION_SUFFIX "${PROJECT_VERSION_SUFFIX}")
#set(PROJECT_VERSION "${PROJECT_VERSION}${PROJECT_VERSION_SUFFIX}")
# we split the file name components with '-', so the version component can't
# have this character, let's replace it by '_'
string(REPLACE "-" "_" tmp ${CPACK_PACKAGE_VERSION})
set(MTIMGCODEC_VERSION_BUILD "${tmp}-${MTIMGCODEC_BUILD_SUFFIX}")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${MTIMGCODEC_VERSION_BUILD}")
set(CPACK_STRIP_FILES TRUE)
set(CPACK_PROJECT_CONFIG_FILE ${CMAKE_SOURCE_DIR}/cmake/Package.cmake)
set(CPACK_COMPONENTS_ALL lib tests samples)

if(UNIX)
    configure_file(cpack/ld.so.conf.in cpack/ld.so.conf @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cpack/ld.so.conf
        DESTINATION "etc/ld.so.conf.d"
        RENAME ${CPACK_PACKAGE_NAME}.conf
        COMPONENT lib)
    configure_file(cpack/debian_lib_postinst.in cpack/lib/postinst @ONLY)
    configure_file(cpack/debian_lib_prerm.in cpack/lib/prerm @ONLY)

    set(CPACK_DEBIAN_LIB_PACKAGE_CONTROL_EXTRA
        "${CMAKE_CURRENT_BINARY_DIR}/cpack/lib/postinst"
        "${CMAKE_CURRENT_BINARY_DIR}/cpack/lib/prerm")

    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6 (>= 2.3.1-6), libstdc++6 (>=6.0)")

    # as per debian convention, use the library file name
    set(CPACK_DEBIAN_LIB_PACKAGE_NAME "lib${PROJECT_NAME}")
endif()

include (CPack)


set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_BUILD_RPATH $ORIGIN)
list(APPEND CMAKE_INSTALL_RPATH $ORIGIN)

include_directories(
    ${PROJECT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/test
    )

# Find all dependencies
include(Dependencies)

add_subdirectory(external)

if(BUILD_LIBRARY)
    add_subdirectory(src)
endif()

if(BUILD_SAMPLES)
    add_subdirectory(example)
endif()

if(BUILD_PYTHON)
    if (NOT TARGET mtimgcodec_imgproc_static)
        add_subdirectory(src/imgproc)
    endif()
    add_subdirectory(python)
endif()

if(BUILD_DOCS)
    add_subdirectory(docs)
endif()

if(BUILD_TEST)
    enable_testing()
    add_subdirectory(test)
endif()

set (MTIMGCODEC_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include/)
if(BUILD_EXTENSIONS)
    add_subdirectory(extensions)
endif()

if(UNIX)
add_custom_target(coverity COMMAND ../coverity.sh
  WORKING_DIRECTORY
    ${CMAKE_CURRENT_BINARY_DIR}
  COMMENT
    "Running static analysis for mtImageCodec code with Coverity"
  VERBATIM
  )
endif()
