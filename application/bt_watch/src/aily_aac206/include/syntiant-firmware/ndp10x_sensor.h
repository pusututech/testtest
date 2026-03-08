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

#ifndef NDP10X_SENSOR_H
#define NDP10X_SENSOR_H

#include <syntiant-firmware/ndp10x_firmware.h>

#ifdef __cplusplus
extern "C" {
#endif

/* process GPIO interrupts (for sensor drivers) */
int ndp10x_sensor_int(uint32_t gpios, uint32_t *ints,
                      struct ndp10x_fw_state_s *fw_state);

/* process DNN completions (for sensor drivers) */
int ndp10x_sensor_dnn(struct ndp10x_fw_state_s *fw_state);

/* process MCU timer interrupt (for sensor drivers) */
void ndp10x_sensor_timer(struct ndp10x_fw_state_s *fw_state, int timer);

/* convenience function to record a match in the results ring */
void ndp10x_sensor_record_match(struct ndp10x_fw_state_s *fw_state,
                                uint32_t match_id);

/* FIFO emulator for DNN static input vector */
void ndp10x_sensor_invec_push(struct ndp10x_fw_state_s *fw_state, uint8_t *new,
                              int newlen);

/* reset the static input vector */
void ndp10x_sensor_invec_reset(void);

/* true if NDP is configured for bit-bang I2S interface to run the DNN */
int ndp10x_sensor_dnn_manual(struct ndp10x_fw_state_s *fw_state);

/* bit-bang I2S interface for 4 bytes to run the DNN */
void ndp10x_sensor_dnn_manual_run(struct ndp10x_fw_state_s *fw_state);

#ifdef __cplusplus
}
#endif
#endif
