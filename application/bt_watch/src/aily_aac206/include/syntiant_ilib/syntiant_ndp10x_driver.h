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
 * ILib-internal NDP10x driver-specific definitions
 *
 * these are ILib-internal definitions, not for client use!
 */
#ifndef SYNTIANT_NDP10X_DRIVER_H
#define SYNTIANT_NDP10X_DRIVER_H

#ifdef __cplusplus
extern "C" {
#endif

#ifndef __KERNEL__
#include <stddef.h>
#endif

#include <syntiant_ilib/syntiant_ndp.h>
#include <syntiant_ilib/syntiant_ndp10x.h>
#include <syntiant_ilib/syntiant_portability.h>
#include <syntiant-firmware/ndp10x_firmware.h>
#include <syntiant_packager/syntiant_package_consts.h>
#include <syntiant_packager/syntiant_package.h>


enum syntiant_ndp10x_device_mailbox_directions_e {
    SYNTIANT_NDP10X_DEVICE_MAILBOX_HOST_TO_MCU = 0x0,
    SYNTIANT_NDP10X_DEVICE_MAILBOX_MCU_TO_HOST = 0x1,
    SYNTIANT_NDP10X_DEVICE_MAILBOX_DIRECTIONS = 0x2
};

enum { SYNTIANT_NDP10X_DEVICE_MAX_DATA = 32 };

enum syntiant_ndp10x_device_mb_op_e {
    SYNTIANT_NDP10X_MB_OP_NONE = 0,
    SYNTIANT_NDP10X_MB_OP_NOP = 1,
    SYNTIANT_NDP10X_MB_OP_MIADDR = 2,
    SYNTIANT_NDP10X_MB_OP_SER = 3
};

enum syntiant_ndp10x_device_mb_phase_e {
    SYNTIANT_NDP10X_MB_PHASE_IDLE = 0,
    SYNTIANT_NDP10X_MB_PHASE_OP = 1,
    SYNTIANT_NDP10X_MB_PHASE_EXTOP = 2,
    SYNTIANT_NDP10X_MB_PHASE_ERROR = 3,
    SYNTIANT_NDP10X_MB_PHASE_FLUSH = 4,
    SYNTIANT_NDP10X_MB_PHASE_ADDR = 5
};

/**
 * @brief NDP10x mailbox data transfer subprotocol state object
 */
struct syntiant_ndp10x_device_mb_state_s {
    uint8_t data[SYNTIANT_NDP10X_DEVICE_MAX_DATA / 8];
    uint8_t error;
    uint8_t op;
    uint8_t phase;
    uint8_t index;
    uint8_t bits;
    uint8_t out;
    uint8_t unexpected;
};

/**
 * @brief NDP10x device-specific interface library internal state object
 */
#define SYNTIANT_NDP10X_DEVICE_FW_VERSION_MAX 32
struct syntiant_ndp10x_device_s {
    unsigned int dnn_input;
    unsigned int tank_bits;
    unsigned int tank_input;
    unsigned int tank_size;
    unsigned int audio_frame_size;
    unsigned int audio_frame_step;
    unsigned int freq_frame_size;
    unsigned int dnn_frame_size;
    unsigned int input_clock_rate;
    uint32_t fw_pointers_addr; /**< 0 means MCU is not running */
    uint32_t fw_state_addr;
    uint32_t fw_agc_addr;
    uint32_t fw_posterior_state_addr;
    uint32_t fw_posterior_parameters_addr;
    uint32_t tank_address;
    uint32_t tank_max_size;
    uint32_t tank;
    unsigned int classes;
    unsigned int fwver_len;
    unsigned int paramver_len;
    unsigned int labels_len;
    unsigned int pkgver_len;
    unsigned int pbiver_len;
    unsigned int secured;
    unsigned int tlv_tag;
    unsigned int tlv_len;
    unsigned int tlv_parsed;
    unsigned int load_offset;
    unsigned int intctl;
    unsigned int fw_loaded;
    uint32_t addrprotlo[2];
    uint32_t addrprothi[2];
    uint8_t secured_fw_ver[SYNTIANT_NDP10X_DEVICE_FW_VERSION_MAX];
    unsigned int secured_fw_ver_len;
    uint32_t matches;
    uint32_t prev_matches;
    uint32_t tankptr_last;
    uint32_t tankptr_match;
    uint32_t match_ring_size;
    uint32_t match_producer;
    uint32_t match_consumer;
    uint32_t accelptr_last;
    struct syntiant_ndp10x_device_mb_state_s
        mb[SYNTIANT_NDP10X_DEVICE_MAILBOX_DIRECTIONS];
    uint8_t mbin_resp;
    uint8_t mbin;
};

extern struct syntiant_ndp_driver_s syntiant_ndp10x_driver;

/**
 * @brief config layout as it is stored in scratch
 *
 * @param input_clk input clock rate
 * @param valid indictae which of label or versions are valid
 * @param label_size size of label
 * @param labels labels
 * @param fw_version_size size of fw version
 * @param fw_version fw version
 * @param params_version_size size of parameters version
 * @param params_version parameters version
 * @param pkg_version_size size of package version
 * @param pkg_version package version
 * @param pbi_version_size size of PBI version
 * @param pbi_version PBI version
 */

struct syntiant_ndp10x_scratch_s {
    uint32_t input_clk;
    uint32_t valid;
    uint32_t label_size;
    uint8_t labels[LABELS_MAX_SIZE];
    uint32_t fw_version_size;
    uint8_t fw_version[VERSION_MAX_SIZE];
    uint32_t params_version_size;
    uint8_t params_version[VERSION_MAX_SIZE];
    uint32_t pkg_version_size;
    uint8_t pkg_version[VERSION_MAX_SIZE];
    uint32_t pbi_version_size;
    uint8_t pbi_version[VERSION_MAX_SIZE];
};

SYNTIANT_CASSERT(
    sizeof(struct syntiant_ndp10x_scratch_s) <= NDP10X_ILIB_SCRATCH_LENGTH,
    "syntiant_ndp10x_scratch_t has grown too large")

/*
 * ILib-internal (intra library) function prototypes
 */
extern int
syntiant_ndp10x_run_smap_op(struct syntiant_ndp_device_s *ndp,
                            unsigned int op, uint32_t address,
                            unsigned int count);

extern int
syntiant_ndp10x_write_block(struct syntiant_ndp_device_s *ndp, int mcu,
                            uint32_t address, const void *value, unsigned int count);

extern int
syntiant_ndp10x_read(struct syntiant_ndp_device_s *ndp, int mcu,
                     uint32_t address, void *value);

extern int
syntiant_ndp10x_write(struct syntiant_ndp_device_s *ndp, int mcu,
                      uint32_t address, uint32_t value);

extern int
syntiant_ndp10x_posterior_init(struct syntiant_ndp_device_s *ndp,
                               uint32_t states, uint32_t classes,
                               uint32_t ph_type);

extern int
syntiant_ndp10x_posterior_config_no_sync
(struct syntiant_ndp_device_s *ndp,
 struct syntiant_ndp10x_posterior_config_s *config);

extern int
syntiant_ndp10x_load_fw_pointers(struct syntiant_ndp_device_s *ndp);

extern void
syntiant_ndp10x_reset_firmware_state(struct syntiant_ndp_device_s *ndp);

extern int
syntiant_ndp10x_do_mailbox_req_no_sync(struct syntiant_ndp_device_s *ndp,
                                       uint8_t req);

extern int
syntiant_ndp10x_config_no_sync(struct syntiant_ndp_device_s *ndp,
                               struct syntiant_ndp10x_config_s *config);

extern int
syntiant_ndp10x_pkg_parse_store_version(struct syntiant_ndp_device_s *ndp,
                                        unsigned int tag, uint8_t *ver,
                                        unsigned int len);

extern int
syntiant_ndp10x_parse_tag_values(struct syntiant_ndp_device_s *ndp);


extern int
syntiant_ndp10x_pkg_parse_stored_params(syntiant_pkg_parser_state_t *pstate,
    int collect_log);

/**
 * @brief partially stored parameters such as fw and packed params
 *
 * @param[in] pstate parser status
 * @param[in] collect_log if print log or not
 * @return error code
 */
extern int syntiant_ndp10x_pkg_parse_partially_stored_params
(syntiant_pkg_parser_state_t *pstate, int collect_log);


#ifdef __cplusplus
}
#endif

#endif
