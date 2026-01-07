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
#include "type_convert.h"

mtjpegOutputFormat_t mtimgcodec_to_mtjpeg_format(mtimgcodecSampleFormat_t mtimgcodec_format)
{
    switch (mtimgcodec_format) {
    case MTIMGCODEC_SAMPLEFORMAT_P_UNCHANGED:
        return MTJPEG_OUTPUT_UNCHANGED;
    case MTIMGCODEC_SAMPLEFORMAT_I_UNCHANGED:
        return MTJPEG_OUTPUT_RGBI;
    case MTIMGCODEC_SAMPLEFORMAT_P_RGB:
        return MTJPEG_OUTPUT_RGB;
    case MTIMGCODEC_SAMPLEFORMAT_I_RGB:
        return MTJPEG_OUTPUT_RGBI;
    case MTIMGCODEC_SAMPLEFORMAT_P_BGR:
        return MTJPEG_OUTPUT_BGR;
    case MTIMGCODEC_SAMPLEFORMAT_I_BGR:
        return MTJPEG_OUTPUT_BGRI;
    case MTIMGCODEC_SAMPLEFORMAT_P_Y:
        return MTJPEG_OUTPUT_Y;
    case MTIMGCODEC_SAMPLEFORMAT_P_YUV:
        return MTJPEG_OUTPUT_YUV;
    default:
        return MTJPEG_OUTPUT_UNCHANGED;
    }
}

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
mtjpegExifOrientation_t mtimgcodec_to_mtjpeg_orientation(mtimgcodecOrientation_t orientation)
{
    if (orientation.rotated == 0 && !orientation.flip_x && !orientation.flip_y) {
        return MTJPEG_ORIENTATION_NORMAL;
    } else if (orientation.rotated == 0 && orientation.flip_x && !orientation.flip_y) {
        return MTJPEG_ORIENTATION_FLIP_HORIZONTAL;
    } else if (orientation.rotated == 180 && !orientation.flip_x && !orientation.flip_y) {
        return MTJPEG_ORIENTATION_ROTATE_180;
    } else if (orientation.rotated == 0 && !orientation.flip_x && orientation.flip_y) {
        return MTJPEG_ORIENTATION_FLIP_VERTICAL;
    } else if (orientation.rotated == 90 && !orientation.flip_x && orientation.flip_y) {
        return MTJPEG_ORIENTATION_TRANSPOSE;
    } else if (orientation.rotated == 270 && !orientation.flip_x && !orientation.flip_y) {
        return MTJPEG_ORIENTATION_ROTATE_90;
    } else if (orientation.rotated == 270 && !orientation.flip_x && orientation.flip_y) {
        return MTJPEG_ORIENTATION_TRANSVERSE;
    } else if (orientation.rotated == 90 && !orientation.flip_x && !orientation.flip_y) {
        return MTJPEG_ORIENTATION_ROTATE_270;
    } else {
        return MTJPEG_ORIENTATION_UNKNOWN;
    }
}
#endif

mtjpegChromaSubsampling_t mtimgcodec_to_mtjpeg_css(mtimgcodecChromaSubsampling_t mtimgcodec_css)
{
    switch (mtimgcodec_css) {
    case MTIMGCODEC_SAMPLING_UNSUPPORTED:
        return MTJPEG_CSS_UNKNOWN;
    case MTIMGCODEC_SAMPLING_444:
        return MTJPEG_CSS_444;
    case MTIMGCODEC_SAMPLING_422:
        return MTJPEG_CSS_422;
    case MTIMGCODEC_SAMPLING_420:
        return MTJPEG_CSS_420;
    case MTIMGCODEC_SAMPLING_440:
        return MTJPEG_CSS_440;
    case MTIMGCODEC_SAMPLING_411:
        return MTJPEG_CSS_411;
    case MTIMGCODEC_SAMPLING_410:
        return MTJPEG_CSS_410;
    case MTIMGCODEC_SAMPLING_GRAY:
        return MTJPEG_CSS_GRAY;
    case MTIMGCODEC_SAMPLING_410V:
        return MTJPEG_CSS_410V;
    default:
        return MTJPEG_CSS_UNKNOWN;
    }
}

mtjpegJpegEncoding_t mtimgcodec_to_mtjpeg_encoding(mtimgcodecJpegEncoding_t mtimgcodec_encoding)
{
    switch (mtimgcodec_encoding) {
    case MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT:
        return MTJPEG_ENCODING_BASELINE_DCT;
    case MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN:
        return MTJPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN;
    case MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN:
        return MTJPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN;
    default:
        return MTJPEG_ENCODING_UNKNOWN;
    }
}

mtimgcodecJpegEncoding_t mtjpeg_to_mtimgcodec_encoding(mtjpegJpegEncoding_t mtjpeg_encoding)
{
    switch (mtjpeg_encoding) {
    case MTJPEG_ENCODING_BASELINE_DCT:
        return MTIMGCODEC_JPEG_ENCODING_BASELINE_DCT;
    case MTJPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN:
        return MTIMGCODEC_JPEG_ENCODING_EXTENDED_SEQUENTIAL_DCT_HUFFMAN;
    case MTJPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN:
        return MTIMGCODEC_JPEG_ENCODING_PROGRESSIVE_DCT_HUFFMAN;
    default:
        return MTIMGCODEC_JPEG_ENCODING_UNKNOWN;
    }
}

mtimgcodecSampleDataType_t precision_to_sample_type(int precision)
{
    return precision == 8 ? MTIMGCODEC_SAMPLE_DATA_TYPE_UINT8 : MTIMGCODEC_SAMPLE_DATA_TYPE_UNSUPPORTED;
}

mtimgcodecChromaSubsampling_t mtjpeg_to_mtimgcodec_css(mtjpegChromaSubsampling_t mtjpeg_css)
{
    switch (mtjpeg_css) {
    case MTJPEG_CSS_UNKNOWN:
        return MTIMGCODEC_SAMPLING_NONE;
    case MTJPEG_CSS_444:
        return MTIMGCODEC_SAMPLING_444;
    case MTJPEG_CSS_422:
        return MTIMGCODEC_SAMPLING_422;
    case MTJPEG_CSS_420:
        return MTIMGCODEC_SAMPLING_420;
    case MTJPEG_CSS_440:
        return MTIMGCODEC_SAMPLING_440;
    case MTJPEG_CSS_411:
        return MTIMGCODEC_SAMPLING_411;
    case MTJPEG_CSS_410:
        return MTIMGCODEC_SAMPLING_410;
    case MTJPEG_CSS_GRAY:
        return MTIMGCODEC_SAMPLING_GRAY;
    case MTJPEG_CSS_410V:
        return MTIMGCODEC_SAMPLING_410V;
    default:
        return MTIMGCODEC_SAMPLING_UNSUPPORTED;
    }
}

#if (MTJPEG_VER_MAJOR >= 1 && MTJPEG_VER_MINOR >= 6)
mtimgcodecOrientation_t exif_to_mtimgcodec_orientation(mtjpegExifOrientation_t exif_orientation)
{
    switch (exif_orientation) {
    case MTJPEG_ORIENTATION_NORMAL:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, false, false};
    case MTJPEG_ORIENTATION_FLIP_HORIZONTAL:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, true, false};
    case MTJPEG_ORIENTATION_ROTATE_180:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 180, false, false};
    case MTJPEG_ORIENTATION_FLIP_VERTICAL:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, false, true};
    case MTJPEG_ORIENTATION_TRANSPOSE:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 90, false, true};
    case MTJPEG_ORIENTATION_ROTATE_90:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 270, false, false};
    case MTJPEG_ORIENTATION_TRANSVERSE:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 270, false, true};
    case MTJPEG_ORIENTATION_ROTATE_270:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 90, false, false};
    default:
        return {MTIMGCODEC_STRUCTURE_TYPE_ORIENTATION, sizeof(mtimgcodecOrientation_t), nullptr, 0, false, false};
    }
}
#endif
