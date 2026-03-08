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

#ifndef NDP10X_PH_H
#define NDP10X_PH_H

#include <syntiant-firmware/ndp10x_firmware.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief initializes the Softmax smoother from posterior handler params.
 *
 * @param ph_params Posterior Handler params
 * @param lengths smoothing queue lengths
 */
void ndp10x_ph_get_smoother_queue_lengths(struct ndp10x_ph_params_s *ph_params,
                                          uint8_t *lengths);

/**
 * @brief process a new frame result and picks a winner
 *
 * @param ph_state posterior handler state
 * @param result smoother and softmax result state
 * @param tankptr current holding tank pointer
 */
void ndp10x_ph_process_frame(struct ndp10x_ph_state_s *ph_state,
                             struct ndp10x_result_s *result, uint32_t tankptr);

#ifdef __cplusplus
}
#endif
#endif
