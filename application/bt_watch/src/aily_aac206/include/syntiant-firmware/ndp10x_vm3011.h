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

#ifndef NDP10X_VM3011_H
#define NDP10X_VM3011_H

#include <syntiant-firmware/ndp10x_firmware.h>
    
#ifdef __cplusplus
extern "C" {
#endif

int ndp10x_vm3011_driver(struct ndp10x_fw_state_s *fw_state,
                             int sensor_number, int cause);

void
ndp10x_vm3011_timed_spl_check(struct ndp10x_fw_state_s *fw_state,
 int sensor_number, uint8_t p_auto_adj, uint8_t p_auto_adj_int);

void ndp10x_vm3011_set_threshold(struct ndp10x_fw_state_s *fw_state,
 uint32_t address, uint8_t threshold);

uint8_t ndp10x_vm3011_get_spl(struct ndp10x_fw_state_s *fw_state,
     uint32_t address, int sensor_number);

void ndp10x_vm3011_dnn(struct ndp10x_fw_state_s *fw_state, 
    volatile struct ndp_fw_sensor_configuration_s *sensor,
    uint32_t *state, uint32_t *timeout,
    int sensor_number, uint32_t address, uint32_t *clear_sum);

void
ndp10x_vm3011_set_pga_max_gain(struct ndp10x_fw_state_s * fw_state,
 uint32_t address, uint8_t max_pga_gain);

#ifdef __cplusplus
}
#endif
#endif
