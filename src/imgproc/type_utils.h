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

#pragma once

#include <cassert>
#include <type_traits>
#include "mtimgcodec.h"

namespace mtimgcodec {

constexpr size_t TypeSize(mtimgcodecSampleDataType_t type)
{
    return static_cast<size_t>(type) >> (8 + 3);
}

constexpr bool IsFloatingPoint(mtimgcodecSampleDataType_t type)
{
    switch (type) {
    case MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT32:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT64:
        return true;
    default:
        return false;
    }
}

constexpr bool IsIntegral(mtimgcodecSampleDataType_t type)
{
    switch (type) {
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT32:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT64:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT8:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT16:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT32:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT64:
        return true;
    default:
        return false;
    }
}

constexpr bool IsSigned(mtimgcodecSampleDataType_t type)
{
    switch (type) {
    case MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT32:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT64:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT8:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT16:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT32:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_INT64:
        return true;
    default:
        return false;
    }
}

constexpr bool IsUnsigned(mtimgcodecSampleDataType_t type)
{
    switch (type) {
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT32:
    case MTIMGCODEC_SAMPLE_DATA_TYPE_UINT64:
        return true;
    default:
        return false;
    }
}

inline int PositiveBits(mtimgcodecSampleDataType_t dtype)
{
    assert(IsIntegral(dtype));
    int positive_bits = 8 * TypeSize(dtype) - IsSigned(dtype);
    return positive_bits;
}

/**
 * @brief Expected maximum value for a given type
 */
inline double MaxValue(mtimgcodecSampleDataType_t dtype)
{
    if (!IsIntegral(dtype))
        return 1.0;
    return (uint64_t(1) << PositiveBits(dtype)) - 1;
}

inline int ActualPrecision(int precision, mtimgcodecSampleDataType_t dtype)
{
    assert(precision <= PositiveBits(dtype));
    return precision == 0 ? PositiveBits(dtype) : precision;
}

/**
 * @brief Whether given precision needs scaling to use the full width of the type
 */
inline bool NeedDynamicRangeScaling(int precision, mtimgcodecSampleDataType_t dtype)
{
    return PositiveBits(dtype) != ActualPrecision(precision, dtype);
}

/**
 * @brief Whether given precision needs scaling to convert from one precision/dtype to another
 */
inline bool NeedDynamicRangeScaling(
    int out_precision, mtimgcodecSampleDataType_t out_dtype, int in_precision, mtimgcodecSampleDataType_t in_dtype)
{
    if (out_dtype == in_dtype && ActualPrecision(out_precision, out_dtype) == ActualPrecision(in_precision, in_dtype))
        return false;
    return NeedDynamicRangeScaling(in_precision, in_dtype) || NeedDynamicRangeScaling(out_precision, out_dtype);
}

/**
 * @brief Dynamic range multiplier to apply when precision is lower than the
 *        width of the data type
 */
inline double DynamicRangeMultiplier(int precision, mtimgcodecSampleDataType_t dtype)
{
    double input_max_value = (uint64_t(1) << ActualPrecision(precision, dtype)) - 1;
    return MaxValue(dtype) / input_max_value;
}

/**
 * @brief Dynamic range multiplier to apply when precision is lower than the
 *        width of the data type on either the input or output data type
 */
inline double DynamicRangeMultiplier(
    int out_precision, mtimgcodecSampleDataType_t out_dtype, int in_precision, mtimgcodecSampleDataType_t in_dtype)
{
    return DynamicRangeMultiplier(in_precision, in_dtype) / DynamicRangeMultiplier(out_precision, out_dtype);
}

template <mtimgcodecSampleDataType_t id>
struct id2type_helper;

/**
 * @brief Compile-time mapping from a type to mtimgcodecSampleDataType_t
 *
 * @note If your compiler complains, that "Use of class template `type2id`
 * requires template arguments", include `static_swtich.h` is your file.
 */
template <typename data_type>
struct type2id;

/**
 * @brief Compile-time mapping from mtimgcodecSampleDataType_t to a type
 */
template <mtimgcodecSampleDataType_t id>
using id2type = typename id2type_helper<id>::type;

#define MTIMGCODEC_STATIC_TYPE_MAPPING(data_type, id)\
template <>\
struct type2id<data_type> : std::integral_constant<mtimgcodecSampleDataType_t, id> {};\
template <>\
struct id2type_helper<id> { using type = data_type; };


MTIMGCODEC_STATIC_TYPE_MAPPING(int8_t, MTIMGCODEC_SAMPLE_DATA_TYPE_INT8);
MTIMGCODEC_STATIC_TYPE_MAPPING(uint8_t, MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8);
MTIMGCODEC_STATIC_TYPE_MAPPING(int16_t, MTIMGCODEC_SAMPLE_DATA_TYPE_INT16);
MTIMGCODEC_STATIC_TYPE_MAPPING(uint16_t, MTIMGCODEC_SAMPLE_DATA_TYPE_UINT16);
MTIMGCODEC_STATIC_TYPE_MAPPING(int32_t, MTIMGCODEC_SAMPLE_DATA_TYPE_INT32);
MTIMGCODEC_STATIC_TYPE_MAPPING(uint32_t, MTIMGCODEC_SAMPLE_DATA_TYPE_UINT32);
MTIMGCODEC_STATIC_TYPE_MAPPING(int64_t, MTIMGCODEC_SAMPLE_DATA_TYPE_INT64);
MTIMGCODEC_STATIC_TYPE_MAPPING(uint64_t, MTIMGCODEC_SAMPLE_DATA_TYPE_UINT64);
// MTIMGCODEC_STATIC_TYPE_MAPPING(float16, MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT16);
MTIMGCODEC_STATIC_TYPE_MAPPING(float, MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT32);
MTIMGCODEC_STATIC_TYPE_MAPPING(double, MTIMGCODEC_SAMPLE_DATA_TYPE_FLOAT64);

}  // namespace mtimgcodec