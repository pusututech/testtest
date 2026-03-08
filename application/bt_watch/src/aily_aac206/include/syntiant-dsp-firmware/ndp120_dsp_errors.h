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

#ifndef NDP120_DSP_ERRORS_H_
#define NDP120_DSP_ERRORS_H_

#define _ERROR_MODULE_(mod)  ((mod) << 4 & 0xF0)
#define _ERROR_CODE_(err)    ((err) << 0 & 0x0F)
#define DSP_ERROR(mod, err)  (_ERROR_MODULE_(mod) | _ERROR_CODE_(err))

/**
 * @brief DSP module specific error codes
 */
enum ndp_dsp_error_modules_e {
    DSP_MODULE_NONE,      /**< Success */
    DSP_MODULE_ALGO,      /**< Algo (function) */
    DSP_MODULE_NN_ALGO,   /**< NN Algo (function) */
    DSP_MODULE_SENSOR,    /**< Sensor */
    DSP_MODULE_CONFIG,    /**< Config */
    DSP_MODULE_DNN,       /**< DNN */
    DSP_MODULE_FIFO,      /**< Input Fifos */
    DSP_MODULE_FLOW,      /**< DSP Flow */
    DSP_MODULE_GPIO,      /**< GPIO */
    DSP_MODULE_MAILBOX,   /**< Mailbox */
    DSP_MODULE_MEMORY,    /**< Memory configuration */
    DSP_MODULE_AUDIO,     /**< Audio */
    DSP_MODULE_VIDEO,     /**< Video */
    DSP_MODULE_TIMER,     /**< Timer */
    DSP_MODULE_SOFTMAX,   /**< Softmax */
    DSP_MODULE_MT         /**< Multi Thread module */
};

/**
 * @brief Specific error codes used by various DSP modules
 */
enum ndp_dsp_error_codes_e {
    DSP_ERROR_NONE,             /**< No error */
    DSP_ERROR_INVALID_ARG,      /**< Invalid argument */
    DSP_ERROR_NO_MEMORY,        /**< Insuffieint memory */
    DSP_ERROR_QUEUE_FULL,       /**< Queue full */
    DSP_ERROR_NOT_IMPLEMENTED,  /**< Unimplemented */
    DSP_ERROR_NOT_EXISTS,       /**< Doesn't exist */
    DSP_ERROR_ALREADY_EXISTS,   /**< Exists */
    DSP_ERROR_INVALID_NETWORK,  /**< Invalid network id */
    DSP_ERROR_INVALID_ADDR,     /**< Invalid address */
    DSP_ERROR_INVALID_DATA,     /**< Invalid data */
    DSP_ERROR_INVALID_SIZE,     /**< Invalid size */
    DSP_ERROR_RESTORE_FAILED,   /**< Failed data restore */
    DSP_ERROR_FLOW_LOOP_FOUND   /**< Cyclic loop detected */
};

#define DSP_NO_ERROR  DSP_ERROR(DSP_MODULE_NONE, DSP_ERROR_NONE)

#endif
