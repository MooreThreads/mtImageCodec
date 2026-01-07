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

DETERMINE_GCC_SYSTEM_INCLUDE_DIRS("c++" "${CMAKE_CXX_COMPILER}" "${CMAKE_CXX_FLAGS}" INFERED_COMPILER_INCLUDE)

# transform a list of paths into a list of include directives
set(DEFAULT_COMPILER_INCLUDE)
foreach(incl_dir ${INFERED_COMPILER_INCLUDE})
    set(DEFAULT_COMPILER_INCLUDE "${DEFAULT_COMPILER_INCLUDE} -I${incl_dir}")
endforeach(incl_dir)
separate_arguments(DEFAULT_COMPILER_INCLUDE UNIX_COMMAND  "${DEFAULT_COMPILER_INCLUDE}")

if (WITH_DYNAMIC_CUDA)
    set(CUDA_GENERATED_STUB "${CMAKE_CURRENT_BINARY_DIR}/dynlink_cuda_gen.cpp")
    add_custom_command(
        OUTPUT ${CUDA_GENERATED_STUB}
        COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py --unique_prefix=Cuda --
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/cuda.json" ${CUDA_GENERATED_STUB}
        "${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}/cuda.h" "-I${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}"

        # for some reason QNX fails with 'too many errors emitted' is this is not set
        "-ferror-limit=0"
        ${DEFAULT_COMPILER_INCLUDE}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py
        "${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}/cuda.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/cuda.json"
        COMMENT "Running cuda.h stub generator"
        VERBATIM)

    set_source_files_properties(${CUDA_GENERATED_STUB} PROPERTIES GENERATED TRUE)
    add_library(dynlink_cuda STATIC dynlink_cuda.cpp ${CUDA_GENERATED_STUB})

    set_target_properties(dynlink_cuda
        PROPERTIES POSITION_INDEPENDENT_CODE
        ON
        )
endif()

if(WITH_DYNAMIC_MTJPEG)
    set(MTJPEG_GENERATED_STUB "${CMAKE_CURRENT_BINARY_DIR}/dynlink_mtjpeg_gen.cpp")
    add_custom_command(
        OUTPUT ${MTJPEG_GENERATED_STUB}
        COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py --unique_prefix=Mtjpeg --
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/mtjpeg.json" ${MTJPEG_GENERATED_STUB}
        "${MTJPEG_INCLUDE}/mtjpeg.h" "-I${MTJPEG_INCLUDE}"
        # for some reason QNX fails with 'too many errors emitted' is this is not set
        "-ferror-limit=0"
        ${DEFAULT_COMPILER_INCLUDE}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py
        "${MTJPEG_INCLUDE}/mtjpeg.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/mtjpeg.json"
        COMMENT "Running mtjpeg.h stub generator"
        VERBATIM)

    set_source_files_properties(${MTJPEG_GENERATED_STUB} PROPERTIES GENERATED TRUE)
    add_library(dynlink_mtjpeg STATIC dynlink_mtjpeg.cpp ${MTJPEG_GENERATED_STUB})
    set_target_properties(dynlink_mtjpeg PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()


if(WITH_DYNAMIC_MTJPEG2K)
    set(MTJPEG2K_GENERATED_STUB "${CMAKE_CURRENT_BINARY_DIR}/dynlink_mtjpeg2k_gen.cpp")
    add_custom_command(
        OUTPUT ${MTJPEG2K_GENERATED_STUB}
        COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py --unique_prefix=Mtjpeg2k --
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/mtjpeg2k.json" ${MTJPEG2K_GENERATED_STUB}
        "${MTJPEG2K_INCLUDE}/mtjpeg2k.h" "-I${MTJPEG2K_INCLUDE}" "-I${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}"
        # for some reason QNX fails with 'too many errors emitted' is this is not set
        "-ferror-limit=0"
        ${DEFAULT_COMPILER_INCLUDE}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py
        "${MTJPEG2K_INCLUDE}/mtjpeg2k.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/mtjpeg2k.json"
        COMMENT "Running mtjpeg2k.h stub generator"
        VERBATIM)

    set_source_files_properties(${MTJPEG2K_GENERATED_STUB} PROPERTIES GENERATED TRUE)
    add_library(dynlink_mtjpeg2k STATIC dynlink_mtjpeg2k.cpp ${MTJPEG2K_GENERATED_STUB})
    set_target_properties(dynlink_mtjpeg2k PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

if(WITH_DYNAMIC_MTTIFF)
    set(MTTIFF_GENERATED_STUB "${CMAKE_CURRENT_BINARY_DIR}/dynlink_mttiff_gen.cpp")
    add_custom_command(
        OUTPUT ${MTTIFF_GENERATED_STUB}
        COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py --unique_prefix=Mttiff --
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/mttiff.json" ${MTTIFF_GENERATED_STUB}
        "${MTTIFF_INCLUDE}/mttiff.h" "-I${MTTIFF_INCLUDE}" "-I${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}"
        # for some reason QNX fails with 'too many errors emitted' is this is not set
        "-ferror-limit=0"
        ${DEFAULT_COMPILER_INCLUDE}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/stub_codegen.py
        "${MTTIFF_INCLUDE}/mttiff.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/stub_generator/mttiff.json"
        COMMENT "Running mttiff.h stub generator"
        VERBATIM)

    set_source_files_properties(${MTTIFF_GENERATED_STUB} PROPERTIES GENERATED TRUE)
    add_library(dynlink_mttiff STATIC dynlink_mttiff.cpp ${MTTIFF_GENERATED_STUB})
    set_target_properties(dynlink_mttiff PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()
