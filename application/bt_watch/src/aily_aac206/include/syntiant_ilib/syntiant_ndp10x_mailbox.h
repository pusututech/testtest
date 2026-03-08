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
/*
 * Syntiant NDP10x SPI mailbox protocol definitions
 */
#ifndef SYNTIANT_NDP10x_MAILBOX_H
#define SYNTIANT_NDP10x_MAILBOX_H

#ifdef __cplusplus
extern "C" {
#endif

enum syntiant_ndp10x_mb_protcol_e {
    SYNTIANT_NDP10X_MB_HOST_TO_MCU_OWNER = 0x08,
    SYNTIANT_NDP10X_MB_HOST_TO_MCU_M = 0x07,
    SYNTIANT_NDP10X_MB_HOST_TO_MCU_S = 0,
    SYNTIANT_NDP10X_MB_MCU_TO_HOST_OWNER = 0x80,
    SYNTIANT_NDP10X_MB_MCU_TO_HOST_M = 0x70,
    SYNTIANT_NDP10X_MB_MCU_TO_HOST_S = 4
};

#define SYNTIANT_NDP10X_MB_HOST_TO_MCU_INSERT(m, r)                            \
    ((((m) & ~SYNTIANT_NDP10X_MB_HOST_TO_MCU_M)                                \
         ^ SYNTIANT_NDP10X_MB_HOST_TO_MCU_OWNER)                               \
        | ((r) << SYNTIANT_NDP10X_MB_HOST_TO_MCU_S))

#define SYNTIANT_NDP10X_MB_MCU_TO_HOST_INSERT(m, r)                            \
    ((((m) & ~SYNTIANT_NDP10X_MB_MCU_TO_HOST_M)                                \
         ^ SYNTIANT_NDP10X_MB_MCU_TO_HOST_OWNER)                               \
        | ((r) << SYNTIANT_NDP10X_MB_MCU_TO_HOST_S))

/* short and long request codes are numbered contiguously (for now) */
enum syntiant_ndp10x_mb_request_e {
    SYNTIANT_NDP10X_MB_REQUEST_NOP = 0x0,
    SYNTIANT_NDP10X_MB_REQUEST_CONT = 0x1,
    SYNTIANT_NDP10X_MB_REQUEST_MATCH = 0x2,
    SYNTIANT_NDP10X_MB_REQUEST_SER = 0x2,
    SYNTIANT_NDP10X_MB_REQUEST_EXTOP = 0x3,
    SYNTIANT_NDP10X_MB_REQUEST_DATA = 0x4,
    SYNTIANT_NDP10X_MB_REQUEST_MIADDR = 0x8
};
#define SYNTIANT_NDP10X_MB_M2H_REQUEST_DECODER                                 \
    {                                                                          \
        "nop", "cont", "match", "extop", "data(0)", "data(1)", "data(2)",      \
            "data(3)"                                                          \
    }
#define SYNTIANT_NDP10X_MB_H2M_REQUEST_DECODER                                 \
    {                                                                          \
        "nop", "cont", "ser", "extop", "data(0)", "data(1)", "data(2)",        \
            "data(3)", "miaddr"                                                \
    }

/* response codes (3-bit) */
enum syntiant_ndp10x_mb_response_e {
    SYNTIANT_NDP10X_MB_RESPONSE_SUCCESS = 0x0,
    SYNTIANT_NDP10X_MB_RESPONSE_CONT = SYNTIANT_NDP10X_MB_REQUEST_CONT,
    SYNTIANT_NDP10X_MB_RESPONSE_ERROR = 0x2,
    SYNTIANT_NDP10X_MB_RESPONSE_DATA = SYNTIANT_NDP10X_MB_REQUEST_DATA
};
#define SYNTIANT_NDP10X_MB_RESPONSE_DECODER                                    \
    {                                                                          \
        "success", "cont", "error", "ILLEGAL(3)", "data(0)", "data(1)",        \
            "data(2)", "data(3)"                                               \
    }

/* error codes (6-bit) */
enum syntiant_ndp10x_mb_error_e {
    SYNTIANT_NDP10X_MB_ERROR_FAIL = 0x0,
    SYNTIANT_NDP10X_MB_ERROR_UNEXPECTED = 0x1
};
#define SYNTIANT_NDP10X_MB_ERROR_DECODER                                       \
    {                                                                          \
        "fail", "unexpected"                                                   \
    }

#ifdef __cplusplus
}
#endif

#endif
