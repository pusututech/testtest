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

#pragma once

#ifndef NDP250_DSP_DNN_H_
#define NDP250_DSP_DNN_H_

#include <syntiant-dsp-firmware/ndp120_dsp_dnn.h>

/**
 * @brief Constants used by DSP & MCU firmwares.
 * They should be multiple of 4.
 * */
enum ndp250_dnn_constants_e {
    NDP250_DNN_MAX_NUM_NETWORKS = 8,   /* max number of networks */
    NDP250_DNN_MAX_NUM_SUBGRAPHS = 8,  /* max number of subgraphs per network */
    NDP250_DNN_MAX_NUM_INPUTS = 4,     /* max number of inputs per subgraph */
    NDP250_DNN_MAX_NUM_OUTPUTS = 4     /* max number of outputs per subgraph */

    /* NOTE: NDP250 networks are distinct from subgraphs */
};

#define SC3_DNN_MEMORY_MASK              (0xFFFU)

#ifdef NDP250
#define NDP_DNN_MAX_NUM_NETWORKS   NDP250_DNN_MAX_NUM_NETWORKS
#define NDP_DNN_MAX_NUM_SUBGRAPHS  NDP250_DNN_MAX_NUM_SUBGRAPHS
#define NDP_DNN_MAX_NUM_INPUTS     NDP250_DNN_MAX_NUM_INPUTS
#define NDP_DNN_MAX_NUM_OUTPUTS    NDP250_DNN_MAX_NUM_OUTPUTS
#endif

/**
 * @brief Stores all the results collected for ndp250
 */
typedef struct ndp250_dnn_result_s {
    ndp120_dnn_result_t base;
    uint32_t cv_posterior_info_ptr;
} ndp250_dnn_result_t;

#endif

