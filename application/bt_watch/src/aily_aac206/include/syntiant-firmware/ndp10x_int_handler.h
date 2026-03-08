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

#ifndef NDP10X_INT_HANDLER_H
#define NDP10X_INT_HANDLER_H

#include <syntiant-firmware/ndp10x_firmware.h>
#include <syntiant-firmware/ndp10x_mb.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief record a match in the notification ring
 *
 * @param fw_state
 * @param summary summary value for the match
 * @param tankptr tank pointer for the match
 */
void ndp10x_record_match(struct ndp10x_fw_state_s *fw_state, uint32_t summary,
                         uint32_t tankptr);

/**
 * @brief handles the dnn interrupt. This interrupt happens whenever dnn block
 * completes one inference.
 *
 * @param fw_state
 * @return true if a match was recorded (and the MATCH mbox should be sent)
 */
int ndp10x_dnn_int_handler(struct ndp10x_fw_state_s *fw_state);

/**
 * @brief handles the mailbox interrupt. This interrupt happens whenever there
 * is a new Request from host or Response from host.
 *
 * @param fw_state
 * @param opens protected mode open address ranges
 * @param cs CCM decryption state
 */
void ndp10x_mb_int_handler(struct ndp10x_fw_state_s *fw_state,
                           struct ndp10x_mb_smap_opens_s *opens,
                           struct ndp10x_ccm_state_s *cs);

/**
 * @brief perform the holding tank MSB work-around logic
 * @param fw_state
 */
void ndp10x_tank_msb_fix(struct ndp10x_fw_state_s *fw_state);

/**
 * @brief handles the freq block interrupt. This interrupt happens whenever
 * freq block is done computing filterbanks for a frame.
 * @param fw_state
 */
void ndp10x_freq_int_handler(struct ndp10x_fw_state_s *fw_state);

/**
 * @brief handles the dual timer block interrupt
 * @param fw_state
 */
void ndp10x_dualtimer_int_handler(struct ndp10x_fw_state_s *fw_state);

#ifdef __cplusplus
}
#endif
#endif
