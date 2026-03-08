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

#ifndef NDP10X_AGC_H
#define NDP10X_AGC_H

#include <syntiant-firmware/ndp10x_firmware.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief initializes the agc state.
 *
 * @param astate agc state object
 */
void ndp10x_agc_state_init(struct ndp10x_fw_state_s *fw_state,
                           struct ndp10x_agc_state_s *astate);

/**
 * @brief process a new frames & adjusts the mic gain based on stats from new
 * frame.
 *
 * @param astate agc state object
 *
 * @return 8-bit SNR estimation
 */
uint32_t ndp10x_agc_process_new_frame(struct ndp10x_fw_state_s *fw_state,
                                      struct ndp10x_agc_state_s *astate);

/**
 * @brief Track noise level breaching threshold value for "noise_threshold_win"
 * number of consecutive windows.
 *
 * @param astate agc state object
 *
 * @return 8-bit noise level for reporting it to the host, else send 0.
 */
uint8_t ndp10x_process_noise_level(struct ndp10x_fw_state_s *fw_state,
                                   struct ndp10x_agc_state_s *agc);

#ifdef __cplusplus
}
#endif

#endif
