/*
 * SPDX-FileCopyrightText: Copyright (c) 2023 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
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

#pragma once

#include <mtimgcodec.h>

#include <pybind11/pybind11.h>

#include "backend_kind.h"
#include "backend_params.h"

namespace mtimgcodec {

namespace py = pybind11;
using namespace py::literals;

class Backend
{
  public:
    Backend();
    mtimgcodecBackendKind_t getBackendKind() { return backend_.kind; }
    void setBackendKind(mtimgcodecBackendKind_t backend_kind) { backend_.kind = backend_kind; };
    float getLoadHint() { return backend_.params.load_hint; }
    void setLoadHint(float load_hint) { backend_.params.load_hint = load_hint; };
    mtimgcodecLoadHintPolicy_t getLoadHintPolicy() { return backend_.params.load_hint_policy; }
    void setLoadHintPolicy(mtimgcodecLoadHintPolicy_t load_hint_policy) { backend_.params.load_hint_policy = load_hint_policy; };

    BackendParams getBackendParams() {
        BackendParams bp;
        bp.backend_params_ = backend_.params;
        return bp;
    }
    void setBackendParams(const BackendParams& backend_params) { backend_.params = backend_params.backend_params_; };

    static void exportToPython(py::module& m);

    mtimgcodecBackend_t backend_;
};

} // namespace mtimgcodec
