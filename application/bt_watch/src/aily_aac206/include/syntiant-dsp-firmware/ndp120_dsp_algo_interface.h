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

#ifndef NDP120_DSP_ALGO_INTERFACE_H_
#define NDP120_DSP_ALGO_INTERFACE_H_

#ifndef __KERNEL__
#include <stdlib.h>
#include <stdint.h>
#endif
#include <syntiant-dsp-firmware/ndp120_dsp_flow.h>

#define NDP120_AUDIO_CHANNEL_COUNT 2

#define ALGO_CONFIG_MIMO_AREA(x) \
    (ndp120_dsp_algo_config_mimo_t *) \
        ((x) + offsetof(ndp_dsp_algo_config_t, mimo_params))

/* algo config signature "SYNT" */
#define SYNTIANT_ALGO_CONFIG_SIGNATURE 0x53594E54

#define NDP_FUNC_MAX_INPUT_SLOT_COUNT 8

/**
 * @brief dB SPL measurement types
 */
typedef enum {
    NDP120_DSP_DBSPL_DEFALUT_MEASURE,
    NDP120_DSP_DBSPL_A_WEIGHTING_FAST,
    NDP120_DSP_DBSPL_A_WEIGHTING_SLOW,
    NDP120_DSP_DBSPL_C_WEIGHTING_FAST,
    NDP120_DSP_DBSPL_C_WEIGHTING_SLOW
} ndp120_dsp_dbspl_measurement_mode_t;

/**
 * @brief Algo specific error codes
 */
enum {
    NDP120_DSP_ALGO_MAX_COUNT = 8,
    NDP120_DSP_ALGO_CONFIG_MAX_COUNT = 4,
    NDP120_DSP_ALGO_CONFIG_LEN_BYTES = 256,
    NDP120_DSP_ALGO_API_VERSION = 1,
    NDP120_DSP_SENSOR_CONTROL_FUNC_NOT_IMPL = 0xE0,
    NDP120_DSP_ALGO_API_MISMATCH_ERROR = 0xF0,
    NDP120_DSP_ALGO_API_TOO_MANY_FUNC_INIT = 0xF1,
    NDP120_DSP_ALGO_API_MISSING_ALGO_CONFIG_AREA = 0xF2,
    NDP120_DSP_UNINIT_ALGO_CONFIG_INDEX = -1
};

/**
 * @brief Direction of arrival data
 */
typedef struct ndp120_dsp_doa_data_s {
    uint32_t doa[3];
    uint32_t rsvd;
} ndp120_dsp_doa_data_t;

enum ndp120_dsp_algo_data_exchange_state_e {
    /* state field bit values */
    ALGO_EXHANGE_DATA_STATE_CREATED = 0x1U
};

/**
 * @brief DOA data
 */
typedef struct {
    uint8_t size;                   /**< Size of algo exchange data */
    uint8_t state;                  /**< State of algo exchange data */
    uint8_t pad[2];                 /**< padding */
    ndp120_dsp_doa_data_t doa_data; /**< Direction of arrival data */
} ndp120_dsp_algo_data_exchange_t;

/**
 * @brief Multiple input-output configuration data
 */
typedef struct {
    uint8_t src_type;
    /**< src type for en extended flow tuple */
    uint8_t src_param;
    /**< src param */
    uint8_t src_output_slot;
    /**< slot number of the source output */
    uint8_t dst_input_slot;
    /**< slot number of destination input */
} ndp120_dsp_algo_mimo_params_t;

/**
 * @brief Multiple input output configuration data
 */
typedef struct {
    uint8_t no_of_inputs;
    /**< Number of inputs */
    uint8_t exec_type;
    /**< execution mode */
    uint16_t reserved;
    ndp120_dsp_algo_mimo_params_t data[NDP_DSP_MIMO_FLOW_INPUT_MAX_COUNT];
    /**< MIMO params data */
    uint32_t rsvd[3];
    /**< reserved */
} ndp120_dsp_algo_config_mimo_t;

/*
 * @brief Data representation of an algo config area
 */
typedef struct {
    uint32_t signature;                             /**< Algo area signature */
    uint32_t winstep;                               /**< Configured winstep (in ms) */
    uint32_t power_offset;                          /**< Power offset */
    uint32_t preemphasis_exponent;                  /**< Preemphasis exponent */
    uint16_t num_filters;                           /**< Number of filter banks */
    int8_t algo_config_index;                       /**< Algo config area index */
    uint8_t secondary_validation;                   /**< Secondary validation data */
    uint32_t rsvd;                                  /**< reserved */
    uint8_t dbspl_measure_type;                     /**< dB SPL measurement type */
    uint8_t pad[3];                                 /**< padding */
    uint32_t fe_state_addr;                         /**< Internal state address */
    ndp120_dsp_algo_config_mimo_t mimo_params;      /**< MIMO configuration data */
    ndp120_dsp_algo_data_exchange_t doa_params;     /**< DOA params */
} ndp120_dsp_algo_config_t;

#endif
