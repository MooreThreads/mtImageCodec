# SPDX-FileCopyrightText: Copyright (c) 2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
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

set(EXT_LIBRARY_NAME mtjpeg_ext)

set(EXT_SRCS
  cuda_decoder.cpp
  hw_decoder.cpp
  cuda_encoder.cpp
  type_convert.cpp
  mtjpeg_ext.cpp
  mtjpeg_utils.cpp
  exception.cpp
)

include(CheckCXXSourceCompiles)
check_cxx_source_compiles(
  "#include <mtjpeg.h>
  int main(){
    return MTJPEG_BACKEND_LOSSLESS_JPEG;
  }"
  MTJPEG_LOSSLESS_SUPPORTED)

include(CheckCXXSymbolExists)
check_cxx_symbol_exists(mtjpegBufferDeviceResize "mtjpeg.h" MTJPEG_BUFFER_RESIZE_API)
if (MTJPEG_BUFFER_RESIZE_API)
  message("mtJPEG buffer resize API available")
  add_definitions(-DMTJPEG_BUFFER_RESIZE_API=1)
endif()

if(MTJPEG_LOSSLESS_SUPPORTED)
  message("mtJPEG lossless supported")
  add_definitions(-DMTJPEG_LOSSLESS_SUPPORTED=1)
else()
  message("mtJPEG lossless NOT supported")
  add_definitions(-DMTJPEG_LOSSLESS_SUPPORTED=0)
endif()

if(MTJPEG_LOSSLESS_SUPPORTED)
 list(APPEND EXT_SRCS lossless_decoder.cpp)
endif()
add_library(${EXT_LIBRARY_NAME}_obj OBJECT ${EXT_SRCS})
add_library(${EXT_LIBRARY_NAME} SHARED $<TARGET_OBJECTS:${EXT_LIBRARY_NAME}_obj> $<TARGET_OBJECTS:mtimgcodec_imgproc_static> ext_module.cpp)
add_library(${EXT_LIBRARY_NAME}_static STATIC $<TARGET_OBJECTS:${EXT_LIBRARY_NAME}_obj> $<TARGET_OBJECTS:mtimgcodec_imgproc_static>)

if (WITH_DYNAMIC_CUDA)
  target_link_libraries(${EXT_LIBRARY_NAME} PRIVATE dynlink_cuda)
  target_link_libraries(${EXT_LIBRARY_NAME} PRIVATE "-Wl,--exclude-libs,$<TARGET_FILE_NAME:dynlink_cuda>")
else()
  target_link_libraries(${EXT_LIBRARY_NAME} PRIVATE musa)
endif()

if(NOT WITH_DYNAMIC_MTJPEG)
  if(UNIX)
    target_link_libraries(${EXT_LIBRARY_NAME}
      PUBLIC musart_static mtjpeg_static)
  else()
    target_link_libraries(${EXT_LIBRARY_NAME}
      PUBLIC musart_static mtjpeg)
  endif()
else()
  target_link_libraries(${EXT_LIBRARY_NAME}
    PRIVATE musart dynlink_mtjpeg)
  target_link_libraries(${EXT_LIBRARY_NAME}
    PRIVATE "-Wl,--exclude-libs,$<TARGET_FILE_NAME:dynlink_mtjpeg>")
endif()

target_include_directories(${EXT_LIBRARY_NAME} PUBLIC ${MUSA_INC_PATH})
target_link_directories(${EXT_LIBRARY_NAME} PUBLIC ${MUSA_LIB_PATH})

if(UNIX)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -fPIC -fvisibility=hidden -Wl,--exclude-libs,ALL")
  target_link_libraries(${EXT_LIBRARY_NAME} PRIVATE "${MTIMGCODEC_COMMON_DEPENDENCIES}")
  target_link_libraries(${EXT_LIBRARY_NAME}_static PRIVATE "${MTIMGCODEC_COMMON_DEPENDENCIES}")

  set_target_properties(${EXT_LIBRARY_NAME} ${EXT_LIBRARY_NAME}_static PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    VERSION ${PROJECT_VERSION}
    NO_SONAME OFF)
else()
  set_target_properties(${EXT_LIBRARY_NAME} PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    VERSION ${PROJECT_VERSION}
    OUTPUT_NAME ${EXT_LIBRARY_NAME}_${PROJECT_VERSION_MAJOR}
    ARCHIVE_OUTPUT_NAME ${EXT_LIBRARY_NAME})
endif()

if(UNIX)
  install(TARGETS ${EXT_LIBRARY_NAME} ${EXT_LIBRARY_NAME}_static
    LIBRARY DESTINATION extensions NAMELINK_SKIP COMPONENT lib
    ARCHIVE COMPONENT lib
    PUBLIC_HEADER DESTINATION include COMPONENT lib
  )

else()
  install(TARGETS ${EXT_LIBRARY_NAME}
    RUNTIME DESTINATION extensions COMPONENT lib
    LIBRARY COMPONENT lib
    ARCHIVE COMPONENT lib
    PUBLIC_HEADER DESTINATION include COMPONENT lib
  )
endif()
