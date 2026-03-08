/*
 * Copyright (c) 2022 Syntiant Corp.  All rights reserved.
 * Contact at http://www.syntiant.com
 *
 * This software is available to you under a choice of one of two licenses.
 * You may choose to be licensed under the terms of the GNU General Public
 * License (GPL) Version 2, available from the file LICENSE in the main
 * directory of this source tree, or the OpenIB.org BSD license below.  Any
 * code involving Linux software will require selection of the GNU General
 * Public License (GPL) Version 2.
 *
 * OPENIB.ORG BSD LICENSE
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright
 * notice, this list of conditions and the following disclaimer in the
 * documentation and/or other materials provided with the distribution.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 	** SDK: v129 **
*/

#ifndef NDP250_DSP_FW_STATE_H_
#define NDP250_DSP_FW_STATE_H_

#ifndef __KERNEL__
#include <stdint.h>
#endif

#define NDP250_DSP_CV_DECODERS_MAX_COUNT 8

typedef struct {
    /* float should be changed to uint* /int* */
    float x0, y0, x1, y1;
} sc3_cv_box;

typedef struct {
    /* float should be changed to uint* /int* */
    float confidence;
    sc3_cv_box box;
    /* float attributes[num_attributes]; */
} ndp250_dsp_cv_posterior_object_data_t;

/* below struct is used to keep all varaibles that dsp dumps to host */
typedef struct {
    uint8_t num_objects;
    uint8_t object_size;
    uint8_t num_attributes;
    uint8_t pad;
    /* ndp250_dsp_cv_posterior_object_data_t obj_data[num_objects]; */
} ndp250_dsp_cv_posterior_data_t;

typedef struct {
    float box_scale[2];
    uint32_t receptive_field_offset[2];
    uint32_t outputs_per_region;
    uint32_t num_attributes;
    float iou_discard_threshold;
    uint32_t output_top_n;
    float confidence_temperature;
    float confidence_threshold;
    uint32_t nn_index;
} ndp250_dsp_cv_decoder_params_t;

#endif
