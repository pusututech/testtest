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
#ifndef NDP250_DSP_FLOW_H_
#define NDP250_DSP_FLOW_H_

#include <syntiant-dsp-firmware/ndp120_dsp_flow.h>
/**
 * @brief Flow rule structure
 */
typedef struct {
    uint8_t src_param;
    /**< source of a flow tuple */
    uint8_t dst_param;
    /**< destination of a flow tuple */
    uint8_t dst_type;
    /**< destination type (@syntiant_ndp120_flow_dst_type_t) of a flow tuple */
    int8_t  algo_config_index; /* -1 means "none" */
    /**< Index of a function's config/scratch area, if any */
    uint8_t set_id;
    /**< Flowset id of this flow tuple */
    uint8_t algo_exec_property;
    /**< Specifies algo exec property */
    uint8_t priority;
    /**< execution priority*/
    uint8_t rsvd;
} ndp250_dsp_data_flow_rule_t;

/**
 * @brief Flow setup data arrays
 */
typedef struct {
    ndp250_dsp_data_flow_rule_t src_pcm_audio[NDP120_PCM_DATA_FLOW_RULE_MAX];
    ndp250_dsp_data_flow_rule_t src_function[NDP120_FUNC_DATA_FLOW_RULE_MAX];
    ndp250_dsp_data_flow_rule_t src_nn[NDP120_NN_DATA_FLOW_RULE_MAX];
    ndp250_dsp_data_flow_rule_t src_mcu[NDP120_MCU_DATA_FLOW_RULE_MAX];
    ndp250_dsp_data_flow_rule_t src_sensor[NDP120_SENSOR_DATA_FLOW_RULE_MAX];
} ndp250_dsp_data_flow_setup_t;

#endif  /* NDP250_DSP_FLOW_H_ */
