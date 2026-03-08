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
#ifndef _NDP120_CUSTOM_POSTERIOR_H
#define _NDP120_CUSTOM_POSTERIOR_H

#include <syntiant-firmware/ndp120_firmware.h>

/* Add posterior handler enums here */
enum {
#ifdef NDP250
    NDP250_CUSTOM_POSTERIOR_TIMER = 0,
#endif
    NDP120_CUSTOM_POSTERIOR_DEFAULT = 1
};

/**
 * @brief Posterior flags
 */
enum {
    NDP120_CUSTOM_PH_DISABLE = 0,
    NDP120_CUSTOM_PH_ENABLE = 1,
    NDP120_CUSTOM_PH_ANY_NETWORK_ASSOCIATION = 0xff
};

/**
 * @brief Custom H2M MB commands. Expand this list for any custom MB messages
 */
enum ndp_h2m_custom_mb_req_e {
    NDP120_CUSTOM_H2M_MB_REQ_PH_CONTROL   = 0x3F0, /* Control a custom ph */
    NDP120_CUSTOM_H2M_MB_REQ_PH_LIST      = 0x3F1, /* Enumerate custom ph */
    NDP120_CUSTOM_H2M_MB_REQ_MAX          = 0x3FF
};

/**
 * @brief custom posterior handler data type
 * @param fw_main_state, fw main state object
 * @param data, run time data
 * @param handle, registered data handle
 */
typedef void (*ndp120_custom_ph_t)(struct ndp120_main_state_s *fw_main_state,
    void *data, void *handle);

/**
 * @brief custom posterior handler template
 * @param ph, posterior handler function
 * @param enabled, host enables a specific handler before running inference
 * @param id, posterior handler id
 * @param network_id, a specific network or
 *     NDP120_CUSTOM_PH_ANY_NETWORK_ASSOCIATION for all networks
 */
struct ndp120_custom_ph_s {
    ndp120_custom_ph_t ph;
    void *handle;
    uint8_t enabled;
    uint8_t id;
    uint8_t network_id;
    uint8_t rsvd;
};

/**
 * @brief Custom MB message structure
 */
struct ndp120_custom_mb_req_s {
    uint32_t  custom_cmd;     /**< user defined command/opcode */
    uint32_t  payload_length; /**< payload length */
    /* payload goes here */
};

/**
 * @brief Custom MB command to turn on/off a custom posterior handler
 *
 */
struct ndp120_custom_mb_control_ph_s {
    uint32_t control; /**< NDP120_CUSTOM_PH_ENABLE | NDP120_CUSTOM_PH_DISABLE */
    uint8_t ph_id;    /**< custom posterior handler id  */
    uint8_t pad[3];
};
#endif  /* _NDP120_CUSTOM_POSTERIOR_H */
