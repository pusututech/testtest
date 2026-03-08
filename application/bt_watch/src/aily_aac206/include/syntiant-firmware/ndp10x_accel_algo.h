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

#ifndef NDP10X_ACCEL_ALGO_H
#define NDP10X_ACCEL_ALGO_H

#include <syntiant-firmware/ndp10x_firmware.h>
    
#ifdef __cplusplus
extern "C" {
#endif

enum ndp10x_accel_algo_constants_e {
    ACCEL_PICKUP_DETECTED = 0x01,
    ACCEL_SM_DETECTED = 0x02,
    ACCEL_TILT_DETECTED = 0x04,
    ACCEL_DT_DETECTED = 0x08,
    ACCEL_FREEFALL_DETECTED = 0x10,
    ACCEL_STEP_DETECTED = 0x20,
    ACCEL_SHAKE_DETECTED = 0x40,
    ACCEL_ANDROID_TILT_DETECTED = 0x400,
    ACCEL_FLIP_DETECTED = 0x800,
    ACCEL_ELDERFALL_DETECTED = 0x1000
};

void sensor_transformation(uint16_t *current_sample, uint8_t xy_swap,
               uint8_t x_invert, uint8_t y_invert, uint8_t z_invert);
void reset_algo_detected_flags(struct ndp10x_fw_state_s *fw_state);
void init_algo_state_structure(struct ndp10x_fw_state_s *fw_state);

int16_t convert_2scomplement_decimal(uint16_t twos_complement);
uint16_t convert_decimal_to_2scomplement(int16_t decimal);
uint8_t posterior_handler(uint8_t activation, uint8_t phwin,
                          uint8_t phbackoff, uint16_t* phwin_count,
                          uint16_t* phbackoff_count);
uint32_t ndp10x_algo_main_loop(struct ndp10x_fw_state_s *fw_state,
                          uint16_t acc_x, uint16_t acc_y, uint16_t acc_z);

#ifdef __cplusplus
}
#endif
#endif
