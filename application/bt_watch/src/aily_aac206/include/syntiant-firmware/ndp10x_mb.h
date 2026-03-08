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

#ifndef NDP10X_MB_H
#define NDP10X_MB_H

#include <syntiant-firmware/ndp10x_firmware.h>
#include <syntiant-firmware/ndp10x_ccm.h>

#ifdef __cplusplus
extern "C" {
#endif

struct ndp10x_mb_smap_interval_s {
    uint32_t lo;
    uint32_t hi;
};
    
struct ndp10x_mb_smap_opens_s {
    int nwrite_opens;
    struct ndp10x_mb_smap_interval_s *write_opens;
    int nread_opens;
    struct ndp10x_mb_smap_interval_s *read_opens;
};

/**
 * @brief Handles M2H responses & H2M requests.
 *
 * @param mb_state NDP10X firmware mailbox state object
 * @param opens protected mode open address ranges
 */
void ndp10x_mb_respond(struct ndp10x_mb_state_s *mb_state,
                       struct ndp10x_mb_smap_opens_s *opens,
                       struct ndp10x_ccm_state_s *cs);

/**
 * @brief Sends a M2H request to host
 *
 * @param mb_state NDP10X firmware mailbox state object
 * @param req Request to be sent to Host
 */
void ndp10x_mb_send_m2h_request(struct ndp10x_fw_state_s *fw_state, uint8_t req);

/**
 * @brief Send a MATCH request to host
 *
 * @param mb_state  NDP10X firmware mailbox state object
 */
void ndp10x_mb_send_match(struct ndp10x_fw_state_s *fw_state);

#ifdef __cplusplus
}
#endif

#endif
