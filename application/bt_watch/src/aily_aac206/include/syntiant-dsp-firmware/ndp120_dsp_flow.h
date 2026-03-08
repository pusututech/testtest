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
#ifndef NDP120_DSP_FLOW_H_
#define NDP120_DSP_FLOW_H_

#ifndef __KERNEL__
#include <stdint.h>
#endif
#include <syntiant-dsp-firmware/ndp120_dsp_sample.h>
#include <syntiant-dsp-firmware/ndp120_dsp_fifo.h>

/* pass in a src_type */
#define NDP120_DSP_DATA_FLOW_SRC_TYPE_STR(x) \
    (x) == NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO ? "PCM" : \
    (x) == NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION ? "FUNC" : \
    (x) == NDP120_DSP_DATA_FLOW_SRC_TYPE_NN ? "NN" : \
    (x) == NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR ? "SENSOR" : \
    (x) == NDP120_DSP_DATA_FLOW_SRC_TYPE_MCU ? "MCU" : "UNKNOWN"

/* pass in a _rule_ */
#define NDP120_DSP_DATA_FLOW_RULE_DST_STR(x) \
    (x).dst_type == NDP120_DSP_DATA_FLOW_DST_TYPE_NONE ? "<INVALID>" : \
    (x).dst_type == NDP120_DSP_DATA_FLOW_DST_TYPE_FUNCTION ? "FUNC" : \
    (x).dst_type == NDP120_DSP_DATA_FLOW_DST_TYPE_NN ? "NN" : \
    (x).dst_type == NDP120_DSP_DATA_FLOW_DST_TYPE_HOST_EXTRACT ? \
    ((x).dst_param ==  NDP120_DSP_DATA_FLOW_DST_SUBTYPE_SENSOR ? "HOST_EXT_SENSOR" : \
    ((x).dst_param ==  NDP120_DSP_DATA_FLOW_DST_SUBTYPE_AUDIO ? "HOST_EXT_AUDIO" : "HOST_EXT_FEATURE")) : \
    (x).dst_type == NDP120_DSP_DATA_FLOW_DST_TYPE_I2S ? "I2S" : \
    (x).dst_type == NDP120_DSP_DATA_FLOW_DST_TYPE_MCU ? "MCU" : "UNKNOWN"

/**
 * @brief Input src_type enums for flow tuples
 */
typedef enum {
    /* If you update this, update the _STR
       macro above */
    NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO,  /**< Pcm */
    NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION,   /**< Algo (function) */
    NDP120_DSP_DATA_FLOW_SRC_TYPE_NN,         /**< Neural network */
    NDP120_DSP_DATA_FLOW_SRC_TYPE_MCU,        /**< Post NN (orchestrator) */
    NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR,     /**< Sensor */
    NDP120_DSP_DATA_FLOW_SRC_TYPE_COUNT       /**< number of input sources */
} syntiant_ndp120_flow_src_type_t;

/** 
 * @brief src_param enums for flow tuples
 */
typedef enum {
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD0_LEFT    = 1,
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD0_RIGHT   = 2,
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD0_STEREO  =
        (NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD0_LEFT |
        NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD0_RIGHT),
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD1_LEFT    = 4,
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD1_RIGHT   = 8,
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD1_STEREO  =
        (NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD1_LEFT |
        NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD1_RIGHT),
    NDP120_DSP_DATA_FLOW_SRC_PARAM_4CHANNEL     =
        (NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD0_STEREO |
        NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD1_STEREO),
#ifdef NDP250
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD2_LEFT    = 16,
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD2_RIGHT   = 32,
    NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD2_STEREO  =
        NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD2_LEFT |
        NDP120_DSP_DATA_FLOW_SRC_PARAM_AUD2_RIGHT,
#endif
    NDP120_DSP_DATA_FLOW_SRC_PARAM_SPI          =
        SYNTIANT_NDP_INPUT_SOURCE_CONFIG_SPI
} syntiant_ndp120_flow_src_param_t;

#define NDP120_PCM_DATA_FLOW_RULE_MAX (16)
#define NDP120_FUNC_DATA_FLOW_RULE_MAX (32)
#define NDP120_NN_DATA_FLOW_RULE_MAX (32)
#define NDP120_MCU_DATA_FLOW_RULE_MAX (8)
#define NDP120_SENSOR_DATA_FLOW_RULE_MAX (4)
#define NDP120_FLOW_SET_IDS_MAX (4)
#define NDP120_MAX_AUD_CHANNELS (8)

#define NDP_DSP_MIMO_FLOW_INPUT_MAX_COUNT NDP_FUNC_MAX_INPUT_SLOT_COUNT
#define NDP_DSP_MIMO_FLOW_RULE_MAX_COUNT  NDP120_DSP_ALGO_CONFIG_MAX_COUNT

/** 
 * @brief dst_type enums for flow tuples
 */
typedef enum {
    /* NONE mostly exists so that the SRC
       and DST enums line up, numerically */
    NDP120_DSP_DATA_FLOW_DST_TYPE_NONE,         /**< Invalid destination */
    NDP120_DSP_DATA_FLOW_DST_TYPE_FUNCTION,     /**< Algo (function) */
    NDP120_DSP_DATA_FLOW_DST_TYPE_NN,           /**< Neural network */
    NDP120_DSP_DATA_FLOW_DST_TYPE_HOST_EXTRACT, /**< For host */
    NDP120_DSP_DATA_FLOW_DST_TYPE_I2S,          /**< Audio back end  */
    NDP120_DSP_DATA_FLOW_DST_TYPE_MCU           /**< Post processing */
    /* If you update this, update the _STR
       macro above */
} syntiant_ndp120_flow_dst_type_t;

/** 
 * @brief dst_type sub_type enums for flow tuples
 */
typedef enum {
    NDP120_DSP_DATA_FLOW_DST_SUBTYPE_AUDIO = NDP120_DSP_SAMPLE_TYPE_PCM_AUDIO,
    NDP120_DSP_DATA_FLOW_DST_SUBTYPE_FEATURE = NDP120_DSP_SAMPLE_TYPE_FUNCTION,
    NDP120_DSP_DATA_FLOW_DST_SUBTYPE_SENSOR = NDP120_DSP_SAMPLE_TYPE_SENSOR
} syntiant_ndp120_flow_dst_subtype_t;

/**
 * @brief dst_param enums for flow tuples
 */
typedef enum {
    NDP120_DSP_DATA_FLOW_DST_PARAM_UNSPECIFIED = 0
} syntiant_ndp120_flow_dst_param_t;

/**
 * @brief enums for DSP front end functions
 */
typedef enum {
    NDP120_DSP_DATA_FLOW_FUNCTION_10X_FEATURE_EXTRACTOR = 0,
    NDP120_DSP_DATA_FLOW_FUNCTION_FULL_FF   = 12,
    NDP120_DSP_DATA_FLOW_FUNCTION_NOAEC_FF  = 13,
    NDP120_DSP_DATA_FLOW_FUNCTION_ID_49     = 49
} syntiant_ndp120_flow_func_t;

typedef enum {
    /* Using 22 and 23 to allign with the existing errors in ILIB */
    NDP120_DSP_DATA_FLOW_ERROR_INVALID_SRC_PARAM     = 22,
    NDP120_DSP_DATA_FLOW_ERROR_INVALID_DST_PARAM     = 23
} syntiant_ndp120_flow_error_t;

#define NDP120_DSP_FLOW_RULE_IS_VALID(x) ((x).dst_type != NDP120_DSP_DATA_FLOW_DST_TYPE_NONE)
#define NDP120_DSP_FLOW_RULE_INVALIDATE(x) ((x).dst_type = NDP120_DSP_DATA_FLOW_DST_TYPE_NONE)

/**
 * @brief Disable all flow rules
 */
typedef enum {
    SYNTIANT_NDP120_DSP_FLOWSET_DISABLE_ALL = 255
} syntiant_ndp120_flowset_ops_t;

/**
 * @brief Flow extension types
 */
typedef enum {
    SYNTIANT_NDP120_DSP_FLOW_MULTI_INPUT = 1,     /**< Multiple inputs */
    SYNTIANT_NDP120_DSP_FLOW_DELAY_DST_EXEC = 2,  /**< delay run of a model in DNN */
    SYNTIANT_NDP120_DSP_FLOW_MISC_INPUT_SIZE = 4  /**< Input size */
} syntiant_ndp120_algo_exec_t;

/**
 * @brief Flow rule structure
 */
typedef struct {
    uint32_t src_param;
    /**< source of a flow tuple */
    uint32_t dst_param;
    /**< destination of a flow tuple */
    uint8_t  dst_type;
    /**< destination type (@syntiant_ndp120_flow_dst_type_t) of a flow tuple */
    int8_t   algo_config_index; /* -1 means "none" */
    /**< Index of a function's config/scratch area, if any */
    uint8_t  set_id;
    /**< Flowset id of this flow tuple */
    uint8_t  algo_exec_property;
    /**< Specifies algo exec property */
} ndp120_dsp_data_flow_rule_t;

#endif
