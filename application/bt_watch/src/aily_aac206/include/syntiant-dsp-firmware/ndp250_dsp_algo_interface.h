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

#ifndef NDP250_DSP_ALGO_INTERFACE_H_
#define NDP250_DSP_ALGO_INTERFACE_H_

#include <syntiant-dsp-firmware/ndp120_dsp_algo_interface.h>

#ifndef __KERNEL__
#include <stdlib.h>
#include <stdint.h>
#endif

typedef struct {
    /**< function id in DSP firmware */
    uint8_t function_id;
    /**< index of algo config area, -1 for no association */
    int8_t algo_config_id;
    /**< size of data sent to an algo */
    uint16_t size;
} ndp_dsp_algo_function_message_t;

typedef struct {
    /**< function id in DSP firmware */
    uint8_t function_id;
    /**< error from algo function */
    uint8_t error_code;
    /**< size of data sent as  from an algo */
    uint16_t size;
    /**< address of buffer for req/resp in algo */
    uint32_t buffer_address;
} ndp_dsp_algo_function_response_t;

/*
 * @brief Data representation of an algo config area
 */
typedef struct {
    uint32_t signature;                             /**< Algo area signature */
    uint16_t winstep;                               /**< winstep (in samples) */
    uint32_t power_offset;                          /**< Power offset */
    uint32_t preemphasis_exponent;                  /**< Preemphasis exponent */
    uint16_t num_filters;                           /**< Number of filter banks */
    int8_t algo_config_index;                       /**< Algo config area index */
    uint8_t secondary_validation;                   /**< Secondary validation data */
    uint8_t sampling_rate;                          /**< sampling rate */
    uint8_t pcm_width;                              /**< Number of PCM bytes/sample */
    uint8_t dbspl_measure_type;                     /**< dB SPL measurement type */
    uint8_t rsvd[3];                                /**< reserved */
    uint32_t fe_state_addr;                         /**< Internal state address */
    ndp120_dsp_algo_config_mimo_t mimo_params;      /**< MIMO configuration data */
    ndp120_dsp_algo_data_exchange_t doa_params;     /**< DOA params */
} ndp250_dsp_algo_config_t;

#endif
