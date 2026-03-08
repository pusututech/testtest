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
#ifndef SYNTIANT_NDP_ERROR_H
#define SYNTIANT_NDP_ERROR_H

#ifdef __cplusplus
extern "C" {
#endif

#ifndef NULL
#define NULL  (0)
#endif

/**
 * @brief error codes
 */
enum syntiant_ndp_tcp_errors_e {
    SYNTIANT_NDP_SOCKET_ERROR_NONE = 0,
    SYNTIANT_NDP_SOCKET_ERROR = 1,
    SYNTIANT_NDP_CONNECT_ERROR = 2,
    SYNTIANT_NDP_SEND_ERROR = 3,
    SYNTIANT_NDP_RECEIVE_ERROR = 4,
    SYNTIANT_NDP_INET_ERROR = 5,
    SYNTIANT_NDP_MEMORY_ERROR = 6
};

enum syntiant_ndp_errors_e {
    SYNTIANT_NDP_ERROR_NONE = 0,    /**< operation successful */
    SYNTIANT_NDP_ERROR_FAIL = 1,    /**< general failure */
    SYNTIANT_NDP_ERROR_ARG = 2,     /**< invalid argument error */
    SYNTIANT_NDP_ERROR_UNINIT = 3,  /**< device unintialized or no fw loaded */
    SYNTIANT_NDP_ERROR_PACKAGE = 4, /**< package format error */
    SYNTIANT_NDP_ERROR_UNSUP = 5,   /**< operation not supported */
    SYNTIANT_NDP_ERROR_NOMEM = 6,   /**< out of memory */
    SYNTIANT_NDP_ERROR_BUSY = 7,    /**< operation in progress */
    SYNTIANT_NDP_ERROR_TIMEOUT = 8, /**< operation timeout */
    SYNTIANT_NDP_ERROR_MORE = 9,    /**< more data is expected */
    SYNTIANT_NDP_ERROR_CONFIG = 10, /**< config error */
    SYNTIANT_NDP_ERROR_CRC = 11,    /**< CRC mismatch */
    SYNTIANT_NDP_ERROR_INVALID_NETWORK = 12, /**< invalid network id */
    SYNTIANT_NDP_ERROR_DATA_REREAD = 13, /**< data has already been read before */
    SYNTIANT_NDP_ERROR_PACKAGE_PBI_TAG = 14, /**< package missing PBI tag */
    SYNTIANT_NDP_ERROR_PACKAGE_PBI_VER = 15, /**< package bad PBI version */
    SYNTIANT_NDP_ERROR_INVALID_LENGTH  = 16, /**< bad version length */
    SYNTIANT_NDP_ERROR_DSP_HDR_CRC = 17,    /**< CRC mismatch in DSP fw header */
    SYNTIANT_NDP_ERROR_DSP_NO_VAD_MIC = 18, /**< No vad mic in DSP */
    SYNTIANT_NDP_ERROR_SPI_READ_FAILURE = 19, /**< Spi Read Failure */
    SYNTIANT_NDP_ERROR_UNALLOC  = 20, /**< Device area unalloced */
    SYNTIANT_NDP_WARN_CONFIG_EXISTS  = 21, /**< Device config area exists */
    SYNTIANT_NDP_ERROR_INVALID_SRC_PARAM = 22, /**< Invalid source parameter */
    SYNTIANT_NDP_ERROR_INVALID_DST_PARAM = 23, /**< Invalid destination parameter */
    SYNTIANT_NDP_ERROR_EXTRACTION_LOCK_TIMEOUT = 24, /**< Extraction timeout */
    SYNTIANT_NDP_ERROR_INSUFFICIENT_DSP_OPEN_RAM = 25, /**< DSP need more openram */
    SYNTIANT_NDP_ERROR_NO_METADATA = 26, /**< no metadata in dsp */
    SYNTIANT_NDP_ERROR_WATCHDOG_INT = 27, /**< watchdog interrupt */
    SYNTIANT_NDP_ERROR_DSP_SENSOR_UPDATE = 28, /**< sensor update error */
    SYNTIANT_NDP_ERROR_DSP_SENSOR_ARG = 29,   /**< sensor argument invalid */
    SYNTIANT_NDP_ERROR_DSP_FLOW_LOOP = 30, /**< dsp flow loop */
    SYNTIANT_NDP_ERROR_WARNING = 31, /**< general warning */
    SYNTIANT_NDP_ERROR_DSP_ALGO = 32, /**< error from dsp algos */
    /**< invalid pdm clock division */
    SYNTIANT_NDP_ERROR_INVALID_PDM_CLK_DIV = 33,
    SYNTIANT_NDP_ERROR_LAST /**< LAST MARKER (DO NOT ASSIGN TO THIS) */
};

#define SYNTIANT_NDP_ERROR_NAMES { \
    "none", \
    "fail", \
    "arg", \
    "uninit", \
    "package", \
    "unsup", \
    "nomem", \
    "busy", \
    "timeout", \
    "more", \
    "config", \
    "crc", \
    "inv_net", \
    "reread", \
    "pbi_tag", \
    "pbi_ver", \
    "invalid_length", \
    "dsp_hdr_crc", \
    "no_vad_mic", \
    "spi_read_failure", \
    "device_area_not_alloced", \
    "device_config_exists", \
    "invlaid_src_param", \
    "invalid_dst_param", \
    "extraction_lock_timeout", \
    "insufficient_open_ram", \
    "no_metadata_in_dsp", \
    "watchdog interrupt", \
    "sensor_update_err",  \
    "sensor_arg_err", \
    "flow loop", \
    "warning", \
    "dsp_algo", \
    "invalid_pdm_clock_division", \
    NULL \
}

#define SYNTIANT_NDP_ERROR_NAME(e) \
    ((e) >= SYNTIANT_NDP_ERROR_NONE && (e) < SYNTIANT_NDP_ERROR_LAST ? \
        syntiant_ndp_error_names[e] : "*unknown*")

extern const char *syntiant_ndp_error_names[];


/**
 * @brief return a string naming the error code
 *
 * @param e the error code
 * @return a pointer to a string naming the error
 */
extern const char *syntiant_ndp_error_name(int e);

/* using (!ndp || !ndp->init) can NPE */
#define SYNTIANT_NDP_IS_UNINIT(ndp) (!((ndp) && (ndp)->init))

#ifdef __cplusplus
}
#endif

#endif
