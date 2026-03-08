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

#ifndef NDP10X_SMAP_H
#define NDP10X_SMAP_H

#ifdef __cplusplus
extern "C" {
#endif
    
/**
 * @brief defines the host <-> MCU communcation area for secured
 *  MCU access protocol (SMAP).
 *
 * These definitions are used by multiple different firmware images
 * and should (practically) never be changed.
 *
 */
enum ndp10x_fw_smap_region_constants_e {
    NDP10X_FW_SMAP_BASE = 0x20017c00, /* host <-> fw communication */
    NDP10X_FW_SMAP_SIZE = 0x400,
    NDP10X_FW_SMAP_CONTROL_SIZE = 8,
    NDP10X_FW_SMAP_DATA_SIZE = NDP10X_FW_SMAP_SIZE - NDP10X_FW_SMAP_CONTROL_SIZE
};

/* host <-> fw communication structures */
enum ndp10x_fw_smap_e {
    NDP10X_FW_SMAP_CONTROL_RUN_M = 0x1,
    NDP10X_FW_SMAP_CONTROL_OP_S = 1,
    NDP10X_FW_SMAP_CONTROL_OP_M = 0x3 << NDP10X_FW_SMAP_CONTROL_OP_S,
    NDP10X_FW_SMAP_CONTROL_OP_READ = 0,
    NDP10X_FW_SMAP_CONTROL_OP_WRITE = 1,
    NDP10X_FW_SMAP_CONTROL_OP_LOAD = 2,
    NDP10X_FW_SMAP_CONTROL_STATUS_S = 3,
    NDP10X_FW_SMAP_CONTROL_STATUS_M = 0x7 << NDP10X_FW_SMAP_CONTROL_STATUS_S,
    NDP10X_FW_SMAP_CONTROL_STATUS_SUCCESS = 0,
    NDP10X_FW_SMAP_CONTROL_STATUS_UNSUP = 1,
    NDP10X_FW_SMAP_CONTROL_STATUS_ACCESS = 2,
    NDP10X_FW_SMAP_CONTROL_STATUS_SIZE = 3,
    NDP10X_FW_SMAP_CONTROL_STATUS_AES = 4,
    NDP10X_FW_SMAP_CONTROL_STATUS_MORE = 5,
    NDP10X_FW_SMAP_CONTROL_STATUS_FAIL = 6,
    NDP10X_FW_SMAP_CONTROL_LEN_S = 16,
    NDP10X_FW_SMAP_CONTROL_LEN_M = 0x3ff << NDP10X_FW_SMAP_CONTROL_LEN_S
};
    
struct ndp10x_fw_smap_s {
    uint32_t control;
    uint32_t address;
    uint32_t data[1];
};

#ifdef __cplusplus
}
#endif
#endif
