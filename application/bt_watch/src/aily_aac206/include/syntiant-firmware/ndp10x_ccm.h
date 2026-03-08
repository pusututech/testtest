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

/*
 * NOTE:
 * 1. this header file is used in the syntiant-ilib repo as an interface file
 * 2. Some compilers do not pack the structs which means they are always 32 bit
 * aligned so they are explicitly made 32 bit aligned so please follow that.
 */

#ifndef NDP10X_CCM_H
#define NDP10X_CCM_H

#ifdef __cplusplus
extern "C" {
#endif

enum ndp10x_ccm_constants_e {
    B_FLAG = 0x3b,
    C_FLAG = 0x03,
    NONCE_SIZE = 11,
    AES_BLOCK_LEN = 16
};
    
struct ndp10x_ccm_state_s {
    uint32_t nn_offset;
    uint32_t nn_left;
    uint32_t nn_state;
    uint32_t length;
    /*
     * at initialization iv_cbc[1:11] contains the nonce
     */
    uint32_t iv_cbc[AES_BLOCK_LEN / sizeof(uint32_t)];
    /*
     * at initialization data contains message integrity check (MIC) tag
     */
    uint32_t data[AES_BLOCK_LEN / sizeof(uint32_t)];
    uint32_t iv_ctr[AES_BLOCK_LEN / sizeof(uint32_t)]; /* big endian counter */
    uint32_t ctr_tag[AES_BLOCK_LEN / sizeof(uint32_t)];
};

int ndp10x_ccm_hw_init(void);
int ndp10x_ccm_secured(void);
int ndp10x_ccm_start(struct ndp10x_ccm_state_s *cs);
int ndp10x_ccm_decrypt(struct ndp10x_ccm_state_s *cs);
int ndp10x_ccm_finish(struct ndp10x_ccm_state_s *cs);

#ifdef __cplusplus
}
#endif
#endif
