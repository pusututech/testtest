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

#ifndef NDP10X_ACCEL_H
#define NDP10X_ACCEL_H

#include <syntiant-firmware/ndp10x_firmware.h>
    
#ifdef __cplusplus
extern "C" {
#endif

enum ndp10x_accel_constants_e {
    KX120_INT_SRC_REG = 0x13,
    KX120_INT_REL_REG = 0x17,
    KX120_INT_STATUS_BIT = 0x10,
    KX120_DRDY_INT = 0x10,
    KX120_XOUT_L_REG = 0x06,
    MC3419_INT_STATUS_REG = 0x14,
    MC3419_ACQ_INT_BIT = 0x80,
    MC3419_XOUT_L_REG = 0x0d,
};

uint32_t ndp10x_accel_get_and_process_data(struct ndp10x_fw_state_s *fw_state,
                      struct ndp_fw_serial_s *serial, unsigned int address,
                      int sensor_number);
int ndp10x_accel_process_interrupt(struct ndp10x_fw_state_s *fw_state,
                               struct ndp_fw_serial_s *serial,
                               unsigned int address, int sensor_number);
#ifdef __cplusplus
}
#endif
#endif
