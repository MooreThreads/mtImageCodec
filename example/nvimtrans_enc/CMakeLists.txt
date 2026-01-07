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

set(MTIMGCODEC_EXAMPLE_ENC_NAME nvimtrans_enc)

set(MTIMGCODEC_EXAMPLE_ENC
    nvimtrans_enc.cpp
)

add_executable(${MTIMGCODEC_EXAMPLE_ENC_NAME} ${MTIMGCODEC_EXAMPLE_ENC})

target_link_libraries(${MTIMGCODEC_EXAMPLE_ENC_NAME} PUBLIC mtimgcodec musart)

#target_link_libraries(${MTIMGCODEC_EXAMPLE_ENC_NAME} PUBLIC mtpnm_ext_static)

install(TARGETS ${MTIMGCODEC_EXAMPLE_ENC_NAME}
    DESTINATION bin COMPONENT lib
)
