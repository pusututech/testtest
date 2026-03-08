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

#ifndef NDP120_RESULTS_H
#define NDP120_RESULTS_H

#include <syntiant-dsp-firmware/ndp120_dsp_dnn.h>

#ifdef __cplusplus
extern "C" {
#endif

struct ndp120_main_state_s;

/**
 * @brief Softmax smoothing queue size
 */
enum ndp_results_constants_e {
    NDP120_RESULT_SOFTMAX_SMOOTHER_MAX_QUEUE_SIZE = 12
};

/**
 * @brief Secondary validation notification type
 */
enum ndp120_host_notification_type_e {
    NDP120_NOTIFY_SECONDARY_ONLY = 1,
    NDP120_NOTIFY_BOTH
};

/**
 * @brief Cache ISA based params needed to read results of NN
 */
struct ndp120_nn_output_cache_s {
    uint16_t activation_type;
    /**< output activation type */
    uint16_t num_entries;
    /**< Number of values present in the output layer */
    uint32_t output_coord;
    /**< data bank coordinate of the activations */
};

/**
 * @brief Represents the Softmax Smoother
 */
struct ndp120_result_softmax_smoother_s {
    uint32_t num_classes;
    uint32_t num_outputs;
    uint32_t scale_factor[NDP_DNN_MAX_OUTPUTS];
#ifdef X86_64
    uint32_t *queue_sizes;        /* pointer to queue_sizes[] */
    uint32_t *queue_curr_ptr;     /* pointer to queue_curr_ptr[] */
    uint32_t **queues;            /* pointer to pointer to queues[][] */
#else
    uint32_t queue_sizes;         /* pointer to queue_sizes[] */
    uint32_t queue_curr_ptr;      /* pointer to queue_curr_ptr[] */
    uint32_t queues;              /* pointer to pointer to queues[][] */
#endif
};

/**
 *  @Brief Represent results data corresponding to a match
 */
struct syntiant_ndp120_match_data {
    uint32_t tank_ptr;          /**< tank pointer at match */
    uint32_t summary;           /**< match summary */
    uint32_t algo_match_summary; /**< Algo match summary */
    uint32_t match_frame_count; /**< Record count of match frame */
    uint32_t match_producer;    /**< producer pointer for match */
    uint16_t total_nn;          /**< total number of NNs on the device */
    uint8_t nn_id;              /**< NN id for the match event */
    uint8_t sec_val_status;     /**< indicates secondary validation status */
    uint16_t num_classes;       /**< number of classes (# entries in output layer) of the network */
    uint16_t activation_type;   /**< activation type */
    ndp120_dsp_doa_data_t doa_data; /**< DOA data from the DSP algo */
    /** raw_strengths[]; raw strenghts are after the end of this struct */
};

#ifdef __cplusplus
}
#endif
#endif
