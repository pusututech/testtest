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

#ifndef SYNTIANT_NDP120_CONFIG_H
#define SYNTIANT_NDP120_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <syntiant_ilib/syntiant_ndp_driver.h>
#include <syntiant-dsp-firmware/ndp_dsp_dev.h>

typedef enum  {
    NDP120_WFI_ENABLE = 0U,
    NDP120_WFI_DISABLE = 1U
} syntiant_ndp120_wfi_control_t;

int syntiant_ndp120_do_mailbox_req_no_sync(
    struct syntiant_ndp_device_s *ndp, uint8_t req, uint32_t *resp);

int syntiant_ndp120_config_pdm_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_pdm_t *config);

int syntiant_ndp120_config_i2s_no_sync(
    struct syntiant_ndp_device_s *ndp, void *config);

int syntiant_ndp120_config_mic_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_mic_t *config);

int syntiant_ndp120_config_decimation_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_decimation_t *config);

int syntiant_ndp120_config_gain_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_gain_t *config);

int syntiant_ndp120_config_farrow_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_farrow_t *config);

int syntiant_ndp120_config_bwcoef_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_bwcoef_t *config);

int syntiant_ndp120_get_main_clk_freq_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq);

int syntiant_ndp120_config_mcu_orchestrator_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_mcu_orch_t * config);

int syntiant_ndp120_dsp_flow_setup_apply_no_sync(
    struct syntiant_ndp_device_s *ndp, ndp_dsp_data_flow_setup_t *setup);

int syntiant_ndp120_dsp_flow_setup_get_no_sync(
    struct syntiant_ndp_device_s *ndp, ndp_dsp_data_flow_setup_t *setup);

int syntiant_ndp120_posterior_config_no_sync(
    struct syntiant_ndp_device_s *ndp,
    struct syntiant_ndp120_posterior_config_s *config);

int syntiant_ndp120_config_misc_no_sync(struct syntiant_ndp_device_s *ndp,
            syntiant_ndp120_config_misc_t *config);

int syntiant_ndp120_init_ring_buffer_pointers_no_sync(
    struct syntiant_ndp_device_s *ndp, int reset);

int syntiant_ndp120_config_notify_on_sample_ready_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t enable);

int syntiant_ndp120_get_pdm_enable_status(struct syntiant_ndp_device_s *ndp,
                                          uint32_t *pdm_enable);

uint32_t ndp_get_scratch_address(struct syntiant_ndp_device_s *ndp);
uint32_t ndp_get_scratch_length(struct syntiant_ndp_device_s *ndp);
uint32_t ndp_get_mcu_open_ram_address(struct syntiant_ndp_device_s *ndp);

int syntiant_ndp120_scratch_get_valid(
    struct syntiant_ndp_device_s *ndp, uint32_t *valid);
int syntiant_ndp120_scratch_get_valid_skip_crc(
    struct syntiant_ndp_device_s *ndp, uint32_t *valid);
int syntiant_ndp120_scratch_set_valid(
    struct syntiant_ndp_device_s *ndp, uint32_t valid);
int syntiant_ndp120_config_clk_pll_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg);
int syntiant_ndp120_config_clk_src_all_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg);

int syntiant_ndp120_config_i2c_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg);
int syntiant_ndp120_config_clk_fll_no_sync(
    struct syntiant_ndp_device_s *ndp,
    syntiant_ndp120_config_clk_fll_t *config);

extern enum ndp_device_type_e sc2_get_device_type(
        struct syntiant_ndp_device_s *ndp);

extern int syntiant_ndp120_get_put_pll_clk_freq_no_sync(
        struct syntiant_ndp_device_s *ndp, uint32_t *freq);
extern int syntiant_ndp120_get_put_fll_clk_freq_no_sync(
        struct syntiant_ndp_device_s *ndp, uint32_t *freq);
extern int syntiant_ndp120_get_put_ext_clk_freq_no_sync(
        struct syntiant_ndp_device_s *ndp, uint32_t *freq);

extern uint32_t ndp_get_scratch_address(struct syntiant_ndp_device_s *ndp);
extern int toggle_all_pdmctl_update(struct syntiant_ndp_device_s *ndp);

#ifndef NDP250
extern int syntiant_ndp_dsp_get_put_capture_args(struct syntiant_ndp_device_s *ndp,
    ndp200_dsp_fw_image_sensor_config_t *capture_args, uint8_t write);
#endif

int syntiant_ndp120_scratch_get_valid(struct syntiant_ndp_device_s *ndp, uint32_t *valid);
int syntiant_ndp120_scratch_get_pdm_valid(struct syntiant_ndp_device_s *ndp, uint32_t *pdm_valid);
int syntiant_ndp120_scratch_get_valid_skip_crc(struct syntiant_ndp_device_s *ndp, uint32_t *valid);
int syntiant_ndp120_scratch_set_valid(struct syntiant_ndp_device_s *ndp, uint32_t valid);
int syntiant_ndp120_scratch_set_pdm_valid(struct syntiant_ndp_device_s *ndp, uint32_t *pdm_valid);
int syntiant_ndp120_test_function(struct syntiant_ndp_device_s *ndp);
int syntiant_ndp120_update_clock_rate_in_dsp(struct syntiant_ndp_device_s *ndp);

/**
 * @brief NDP120 finalize parsing action
 *
 * Taking care of any remaining parsing actions before checking
 * checksum.
 *
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp120_finalize_parse_actions(void);
int syntiant_ndp120_get_main_clk_freq(struct syntiant_ndp_device_s *ndp, uint32_t *freq);

/**
 * @brief NDP120 MPF function
 *
 * Used to turn on or off the match per frame interrupt
 *
 * @param ndp NDP state object
 * @param mpf indicates 0 for off and 1 for on
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp120_config_mpf(struct syntiant_ndp_device_s *ndp, int mpf);

int
syntiant_ndp120_set_get_input_size_no_sync(
    struct syntiant_ndp_device_s *ndp, const ndp_dsp_data_flow_rule_t *rule,
    syntiant_ndp120_flow_src_type_t src_type, uint32_t *input_size, uint32_t set);

int get_put_int(struct syntiant_ndp_device_s *ndp, uint32_t adx,
        uint32_t mask, uint32_t *value);

/*TODO Remove all these macros */
#define SCRATCH_VARIABLE_ADX(x) (uint32_t)(ndp_get_scratch_address(ndp) + \
    (uint32_t) offsetof(syntiant_ndp120_scratch_t, x))

typedef struct ndp120_core_clk_cfg_s {
    uint32_t src;
    uint32_t ref_freq;
    uint32_t ref_type;
    uint32_t core_freq;
    uint32_t voltage;
    ndp120_pll_preset_value_t preset_value[PLL_PRESET_VALUE_LENGTH];
} ndp120_core_clk_cfg_t;

/**
 * @brief config layout as it is stored in scratch
 */
typedef struct {

    uint32_t fw_version_size;
    uint32_t dsp_fw_version_size;
    uint32_t pkg_version_size;
    uint32_t label_size;
    uint32_t pbi_version_size;

    uint8_t fw_version[MCU_FW_VERSION_MAX_LENGTH_V2];
    uint8_t dsp_fw_version[DSP_FW_VERSION_MAX_LENGTH_V2];
    uint8_t pkg_version[PACKAGE_VERSION_MAX_LENGTH_V2];
    uint8_t labels[NN_LABELS_MAX_LENGTH_V2];
    uint8_t pbi_version[PBI_VERSION_MAX_LENGTH];

    uint32_t checksum;
    uint32_t valid;
    uint32_t pdm_valid[AUDIO_INTERFACE_COUNT];

    uint32_t sram_ema;
    uint32_t input_clk;

    uint32_t ext_clk_freq;
    uint32_t pll_clk_freq;
    uint32_t fll_clk_freq;
    uint32_t pll_preset;
    uint32_t fll_preset;
    uint32_t pdm_main_clock_at_last_config;

    uint32_t pdm_sample_rate[AUDIO_INTERFACE_COUNT];
    uint32_t pdm_rate[AUDIO_INTERFACE_COUNT];
    uint32_t pdm_clk_mode[AUDIO_INTERFACE_COUNT];
    uint32_t pdm_mode[AUDIO_INTERFACE_COUNT];
    uint32_t clk_cfg_tlv;
    ndp120_core_clk_cfg_t cfg_clk;
} syntiant_ndp120_scratch_t;

SYNTIANT_CASSERT(
    sizeof(syntiant_ndp120_scratch_t) < NDP120_ILIB_SCRATCH_LENGTH,
    "syntiant_ndp120_scratch_t has grown too large")

enum syntiant_ndp120_flashboot_mb_cmds {
    SYNTIANT_NDP120_MAIN_CLK_CONFIG = 0x602,
    SYNTIANT_NDP120_PDM_CLK_START = 0x603,
    SYNTIANT_NDP120_PDM_CLK_STOP = 0x604
};

#define SCRATCH_VALID_ADX (SCRATCH_VARIABLE_ADX(valid))
#define SCRATCH_PDM_VALID_ADX (SCRATCH_VARIABLE_ADX(pdm_valid))
#define SCRATCH_CHECKSUM_ADX (SCRATCH_VARIABLE_ADX(checksum))
#define SCRATCH_PDM_SAMPLE_RATE_ADX(x) (uint32_t) (SCRATCH_VARIABLE_ADX(pdm_sample_rate) + x * sizeof(uint32_t))
#define SCRATCH_PDM_RATE_ADX(x) (uint32_t) (SCRATCH_VARIABLE_ADX(pdm_rate) + x * sizeof(uint32_t))
#define SCRATCH_PDM_CLK_MODE_ADX(x) (uint32_t) (SCRATCH_VARIABLE_ADX(pdm_clk_mode) + x * sizeof(uint32_t))
#define SCRATCH_PDM_MODE_ADX(x) (uint32_t) (SCRATCH_VARIABLE_ADX(pdm_mode) + x * sizeof(uint32_t))
#define SCRATCH_PDM_MAIN_CLK_AT_LAST_CONFIG_ADX (SCRATCH_VARIABLE_ADX(pdm_main_clock_at_last_config))
#define SCRATCH_EXT_CLK_FREQ_ADX (SCRATCH_VARIABLE_ADX(ext_clk_freq))
#define SCRATCH_PLL_CLK_FREQ_ADX (SCRATCH_VARIABLE_ADX(pll_clk_freq))
#define SCRATCH_FLL_CLK_FREQ_ADX (SCRATCH_VARIABLE_ADX(fll_clk_freq))
#define SCRATCH_PLL_PRESET (SCRATCH_VARIABLE_ADX(pll_preset))
#define SCRATCH_FLL_PRESET (SCRATCH_VARIABLE_ADX(fll_preset))
#define SCRATCH_CRC_REGION_BEGIN_ADX SCRATCH_VALID_ADX
#define SCRATCH_CRC_REGION_LENGTH (sizeof(syntiant_ndp120_scratch_t) - (uint32_t) offsetof(syntiant_ndp120_scratch_t, valid))

#define BUFDELTA(CUR, LAST, BUFSIZE) ((CUR) + ((CUR) < (LAST) ? (BUFSIZE) : 0) - (LAST))

#ifdef __cplusplus
}
#endif

#endif

