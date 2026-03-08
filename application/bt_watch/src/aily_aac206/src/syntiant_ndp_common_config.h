/*
 * Copyright (c) 2024 Syntiant Corp.  All rights reserved.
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

#ifndef SYNTIANT_NDP_COMMON_CONFIG_H
#define SYNTIANT_NDP_COMMON_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <syntiant_ilib/syntiant_ndp_driver.h>

int syntiant_serial_transfer_no_sync(
    struct syntiant_ndp_device_s *ndp,
    unsigned int ifc_type,
    unsigned int ifc_addr,
    uint8_t *out,
    unsigned int outlen,
    uint8_t *in,
    unsigned int inlen,
    int continue_);

int syntiant_ndp120_alloc_algo_config_area_no_sync(
    struct syntiant_ndp_device_s *ndp,
    uint32_t algo_config_idx, uint32_t size);

int syntiant_ndp_set_get_dnn_run_delay_no_sync(
    struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule,
    syntiant_ndp120_flow_src_type_t src_type,
    uint32_t *delay, uint32_t set);

int syntiant_ndp_set_get_dnn_run_delay(
    struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule,
    syntiant_ndp120_flow_src_type_t src_type,
    uint32_t *delay,
    uint32_t set);

int syntiant_ndp_secure_get_dsp_flow(
    struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *flow_setup);

void syntiant_ndp_dsp_flow_setup_dump(
    ndp_dsp_data_flow_setup_t *setup);

int syntiant_ndp_dsp_flow_setup_get(
    struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *setup);

int syntiant_ndp_dsp_flow_setup_apply(
    struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *setup);

int syntiant_ndp_dsp_flow_setup_get_rules(
    struct syntiant_ndp_device_s *ndp,
    unsigned int flowset_id,
    ndp_dsp_data_flow_setup_t *filtered_flow_setup);

int syntiant_ndp_dsp_flow_setup_del_rule(
    ndp_dsp_data_flow_setup_t *setup,
    const ndp_dsp_data_flow_rule_t *rule, int src_type);

int syntiant_ndp_dsp_flow_setup_reset(
    ndp_dsp_data_flow_setup_t *setup);

int syntiant_ndp_dsp_flow_setup_add_rule(
    ndp_dsp_data_flow_setup_t *setup,
    const ndp_dsp_data_flow_rule_t *rule, int src_type);

int syntiant_ndp_set_get_input_size(
    struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule,
    syntiant_ndp120_flow_src_type_t src_type,
    uint32_t *input_size,
    uint32_t set);

int syntiant_ndp_secure_get_dsp_flow(
    struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *flow_setup);

int syntiant_ndp_add_flow_input(
    struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule,
    ndp120_dsp_algo_mimo_params_t *input_data,
    uint8_t input_count);

int syntiant_ndp120_read_write_algo_config_no_sync(
    struct syntiant_ndp_device_s *ndp,
    unsigned int index,
    unsigned int offset,
    void *data,
    unsigned int size,
    int read);

#ifdef __cplusplus
}
#endif

#endif

