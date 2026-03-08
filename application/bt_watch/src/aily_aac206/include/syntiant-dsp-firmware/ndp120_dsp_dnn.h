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

#ifndef NDP120_DSP_DNN_H_
#define NDP120_DSP_DNN_H_

#ifndef __KERNEL__
#include <stdint.h>
#endif

#include <syntiant-dsp-firmware/ndp120_dsp_algo_interface.h>

/**
 * @brief Constants used by DSP & MCU firmwares.
 * They should be multiple of 4.
 * */
enum ndp120_dnn_metadata_constants_e {
    NDP120_DNN_MAX_NUM_NETWORKS = 8,  /**< max number of networks */
    NDP120_DNN_MAX_NUM_SUBGRAPHS = 8, /**< max number of subgraphs per network */
    NDP120_DNN_MAX_NUM_INPUTS = 4,    /**< max number of inputs per subgraph */
    NDP120_DNN_MAX_NUM_OUTPUTS = 4,   /**< max number of outputs per subgraph */
    NDP120_MAX_DNN_ASSIST_CNTS = 20   /**< max number of DNN assist info */
};
/**
 * @brief Maximum bumber of classifications labels
 */
enum ndp120_dnn_result_constants_e {
    NDP120_DNN_RESULT_MAX_NUM_CLASSES = 32
};

#ifndef NDP250
#define NDP_DNN_MAX_NUM_NETWORKS   NDP120_DNN_MAX_NUM_NETWORKS
#define NDP_DNN_MAX_NUM_SUBGRAPHS  NDP120_DNN_MAX_NUM_SUBGRAPHS
#define NDP_DNN_MAX_NUM_INPUTS     NDP120_DNN_MAX_NUM_INPUTS
#define NDP_DNN_MAX_NUM_OUTPUTS    NDP120_DNN_MAX_NUM_OUTPUTS
#endif

/**
 * @brief Represents shape of tensor.
 * @note This struct is shared with packager & ilib.
 */
typedef struct ndp120_dnn_tensor_shape_s {
    uint32_t x;
    uint32_t y;
    uint32_t z;
} ndp120_dnn_tensor_shape_t;

/**
 * @brief Stores cache instructions for a layer.
 * @note This struct is shared with packager  & ilib
 *
 */
typedef struct ndp120_dnn_layer_cache_inst_s {
    uint32_t input_base_coord_max;
    uint32_t output_base_coord_max;
    uint32_t input_base_coord_add;
    uint16_t input_offset_add;
    uint16_t input_offset_max;
    uint16_t output_base_coord_add;
    uint16_t output_base_coord_stride;
} ndp120_dnn_layer_cache_inst_t;

/**
 * @brief struct representing each subgraph
 * @note shared with packager & ilib.
 */
typedef struct ndp120_dnn_network_metadata_s {
    uint8_t num_layers;
    uint8_t num_inputs;
    uint8_t num_outputs;
    uint8_t is_cached;
    /* layers[], inputs[], outputs[], cache_instructions[]
     * are at calculated offsets after the end of this struct.
     * NOTE: cache_instructions[] must be 4 byte aligned */
} ndp120_dnn_network_metadata_t;

/**
 * @brief NN execution modes
 */
enum ndp_dnn_mode_constants_e {
    NDP_DNN_MODE_TIME_SERIES = 0,   /**< time series */
    NDP_DNN_MODE_SNAP_SHOT = 1      /**< snap shot */
};

/**
 * @brief NN model types
 */
enum ndp_nn_type_constants_e {
    NDP_NN_TYPE_AUDIO = 0,        /**< audio models */
    NDP_NN_TYPE_IMU = 1,          /**< general inertial sensor models  */
    NDP_NN_TYPE_VIDEO = 2         /**< video models */
};

/**
 * @brief struct representing each network
 */
typedef struct ndp120_dnn_metadata_s {
    uint8_t nn_id;          /**< network index */
    uint8_t subgraph_cnt;   /**< number subgraphs in this network */
    uint8_t dnn_mode;       /**< enum 0=time_series, 1=snapshot */
    uint8_t nn_type;        /**< enum 0=audio, 1=imu, 2=video */
    ndp120_dnn_network_metadata_t nn_metadata[1];
} ndp120_dnn_metadata_t;

/**
 * @brief Represents the state of a neural network.
 *
 */
typedef struct ndp120_dnn_network_state_s {
   /* NN info */
    uint32_t input_size;

    /* points to ndp120_dnn_network_metadata_t */
    uint32_t nn_meta;

    /* working data */
    uint32_t input_offset;
    uint32_t write_offset;
} ndp120_dnn_network_state_t;

/**
 * @brief Stores all the results collected from hardware and firmware
 *
 */
typedef struct ndp120_dnn_result_s {
    uint32_t num_classes;           /**< number of classes in the model */
    uint32_t max_index;             /**< maximum index */
    uint32_t winner_one_hot;        /**< one host encoding of match data */
    uint32_t summary;               /**< match summary */
    uint32_t tankptr;               /**< index in sample tank for a match */
    uint32_t raw_strengths_ptr;     /**< address of raw strength array */
    uint32_t softmax_strengths_ptr; /**< address of softmax array */
    ndp120_dsp_doa_data_t doa_data; /**< direciton of arival data (for audio) */
} ndp120_dnn_result_t;


/**
 * @brief Raw strength data type
 */
typedef union ndp120_result_strengths_u {
    uint8_t *u8;
    int8_t *s8;
    int16_t *s16;
} ndp120_raw_strengths_t;

/**
 * @brief DNn function association info
 */
typedef struct ndp120_dnn_layer_func_binding_s {
    uint8_t g_layer_id;         /**< global layer id in DNN */
    uint8_t dnn_func_id;        /**< Dnn function id */
} ndp120_dnn_layer_func_binding_t;

#endif
