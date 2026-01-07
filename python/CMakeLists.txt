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

include(Utils)
include(GNUInstallDirs)


# If mtimgcodec target is not available (e.g. building only Python bindings), use
# find_package to find the mtimgcodec native library in the system
if(NOT TARGET mtimgcodec)
    find_package(mtimgcodec REQUIRED)
    add_library(mtimgcodec ALIAS mtimgcodec::mtimgcodec)
endif()

if(UNIX)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -fPIC -fvisibility=hidden")
endif()

set(PY_MTIMGCODEC_SRCS
    main.cpp
    module.cpp
    image.cpp
    decode_source.cpp
    decoder.cpp
    encoder.cpp
    decode_params.cpp
    jpeg_encode_params.cpp
    jpeg2k_encode_params.cpp
    encode_params.cpp
    color_spec.cpp
    chroma_subsampling.cpp
    jpeg2k_prog_order.cpp
    jpeg2k_bitstream_type.cpp
    error_handling.cpp
    backend_kind.cpp
    load_hint_policy.cpp
    backend_params.cpp
    backend.cpp
    dlpack_utils.cpp
    image_buffer_kind.cpp
    code_stream.cpp
    region.cpp)

if(UNIX)
    set(PY_MTIMGCODEC_IMPL_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/nvidia/mtimgcodec)
else()
    set(PY_MTIMGCODEC_IMPL_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}\\nvidia\\mtimgcodec)
endif()

if (WITH_DYNAMIC_CUDA)
    set(MUSA_DRIVER_LIB dynlink_cuda)
else()
    set(MUSA_DRIVER_LIB musa)
endif()

build_per_python_lib(mtimgcodec_python
    OUTPUT_NAME mtimgcodec_impl
    OUTPUT_DIR ${PY_MTIMGCODEC_IMPL_OUTPUT_DIR}
    PUBLIC_LIBS mtimgcodec
    PRIV_LIBS musart ${MUSA_DRIVER_LIB} $<TARGET_OBJECTS:mtimgcodec_imgproc_static>
    SRC ${PY_MTIMGCODEC_SRCS})

# Setup wheel depependencies
# Check if the variable MTIMGCODEC_FLAVOR_MINUS contains the substring "tegra"
string(FIND "${MTIMGCODEC_FLAVOR_MINUS}" "tegra" SUBSTR_INDEX)
if(SUBSTR_INDEX GREATER -1) # Contains 'tegra'
    # TODO (mtjpeg and nvcomp packages?)
    set(EXTRAS_REQUIRE "{
        'mtjpeg2k': [ 'nvidia-mtjpeg2k-tegra-cu12'],
        'mttiff': ['nvidia-mttiff-tegra-cu12'],
        'all': [
            'nvidia-mtjpeg2k-tegra-cu12',
            'nvidia-mttiff-tegra-cu12',
        ],
    }")
else()
    set(EXTRAS_REQUIRE "{
        'mtjpeg': [ 'nvidia-mtjpeg-cu${CUDA_VERSION_MAJOR}'],
        'mtjpeg2k': [ 'nvidia-mtjpeg2k-cu${CUDA_VERSION_MAJOR}'],
        'mttiff': [ 
            'nvidia-mttiff-cu${CUDA_VERSION_MAJOR}', 
            'nvidia-nvcomp-cu${CUDA_VERSION_MAJOR}'
        ],
        'all': [
            'nvidia-mtjpeg-cu${CUDA_VERSION_MAJOR}',
            'nvidia-mtjpeg2k-cu${CUDA_VERSION_MAJOR}',
            'nvidia-mttiff-cu${CUDA_VERSION_MAJOR}',
            'nvidia-nvcomp-cu${CUDA_VERSION_MAJOR}',
        ],
    }")
endif()

# TODO(janton)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/nvidia" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/")
make_directory("${CMAKE_CURRENT_BINARY_DIR}/nvidia/mtimgcodec/extensions")
configure_file("__init__.py.in" "${CMAKE_CURRENT_BINARY_DIR}/nvidia/mtimgcodec/__init__.py")
configure_file("setup.py.in" "${CMAKE_CURRENT_BINARY_DIR}/setup.py")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/MANIFEST.in" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
file(COPY "${PROJECT_SOURCE_DIR}/Acknowledgements.txt" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
file(COPY "${PROJECT_SOURCE_DIR}/LICENSE.txt" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")

if(MTIMGCODEC_COPY_LIBS_TO_PYTHON_DIR)
    add_custom_target(copy_libs_to_python_dir ALL DEPENDS mtimgcodec_python)
    add_dependencies(copy_libs_to_python_dir mtimgcodec)

    if (BUILD_MTBMP_EXT)
        add_dependencies(copy_libs_to_python_dir mtbmp_ext)
    endif()

    if (BUILD_MTPNM_EXT)
        add_dependencies(copy_libs_to_python_dir mtpnm_ext)
    endif()

    if (BUILD_MTJPEG_EXT)
        add_dependencies(copy_libs_to_python_dir mtjpeg_ext)
    endif()

    if (BUILD_MTJPEG2K_EXT)
        add_dependencies(copy_libs_to_python_dir mtjpeg2k_ext)
    endif()

    if (BUILD_MTTIFF_EXT)
        add_dependencies(copy_libs_to_python_dir mttiff_ext)
    endif()

    if(BUILD_LIBJPEG_TURBO_EXT)
        add_dependencies(copy_libs_to_python_dir libjpeg_turbo_ext)
    endif()

    if(BUILD_LIBTIFF_EXT)
        add_dependencies(copy_libs_to_python_dir libtiff_ext)
    endif()

    if(BUILD_OPENCV_EXT)
        add_dependencies(copy_libs_to_python_dir opencv_ext)
    endif()

    if(UNIX)
        add_custom_command(
            TARGET copy_libs_to_python_dir
            COMMAND cp "${PROJECT_BINARY_DIR}/src/libmtimgcodec.so.0" "${CMAKE_CURRENT_BINARY_DIR}/nvidia/mtimgcodec" &&
            cp "${PROJECT_BINARY_DIR}/extensions/*/*.so*" "${CMAKE_CURRENT_BINARY_DIR}/nvidia/mtimgcodec/extensions" &&
            cp -r "${PROJECT_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/nvidia/mtimgcodec"
        )
    else()
        string(REGEX REPLACE "/" "\\\\" PROJECT_BINARY_DIR ${PROJECT_BINARY_DIR})
        string(REGEX REPLACE "/" "\\\\" PROJECT_SOURCE_DIR ${PROJECT_SOURCE_DIR})
        string(REGEX REPLACE "/" "\\\\" CMAKE_CURRENT_BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR})
        add_custom_command(
            TARGET copy_libs_to_python_dir
            COMMAND copy "${PROJECT_BINARY_DIR}\\src\\${CMAKE_BUILD_TYPE}\\mtimgcodec_0.dll" "${CMAKE_CURRENT_BINARY_DIR}\\nvidia\\mtimgcodec" &&
            copy "${PROJECT_BINARY_DIR}\\python\\${CMAKE_BUILD_TYPE}\\*.pyd" "${CMAKE_CURRENT_BINARY_DIR}\\nvidia\\mtimgcodec" && 
            for /r  "${PROJECT_BINARY_DIR}\\extensions" %%f in \(*.dll\) do xcopy "%%f" "${CMAKE_CURRENT_BINARY_DIR}\\nvidia\\mtimgcodec\\extensions\\" /Y &&
            xcopy "${PROJECT_SOURCE_DIR}\\include\\*.*" "${CMAKE_CURRENT_BINARY_DIR}\\nvidia\\mtimgcodec\\include\\" /S /Y )
    endif()

endif(MTIMGCODEC_COPY_LIBS_TO_PYTHON_DIR)


if(BUILD_WHEEL)
    string(REGEX REPLACE "-" "_" MTIMGCODEC_FLAVOR_UNDERSCORE "${MTIMGCODEC_FLAVOR_MINUS}")
    set(WHEEL_PYTHON_TAG "py3")
    set(WHEEL_FILENAME "nvidia_mtimgcodec${MTIMGCODEC_FLAVOR_UNDERSCORE}_cu${CUDA_VERSION_MAJOR}-${MTIMGCODEC_VERSION_WITH_BUILD}-${WHEEL_PYTHON_TAG}-none-${MTIMGCODEC_WHL_PLATFORM_NAME}.whl")
    set(WHEEL_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    set(WHEEL_FILEPATH "${WHEEL_DIR}/${WHEEL_FILENAME}")

    # Note: not adding this target to ALL
    add_custom_target(wheel DEPENDS copy_libs_to_python_dir)

    if(UNIX)
        add_custom_command(
            TARGET wheel
            COMMAND ${PYTHON_EXECUTABLE} setup.py bdist_wheel
                        --verbose
                        --compression=stored
                        --python-tag=${WHEEL_PYTHON_TAG}
                        --plat-name=${MTIMGCODEC_WHL_PLATFORM_NAME}
                        --dist-dir=. &&
                    ${CMAKE_CURRENT_SOURCE_DIR}/bundle-wheel.sh ${WHEEL_FILEPATH} NO NO ${WHEEL_FILENAME} /usr/local ${WHEEL_DIR} YES
        )
    else()
        add_custom_command(
            TARGET wheel
            COMMAND ${PYTHON_EXECUTABLE} -m pip wheel --build-option --verbose --build-option --compression=stored --build-option --python-tag=${WHEEL_PYTHON_TAG} --build-option --plat-name=${MTIMGCODEC_WHL_PLATFORM_NAME} ${CMAKE_CURRENT_BINARY_DIR}
        )
    endif()
endif()
