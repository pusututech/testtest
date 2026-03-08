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

#include <syntiant_ilib/syntiant_portability.h>
#include <syntiant_ilib/syntiant_ndp_regs.h>
#include <syntiant_ilib/syntiant_ndp_spi_regs.h>
#include <syntiant_ilib/syntiant_ndp.h>
#include <syntiant_ilib/syntiant_ndp120.h>
#include <syntiant_ilib/syntiant_ndp_error.h>
#include <syntiant_ilib/syntiant_ndp_driver.h>

#include <syntiant_ilib/syntiant_ndp120_driver.h>
#include <syntiant_ilib/syntiant_ndp120_mailbox.h>
#include <syntiant_ilib/syntiant_ndp120_ph.h>
#include <syntiant_ilib/syntiant_ndp_config.h>
#include <syntiant_packager/syntiant_package_consts.h>
#include <syntiant-dsp-firmware/ndp120_dsp_fw_state.h>

#include <syntiant-firmware/ndp120_firmware.h>
#include <syntiant-firmware/ndp120_result.h>
#include <syntiant-firmware/ndp120_orchestrator.h>
#include <syntiant-firmware/sc_reg_alias.h>
#include <syntiant-dsp-firmware/ndp120_dsp_sample.h>
#ifdef NDP250
#include <syntiant-firmware/ndp250_ph.h>
#include "syntiant_ndp250_config.h"
#else
#include <syntiant-firmware/ndp120_ph.h>
#endif

#include "syntiant_ndp120_config.h"
#include "syntiant_ndp_common_config.h"
#include "syntiant_ndp_devops.h"

struct syntiant_ndp_dev_fn_s ndp_internal_state = {0};

int syntiant_ndp120_set_ema_setting_based_on_volt(
            struct syntiant_ndp_device_s *ndp, int operating_voltage);
int syntiant_ndp120_dev_wfi_control(struct syntiant_ndp_device_s *ndp,
        syntiant_ndp120_wfi_control_t wfi_control);

enum ndp_device_type_e
sc2_get_device_type(struct syntiant_ndp_device_s *ndp)
{
    uint32_t dev_id = ndp->device_type;
    enum ndp_device_type_e dev_type = SYNTIANT_UNKNOWN_DEV;

    /* device_id must be between 0x30 and 0x50 */
    if (dev_id < 0x30) {
        dev_type = SYNTIANT_UNKNOWN_DEV;
        goto out;
    }

    /* 0x34 -> 0x3b ndp120-B0 */
    if (dev_id <= 0x3B) {
        dev_type = SYNTIANT_NDP120B0;
        goto out;
    }

    /* 0x3c -> 0x3f ndp120-B1 */
    if (dev_id <= 0x3f) {
        dev_type = SYNTIANT_NDP120B1;
        goto out;
    }

    /* 0x40 -> ox43 ndp200-A0 */
    if (dev_id <= 0x43) {
        dev_type = SYNTIANT_NDP200A0;
        goto out;
    }

    /* 0x48 -> 0x4B ndp115-A0 */
    if (dev_id >= 0x48 && dev_id <= 0x4B) {
        dev_type = SYNTIANT_NDP115A0;
        goto out;
    }

    /* 0x4c -> 0x50 ndp250-A0 */
    if (dev_id <= 0x50) {
        dev_type = SYNTIANT_NDP250A0;
        goto out;
    }
out:
    return dev_type;
}

uint32_t ndp_get_scratch_address(struct syntiant_ndp_device_s *ndp)
{
    uint32_t addr = 0;
    switch (sc2_get_device_type(ndp)) {
    case SYNTIANT_NDP120B0:
    case SYNTIANT_NDP120B1:
    case SYNTIANT_NDP200A0:
        addr = NDP120_ILIB_SCRATCH_ORIGIN;
        break;
    case SYNTIANT_NDP115A0:
        addr = NDP115_ILIB_SCRATCH_ORIGIN;
        break;
    case SYNTIANT_NDP250A0:
        addr = NDP250_ILIB_SCRATCH_ORIGIN;
        break;
    default:
        break;
    }
    return addr;
}

uint32_t ndp_get_scratch_length(struct syntiant_ndp_device_s *ndp)
{
    uint32_t length = 0;
    switch (sc2_get_device_type(ndp)) {
    case SYNTIANT_NDP120B0:
    case SYNTIANT_NDP120B1:
    case SYNTIANT_NDP200A0:
    case SYNTIANT_NDP115A0:
        length = NDP120_ILIB_SCRATCH_LENGTH;
        break;
    case SYNTIANT_NDP250A0:
        length = NDP250_ILIB_SCRATCH_LENGTH;
        break;
    default:
        break;
    }
    return length;
}

uint32_t ndp_get_mcu_open_ram_address(struct syntiant_ndp_device_s *ndp)
{
    uint32_t address;
    switch (sc2_get_device_type(ndp)) {
    case SYNTIANT_NDP250A0:
      address = NDP250_MCU_OPEN_RAM_BGN;
      break;
    default:
      address = NDP120_MCU_OPEN_RAM_BGN;
      break;
    }
    return address;
}

int toggle_all_pdmctl_update(struct syntiant_ndp_device_s *ndp) {
    unsigned int i;
    int s;
    uint32_t pdmctl_data, adx;


    for(i=0; i < NDP_DSP_CONFIG_PDMCTL_COUNT; ++i) {
        adx = NDP_DSP_CONFIG_PDMCTL(i);
        s = ndp_mcu_read(adx, &pdmctl_data);
        if(s) goto error;

        pdmctl_data = NDP_DSP_CONFIG_PDMCTL_UPDATE_MASK_INSERT(pdmctl_data, 0);
        s = ndp_mcu_write(adx, pdmctl_data);
        if (s) goto error;

        /* toggle=1 */
        pdmctl_data = NDP_DSP_CONFIG_PDMCTL_UPDATE_MASK_INSERT(pdmctl_data, 1);
        s = ndp_mcu_write(adx, pdmctl_data);
        if (s) goto error;

        /* toggle=0 */
        pdmctl_data = NDP_DSP_CONFIG_PDMCTL_UPDATE_MASK_INSERT(pdmctl_data, 0);
        s = ndp_mcu_write(adx, pdmctl_data);
        if (s) goto error;
    }

error:
    return s;
}

int
syntiant_ndp120_config_clk_div(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_clk_div_t *config)
{
    uint32_t data, main_clk;
    uint32_t adx, payload_in_MSB = 0;
    int s0, s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp120_config_clk_div_t  config_out = {0};

    DEBUG_PRINTF("->> syntiant_ndp120_config_clk_div...\n");
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    if (!config->set && !config->get) goto error;

    /* mcu clkdiv */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL0, &data);
    if (s) goto error;
    config_out.mcuclkdiv = NDP_CHIP_CONFIG_CLKCTL0_MCUCLKDIV_EXTRACT(data);
    s = ndp_internal_state.get_main_clk_freq(ndp, &main_clk);
    if (s) {
        goto error;
    }

    if (syntiant_ndp120_get_dsp_fw_pointer(ndp)) {
        /* send MB to disable WFI */
        s = syntiant_ndp120_dev_wfi_control(ndp, NDP120_WFI_DISABLE);
        if (s) goto error;
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_DIV_MCUCLKDIV) {
        /* set the mcuclkdiv value so that core clk is > 1MHz */
        if (main_clk / config->mcuclkdiv < SYNTIANT_NDP120_DEFAULT_SPI_SPEED) {
            config->mcuclkdiv
                = main_clk / SYNTIANT_NDP120_DEFAULT_SPI_SPEED - 1;
        }
        config_out.mcuclkdiv = config->mcuclkdiv;

        adx = NDP120_DSP_MB_H2D_ADDR;
        payload_in_MSB = NDP120_H2D_MB_SET_PAYLOAD(payload_in_MSB,
                                                   config->mcuclkdiv);
        s = syntiant_ndp120_write_block(ndp, 1, adx, &payload_in_MSB,
                                        sizeof(uint32_t));
        if (s) goto error;
        s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            NDP120_DSP_MB_H2D_EXT_MCU_CLK_DIV, NULL);
        if (s) goto error;
    }

    if (syntiant_ndp120_get_dsp_fw_pointer(ndp)) {
        /* send MB to reenable WFI */
        s = syntiant_ndp120_dev_wfi_control(ndp, NDP120_WFI_ENABLE);
        if (s) goto error;
    }

error:
    *config = config_out;
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;

    return s;
}

int
syntiant_ndp120_config_pdm_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_pdm_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int need_to_reconfigure;
    uint32_t data;
    uint32_t adx, fw_st_ptr;
    uint32_t valid;
    uint32_t pdm_valid[AUDIO_INTERFACE_COUNT];
    uint32_t decimation;
    uint32_t main_clk = 0;
    uint32_t main_clk_at_last_config = 0;
    unsigned int pdm_mode;

    if (!config->set && !config->get) {
        DEBUG_PRINTF("not get or set, returning\n");
        goto error;
    }

    DEBUG_PRINTF(
        "PDM: get=%#x set=%#x interface=%u sample_rate=%u pdm_rate=%u clk_mode=%u mode=%u clk=%u\n",
        config->get,  config->set, config->interface, config->sample_rate,
        config->pdm_rate, config->clk_mode, config->mode, config->clk);

    s = syntiant_ndp120_scratch_get_pdm_valid(ndp, pdm_valid);
    if (s) goto error;

    s = syntiant_ndp120_scratch_get_valid(ndp, &valid);
    if (s && s != SYNTIANT_NDP_ERROR_CRC) goto error;
    s = 0;

    /* GET/SET CACHED PARAMS:  */
    /* sample_rate             */
    /* rate                    */
    /* clk_mode                */
    /* mode                    */

    /* main clock */
    s = ndp_internal_state.get_main_clk_freq(ndp, &main_clk);
    if (s) goto error;
    DEBUG_PRINTF("using main clock of %d\n", main_clk);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_PDM_PDM_RATE) {
        if ((main_clk % config->pdm_rate ||
            (main_clk / config->pdm_rate) % 2) && config->clk_mode !=
            SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_EXTERNAL) {
            /* since pdm_clk_out_div = main_clk / (pdm_rate * 2),
                main_clk should be an even mutliple of pdm_rate. */
            DEBUG_PRINTF("Error: main clk is not exactly an even multiple"
                " of pdm rate\n");
            s = SYNTIANT_NDP_ERROR_INVALID_PDM_CLK_DIV;
            goto error;
        }
    }

    /* main clock from last time we ran this config;
       if it changes, we need to re-do the config */

    /* this param not affected by interface number */
    if (valid & SYNTIANT_CONFIG_PDM_MAIN_CLK_AT_LAST_CONFIG) {
        s = ndp_mcu_read(SCRATCH_PDM_MAIN_CLK_AT_LAST_CONFIG_ADX, &main_clk_at_last_config);
        if (s) goto error;
    }

    /* for the "valid" word in the scratch area, we use two bits per PDM param;
       there are two PDM audio channels, so shift left using config->interface */

    /* sample rate */
    adx = SCRATCH_PDM_SAMPLE_RATE_ADX(config->interface);
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_PDM_SAMPLE_RATE) {
        s = ndp_mcu_write(adx, config->sample_rate);
        if (s) goto error;
        pdm_valid[config->interface] |= (uint32_t)(SYNTIANT_CONFIG_PDM_SAMPLE_RATE_VALID);
        fw_st_ptr = syntiant_ndp120_get_dsp_fw_pointer(ndp);
        if (!fw_st_ptr) {
            s = SYNTIANT_NDP_ERROR_UNINIT;
            goto error;
        }
        fw_st_ptr += (uint32_t) offsetof(ndp120_dsp_fw_base_t, config.sample_rate);
        s = ndp_mcu_write(fw_st_ptr, config->sample_rate);
        if (s) goto error;
    } else if (pdm_valid[config->interface] & (uint32_t)(SYNTIANT_CONFIG_PDM_SAMPLE_RATE_VALID)) {
        s = ndp_mcu_read(adx, &config->sample_rate);
        if (s) goto error;
        config->set |= SYNTIANT_NDP120_CONFIG_SET_PDM_SAMPLE_RATE;
    } else {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }

    /* pdm rate */
    adx = SCRATCH_PDM_RATE_ADX(config->interface);
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_PDM_PDM_RATE) {
        s = ndp_mcu_write(adx, config->pdm_rate);
        if (s) goto error;
        pdm_valid[config->interface] |= (uint32_t)(SYNTIANT_CONFIG_PDM_RATE_VALID);
    } else if (pdm_valid[config->interface] & (uint32_t)(SYNTIANT_CONFIG_PDM_RATE_VALID)) {
        s = ndp_mcu_read(adx, &config->pdm_rate);
        if (s) goto error;
        config->set |= SYNTIANT_NDP120_CONFIG_SET_PDM_PDM_RATE;
    } else {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }

    /* pdm clk_mode */
    adx = SCRATCH_PDM_CLK_MODE_ADX(config->interface);
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_PDM_CLK_MODE) {
        s = ndp_mcu_write(adx, config->clk_mode);
        if (s) goto error;
        pdm_valid[config->interface] |= (uint32_t)(SYNTIANT_CONFIG_PDM_CLK_MODE_VALID);
    } else if (pdm_valid[config->interface] & (uint32_t)(SYNTIANT_CONFIG_PDM_CLK_MODE_VALID)) {
        s = ndp_mcu_read(adx, &config->clk_mode);
        if (s) goto error;
        config->set |= SYNTIANT_NDP120_CONFIG_SET_PDM_CLK_MODE;
    } else {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }

    /* pdm mode */
    adx = SCRATCH_PDM_MODE_ADX(config->interface);
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_PDM_MODE) {
        s = ndp_mcu_write(adx, config->mode);
        if (s) goto error;
        pdm_valid[config->interface] |= (uint32_t)(SYNTIANT_CONFIG_PDM_MODE_VALID);
    } else if (pdm_valid[config->interface] & (uint32_t)(SYNTIANT_CONFIG_PDM_MODE_VALID)) {
        s = ndp_mcu_read(adx, &config->mode);
        if (s) goto error;
        config->set |= SYNTIANT_NDP120_CONFIG_SET_PDM_MODE;
    } else {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }

    s = syntiant_ndp120_scratch_set_pdm_valid(ndp, pdm_valid);
    if (s) goto error;

    s = syntiant_ndp120_scratch_set_valid(ndp, valid);
    if (s) goto error;

    need_to_reconfigure = (main_clk != main_clk_at_last_config) || config->set;
    if (!need_to_reconfigure) {
        /* skip configuring */
        goto error;
    }

    /*                         */
    /* ACTUAL CONFIGURATION    */
    /*                         */

    decimation = config->pdm_rate / config->sample_rate;
    /* Make decimation a multiple of 4 */
    decimation = (decimation + 3U) & ~3U;
    /* frphasestep = config->pdm_rate / (decimation * config->sample_rate);
       frphasestep always calculates to 1 */
    DEBUG_PRINTF(
        "PDM: pdm_rate=%u sample_rate=%u decimation=%u frphasestep=%u\n",
        config->pdm_rate, config->sample_rate, decimation,
        config->pdm_rate / (decimation * config->sample_rate));

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_PDM_CLK) {

        /* clear enable */
        s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCTL(config->interface), &data);
        if (s) goto error;
        data = NDP_DSP_CONFIG_PDMCTL_ENABLE_MASK_INSERT(data, 0);
        data = NDP_DSP_CONFIG_PDMCTL_RSTB_INSERT(data, 1);
        s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCTL(config->interface), data);
        if (s) goto error;

        /* set decimation */
        s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCFG_A(config->interface), &data);
        if (s) goto error;
        data = NDP_DSP_CONFIG_PDMCFG_A_DECIMATION_MASK_INSERT(data, decimation);
        s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCFG_A(config->interface), data);
        if (s) goto error;

        /* disable I2S */
        s = ndp_mcu_read(NDP_DSP_CONFIG_I2SCTL(config->interface), &data);
        if (s) goto error;
        data = NDP_DSP_CONFIG_I2SCTL_ENABLE_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP_DSP_CONFIG_I2SCTL(config->interface), data);
        if (s) goto error;

        if (config->clk == SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_OFF) {
            s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCTL(config->interface), &data);
            if (s) goto error;
            /* disable edges */
            data = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_MASK_INSERT( data, 0);
            data = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_MASK_INSERT( data, 0);
            /* disable enable */
            data = NDP_DSP_CONFIG_PDMCTL_ENABLE_MASK_INSERT(data, 0);

            s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCTL(config->interface), data);
            if (s) goto error;

            /* clear rstb to ensure clear start next time */
            data = NDP_DSP_CONFIG_PDMCTL_RSTB_MASK_INSERT(data, 0);
            s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCTL(config->interface), data);
            if (s) goto error;

            s = ndp_mcu_read(NDP_CHIP_CONFIG_AUDCTRL(config->interface), &data);
            if (s) goto error;

            data = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_MASK_INSERT(data, 0);
            data = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_MASK_INSERT(data, 0);
            data = NDP_CHIP_CONFIG_AUDCTRL_OE_MASK_INSERT(data, 0);
            data = NDP_CHIP_CONFIG_AUDCTRL_IE_MASK_INSERT(data, 0);
            data = NDP_CHIP_CONFIG_AUDCTRL_MODE_MASK_INSERT(data, 0);

            s = ndp_mcu_write(NDP_CHIP_CONFIG_AUDCTRL(config->interface), data);
            if (s) goto error;

            DEBUG_PRINTF(">>> pdm clk set OFF\n");
            /* notify MCU to clean up inference state */
            s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
                    NDP_MBIN_REQUEST_RESET_INFERENCE_STATE, NULL);
            if (s) goto error;

        } else if (config->clk == SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_ON) {
            uint32_t pdmctl;
            uint32_t audctrl;
            uint32_t msg = 0;

            /* At this point, NN synpkg could have been loaded, so issue dsp restart,
               before pdm enable. But need to ensure dsp is loaded already before
               issuing dsp restart */
            if (ndp->d.ndp120.dsp_fw_loaded) {
                s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
                                     NDP120_DSP_MB_H2D_RESTART, &msg);
                if (s) {
                    DEBUG_PRINTF("Error %d in sending DSP restart\n", s);
                    goto error;
                }
                if (msg) {
                    DEBUG_PRINTF("Error in completing DSP restart %s:%d\n",
                        __FILE__, __LINE__);
                    goto error;
                }
            }

            /* pdmcfg_a.pdm_bypass = 0 */
            /* pdmcfg_a.pdmsiltstage2bypass = 0 */
            s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCFG_A(config->interface), &data);
            if (s) goto error;
            data = NDP_DSP_CONFIG_PDMCFG_A_PDMBYPASS_MASK_INSERT(data, 0);
            data = NDP_DSP_CONFIG_PDMCFG_A_PDMFILTSTAGE2BYPASS_MASK_INSERT(data, 0);
            s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCFG_A(config->interface), data);
            if (s) goto error;

            /* read pdmctl and audctrl */
            s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCTL(config->interface), &pdmctl);
            if (s) goto error;
            s = ndp_mcu_read(NDP_CHIP_CONFIG_AUDCTRL(config->interface), &audctrl);
            if (s) goto error;

            /* pdmctl.enable = 1, pdmctl.rstb = 1*/
            pdmctl = NDP_DSP_CONFIG_PDMCTL_ENABLE_INSERT(pdmctl, 1);
            DEBUG_PRINTF("clk mode: %d\n", config->clk_mode);

        switch(config->clk_mode) {
            case SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_EXTERNAL:

                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PDMCLKOUTNEEDED_MASK_INSERT(audctrl, 0);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_INSERT(audctrl, 1);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_MASK_INSERT(audctrl, 0);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_OE_MASK_INSERT(audctrl, 0);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_IE_MASK_INSERT(audctrl, 0x5);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_MODE_MASK_INSERT(audctrl, NDP_CHIP_CONFIG_AUDCTRL_MODE_PDM_IN);

                switch (config->mode) {
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_LEFT:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_INSERT(pdmctl, 1);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_MASK_INSERT(pdmctl, 0);
                        break;
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_RIGHT:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_MASK_INSERT(pdmctl, 0);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_INSERT(pdmctl, 1);
                        break;
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_STEREO:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_INSERT(pdmctl, 1);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_INSERT(pdmctl, 1);
                        break;
                }
            break;
            case SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_INTERNAL:
            case SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_THROUGH:
                if (config->clk_mode ==
                    SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_INTERNAL) {
                    pdm_mode = NDP_CHIP_CONFIG_AUDCTRL_MODE_PDM_OUT;
                } else {
                    pdm_mode = NDP_CHIP_CONFIG_AUDCTRL_MODE_PDM_THRU;
                }

                /* audctrl */
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PDMCLKOUTNEEDED_INSERT(audctrl, 1);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_MODE_MASK_INSERT(audctrl, pdm_mode);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PDMCLKOUTDIV_MASK_INSERT(audctrl, main_clk / 2 / config->pdm_rate);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_INSERT(audctrl, 1);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_MASK_INSERT(audctrl, 0);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_OE_MASK_INSERT(audctrl, 1);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_IE_MASK_INSERT(audctrl, 0x7);

                switch (config->mode) {
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_LEFT:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_INSERT(pdmctl, 1);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_MASK_INSERT(pdmctl, 0);
                        break;
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_RIGHT:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_MASK_INSERT(pdmctl, 0);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_INSERT(pdmctl, 1);
                        break;
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_STEREO:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_INSERT(pdmctl, 1);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_INSERT(pdmctl, 1);
                        break;
                }
                break;
            case SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_DUAL_INTERNAL:
                /* audctrl */
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PDMCLKOUTNEEDED_INSERT(audctrl, 1);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_MODE_MASK_INSERT(audctrl, NDP_CHIP_CONFIG_AUDCTRL_MODE_PDM_OUT);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_PDMCLKOUTDIV_MASK_INSERT(audctrl, main_clk / 2 / config->pdm_rate);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_OE_MASK_INSERT(audctrl, 3);
                audctrl = NDP_CHIP_CONFIG_AUDCTRL_IE_MASK_INSERT(audctrl, 0x7);

                switch (config->mode) {
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_LEFT:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_INSERT(pdmctl, 1);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_MASK_INSERT(pdmctl, 0);
                        audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_INSERT(audctrl, 1);
                        audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_MASK_INSERT(audctrl, 0);
                        break;
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_RIGHT:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_MASK_INSERT(pdmctl, 0);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_INSERT(pdmctl, 1);
                        audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_MASK_INSERT(audctrl, 0);
                        audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_INSERT(audctrl, 1);
                        break;
                    case SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_STEREO:
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_POSEDGEENABLE_INSERT(pdmctl, 1);
                        pdmctl = NDP_DSP_CONFIG_PDMCTL_NEGEDGEENABLE_INSERT(pdmctl, 1);
                        audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_INSERT(audctrl, 1);
                        audctrl = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_INSERT(audctrl, 1);
                        break;
                }
                break;
            }

            s = ndp_mcu_write(NDP_CHIP_CONFIG_AUDCTRL(config->interface), audctrl);
            if (s) goto error;
            s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCTL(config->interface), pdmctl);
            if (s) goto error;

            DEBUG_PRINTF(">>> pdm clk set ON\n");
        }

        s = ndp_mcu_write(SCRATCH_PDM_MAIN_CLK_AT_LAST_CONFIG_ADX, main_clk);
        if (s) goto error;
        valid |= SYNTIANT_CONFIG_PDM_MAIN_CLK_AT_LAST_CONFIG;

        s = toggle_all_pdmctl_update(ndp);
        if (s) goto error;

        if (config->clk == SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_ON &&
            ndp->d.ndp120.dsp_fw_loaded) {
            /* Need to initialize sensors whose initializations
               require pdm clock being on */
            s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
                   NDP120_DSP_MB_H2D_EXT_VAD_SENSOR_INIT, NULL);
            if (s) goto error;
        }

    } else {
        adx = NDP_DSP_CONFIG_PDMCTL(config->interface);
        s = ndp_mcu_read(adx, &data);
        if (s) goto error;
        config->clk = NDP_DSP_CONFIG_PDMCTL_ENABLE_EXTRACT(data);
        config->set |= SYNTIANT_NDP120_CONFIG_SET_PDM_CLK;

    }

    s = syntiant_ndp120_scratch_set_pdm_valid(ndp, pdm_valid);
    if (s) goto error;

    s = syntiant_ndp120_scratch_set_valid(ndp, valid);
    if (s) goto error;

error:
    return s;
}

int
syntiant_ndp120_config_pdm(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_pdm_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_pdm_no_sync(ndp, config);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp120_set_ema_setting_based_on_volt(
            struct syntiant_ndp_device_s *ndp, int operating_voltage)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data, ema;

    if (operating_voltage == PLL_PRESET_OP_VOLTAGE_0p9) {
        ema = SYNTIANT_NDP120_EMA_7;
    } else if (operating_voltage == PLL_PRESET_OP_VOLTAGE_1p0 ||
        operating_voltage == PLL_PRESET_OP_VOLTAGE_1p1) {
        ema = SYNTIANT_NDP120_EMA_4;
    } else {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }

    /* chip_config.mem.margin_read = ema; */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_MEM, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_MEM_MARGIN_READ_MASK_INSERT(data, ema);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_MEM, data);
    if (s) goto error;

    /* chip_config.dsp_mem_assist.margin_read = ema; */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_DSP_MEM_ASSIST, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_DSP_MEM_ASSIST_MARGIN_READ_MASK_INSERT(data, ema);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_DSP_MEM_ASSIST, data);
    if (s) goto error;

    /* dnn_config.dnnmemcfg.ema = ema; */
    s = ndp_mcu_read(NDP_DNN_CONFIG_DNNMEMCFG, &data);
    if (s) goto error;
    data = NDP_DNN_CONFIG_DNNMEMCFG_EMA_MASK_INSERT(data, ema);
    s = ndp_mcu_write(NDP_DNN_CONFIG_DNNMEMCFG, data);
    if (s) goto error;

error:
    return s;
}

int
syntiant_ndp120_config_get_sample_ready(struct syntiant_ndp_device_s *ndp,
        uint32_t *enable)
{
    int s0;
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t fw_st_ptr;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    fw_st_ptr = syntiant_ndp120_get_dsp_fw_pointer(ndp);
    if (!fw_st_ptr) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }

    fw_st_ptr += (uint32_t) offsetof(ndp120_dsp_fw_base_t,
            config.notify_on_sample_ready);
    s = ndp_mcu_read(fw_st_ptr, enable);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp120_config_notify_on_sample_ready_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t enable)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t fw_st_ptr;

    fw_st_ptr = syntiant_ndp120_get_dsp_fw_pointer(ndp);
    if (!fw_st_ptr) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }

    fw_st_ptr += (uint32_t) offsetof(ndp120_dsp_fw_base_t, config.notify_on_sample_ready);

    s = ndp_mcu_write(fw_st_ptr, enable);
    if (s) goto error;

error:
    return s;
}

int
syntiant_ndp120_config_notify_on_sample_ready(struct syntiant_ndp_device_s *ndp, uint32_t enable)
{
    int s0;
    int s = SYNTIANT_NDP_ERROR_NONE;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    /* Before turning on sample ready interrupt, we need to retrieve DSP's
    PCM ring buffer pointers and save them to ilib */
    if (enable) {
        s = syntiant_ndp120_init_ring_buffer_pointers_no_sync(ndp, 0);
        if (s) goto error;
    }

    s = syntiant_ndp120_config_notify_on_sample_ready_no_sync(ndp, enable);
    if (s) {
        goto error;
    }

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp120_config_mic_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_mic_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    ndp120_dsp_fw_mic_settings_t mic_settings = { 0 };
    uint32_t addr = ndp->d.ndp120.dsp_fw_state_addr;

    if (!addr) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }
    addr += (uint32_t)offsetof(ndp120_dsp_fw_state_t, mic_settings);

    DEBUG_PRINTF(
        "MIC: get=%#x set=%#x mic=%u sensitivity=%d delay=%u\n",
        config->get, config->set, config->mic, config->sensitivity, config->delay);

    s = ndp_mcu_read_block(addr, &mic_settings, sizeof(mic_settings));
    if (s) {
        DEBUG_PRINTF("config_mic read block failed s=%d\n", s);
        goto error;
    }

    if (config->set) {
        mic_settings.sensitivity[config->mic] = config->sensitivity;
        mic_settings.delay[config->mic] = config->delay;
        s = ndp_mcu_write_block(addr, &mic_settings, sizeof(mic_settings));
        if (s) {
            DEBUG_PRINTF("config_mic write block failed s=%d\n", s);
            goto error;
        }
        s = ndp_mcu_read_block(addr, &mic_settings, sizeof(mic_settings));
        if (s) {
            DEBUG_PRINTF("config_mic read block failed s=%d\n", s);
            goto error;
        }
    }

    if (config->get) {
        config->sensitivity = mic_settings.sensitivity[config->mic];
        config->delay = mic_settings.delay[config->mic];
    }

error:
    return s;
}

int syntiant_ndp120_config_mic(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_mic_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_mic_no_sync(ndp, config);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp120_config_decimation_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_decimation_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data, old_data;


    if (!config->set && !config->get) {
        DEBUG_PRINTF("not get or set, returning\n");
        goto error;
    }

    DEBUG_PRINTF(
        "DECIMATION: get=%#x set=%#x mic=%u inshift=%u outshift=%u\n",
        config->get,  config->set, config->mic, config->inshift, config->outshift);

    s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCFG_B(config->mic), &data);
    if (s) goto error;
    old_data = data;

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_DECIMATION_INSHIFT) {
        data = NDP_DSP_CONFIG_PDMCFG_B_INSHIFT_MASK_INSERT(data, config->inshift);
    } else {
        config->inshift = NDP_DSP_CONFIG_PDMCFG_B_INSHIFT_EXTRACT(data);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_DECIMATION_OUTSHIFT) {
        data = NDP_DSP_CONFIG_PDMCFG_B_OUTSHIFT_MASK_INSERT(data, config->outshift);
    } else {
        config->outshift = NDP_DSP_CONFIG_PDMCFG_B_OUTSHIFT_EXTRACT(data);
    }

    if (old_data != data) {
        s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCFG_B(config->mic), data);
        if (s) goto error;
        s = toggle_all_pdmctl_update(ndp);
        if (s) goto error;
    }

error:
    return s;
}

int syntiant_ndp120_config_decimation(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_decimation_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_decimation_no_sync(ndp, config);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp120_config_gain_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_gain_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int updated = 0;
    uint32_t data, old_data;

    if (!config->set && !config->get) {
        DEBUG_PRINTF("not get or set, returning\n");
        goto error;
    }

    DEBUG_PRINTF(
        "GAIN: get=%#x set=%#x mic=%u decrmovalmode=%u agcshiftdir=%u "
        "agcshiftcnt=%u agcfingrainmul=%#x zcgainchange=%u\n",
        config->get, config->set, config->mic, config->dcremovalmode,
        config->agcshiftdir, config->agcshiftcnt,
        config->agcfinegrainmul, config->zcgainchange);

    /* pdmcfg_b */
    s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCFG_B(config->mic), &data);
    if (s) goto error;
    old_data = data;

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_GAIN_DCREMOVALMODE) {
        data = NDP_DSP_CONFIG_PDMCFG_B_DCREMOVALMODE_MASK_INSERT(data,
            config->dcremovalmode);
    } else {
        config->dcremovalmode
            = NDP_DSP_CONFIG_PDMCFG_B_DCREMOVALMODE_EXTRACT(data);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_GAIN_DCSTATICREMVAL) {
        data = NDP_DSP_CONFIG_PDMCFG_B_DCSTATICREMVAL_MASK_INSERT(data,
            config->dcstaticremval);
    } else {
        config->dcstaticremval
            = NDP_DSP_CONFIG_PDMCFG_B_DCSTATICREMVAL_EXTRACT(data);
    }

    if (old_data != data) {
        s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCFG_B(config->mic), data);
        if (s) goto error;
        updated = 1;
    }

    /* misccfg */
    s = ndp_mcu_read(NDP_DSP_CONFIG_MISCCFG(config->mic), &data);
    if (s) goto error;
    old_data = data;

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_GAIN_AGCSHIFTDIR) {
        data = NDP_DSP_CONFIG_MISCCFG_AGCSHIFTDIR_MASK_INSERT(data,
            config->agcshiftdir);
    } else {
        config->agcshiftdir
            = NDP_DSP_CONFIG_MISCCFG_AGCSHIFTDIR_EXTRACT(data);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_GAIN_AGCSHIFTCNT) {
        data = NDP_DSP_CONFIG_MISCCFG_AGCSHIFTCNT_MASK_INSERT(data,
            config->agcshiftcnt);
    } else {
        config->agcshiftcnt
            = NDP_DSP_CONFIG_MISCCFG_AGCSHIFTCNT_EXTRACT(data);
    }

    if(config->set & SYNTIANT_NDP120_CONFIG_SET_GAIN_AGCFINEGRAINMUL) {
        data = NDP_DSP_CONFIG_MISCCFG_AGCFINEGRAINMUL_MASK_INSERT(data,
            config->agcfinegrainmul);
    } else {
        config->agcfinegrainmul
            = NDP_DSP_CONFIG_MISCCFG_AGCFINEGRAINMUL_EXTRACT(data);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_GAIN_ZCGAINCHANGE) {
        data = NDP_DSP_CONFIG_MISCCFG_ZCGAINCHANGEENABLE_MASK_INSERT(data,
                    config->zcgainchange);
    } else {
        config->zcgainchange
            = NDP_DSP_CONFIG_MISCCFG_ZCGAINCHANGEENABLE_EXTRACT(data);
    }

    if (old_data != data) {
        s = ndp_mcu_write(NDP_DSP_CONFIG_MISCCFG(config->mic), data);
        if (s) goto error;
        updated = 1;
    }

    if (updated) {
        s = toggle_all_pdmctl_update(ndp);
        if (s) goto error;
    }

error:
    return s;
}

int syntiant_ndp120_config_gain(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_gain_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_gain_no_sync(ndp, config);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp120_config_farrow_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_farrow_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data, old_data;

    if (!config->set && !config->get) {
        DEBUG_PRINTF("not get or set, returning\n");
        goto error;
    }

    DEBUG_PRINTF(
        "FARROW: get=%#x set=%#x interface=%u bypass=%u phase_step=%#x\n",
        config->get,  config->set, config->interface, config->bypass,
        config->phase_step);

    /* pdmcfg_b */
    s = ndp_mcu_read(NDP_DSP_CONFIG_FARROWCFG(config->interface), &data);
    if (s) goto error;
    old_data = data;

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_FARROW_BYPASS) {
        data = NDP_DSP_CONFIG_FARROWCFG_BYPASS_FARROW_MASK_INSERT(data, config->bypass);
    } else {
        config->bypass = NDP_DSP_CONFIG_FARROWCFG_BYPASS_FARROW_EXTRACT(data);
    }

    if(config->set & SYNTIANT_NDP120_CONFIG_SET_FARROW_PHASE_STEP) {
        data = NDP_DSP_CONFIG_FARROWCFG_FRPHASESTEP_MASK_INSERT(data, config->phase_step);
    } else {
        config->phase_step = NDP_DSP_CONFIG_FARROWCFG_FRPHASESTEP_EXTRACT(data);
    }

    if (old_data != data) {
        s = ndp_mcu_write(NDP_DSP_CONFIG_FARROWCFG(config->interface), data);
        if (s) goto error;
        s = toggle_all_pdmctl_update(ndp);
        if (s) goto error;
    }

error:
    return s;
}

int syntiant_ndp120_config_farrow(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_farrow_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_farrow_no_sync(ndp, config);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

#define BWCOEF_GET_SET(coef_u, coef_l) do { \
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_BWCOEF_##coef_u) { \
        value = config->coef_l; \
        if (value == 0) { \
            value = NDP_DSP_CONFIG_BWCOEF_##coef_u##_CFG_DEFAULT; \
        } \
        data = NDP_DSP_CONFIG_BWCOEF_##coef_u##_CFG_BWCOEF_##coef_u##_INSERT(0, value); \
        s = ndp_mcu_write(NDP_DSP_CONFIG_BWCOEF_##coef_u##_CFG(config->mic), data); \
        if (s) goto error; \
        updated = 1; \
    } else { \
        s = ndp_mcu_read(NDP_DSP_CONFIG_BWCOEF_##coef_u##_CFG(config->mic), &data); \
        if (s) goto error; \
        config->coef_l = NDP_DSP_CONFIG_BWCOEF_##coef_u##_CFG_BWCOEF_##coef_u##_EXTRACT(data); \
    } \
} while (0)

int syntiant_ndp120_config_bwcoef_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_bwcoef_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data, value;
    int updated = 0;

    if (!config->set && !config->get) {
        goto error;
    }

    if (config->set && config->get) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto error;
    }

    DEBUG_PRINTF(
        "BWCOEFF: get=%#x set=%#x mic=%u a1=%u a2=%u b0=%u b1=%u b2=%u\n",
        config->get, config->set, config->mic,
        config->a1, config->a2, config->b0, config->b1, config->b2);

    BWCOEF_GET_SET(A1, a1);
    BWCOEF_GET_SET(A2, a2);
    BWCOEF_GET_SET(B0, b0);
    BWCOEF_GET_SET(B1, b1);
    BWCOEF_GET_SET(B2, b2);

    if (updated) {
        s = toggle_all_pdmctl_update(ndp);
        if (s) goto error;
    }

error:
    return s;
}

int syntiant_ndp120_config_bwcoef(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_bwcoef_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_bwcoef_no_sync(ndp, config);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp120_dev_wfi_control(struct syntiant_ndp_device_s *ndp,
        syntiant_ndp120_wfi_control_t wfi_control)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t adx, payload_in_MSB = 0;
    adx = NDP120_DSP_MB_H2D_ADDR;
    payload_in_MSB = NDP120_H2D_MB_SET_PAYLOAD(payload_in_MSB, (uint32_t) wfi_control);
    s = syntiant_ndp120_write_block(ndp, 1, adx, &payload_in_MSB,
                                    sizeof(uint32_t));
    if (s) goto error;
    s = syntiant_ndp120_do_mailbox_req_no_sync(
        ndp, NDP120_DSP_MB_H2D_EXT_WFI_CONTROL, NULL);
    if (s) goto error;
    /* send H2M MB */
    s = syntiant_ndp120_do_mailbox_req_no_sync(
        ndp, wfi_control ?
            NDP_MBIN_REQUEST_WFI_CONTROL_ON : NDP_MBIN_REQUEST_WFI_CONTROL_OFF,
            NULL);
    if (s) goto error;
error:
    return s;
}

int
syntiant_ndp120_config_mcu_orchestrator
(struct syntiant_ndp_device_s * ndp, syntiant_ndp120_mcu_orch_t * config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int s0;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_config_mcu_orchestrator_no_sync(ndp, config);
    if(s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;

}

int
syntiant_ndp120_config_mcu_orchestrator_no_sync
(struct syntiant_ndp_device_s * ndp, syntiant_ndp120_mcu_orch_t * config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t graph_addr = ndp->d.ndp120.mcu_fw_orchestrator_graph_addr;
    struct ndp120_nn_graph nn;
    ndp120_nno_node_t *node;

    s = ndp_mcu_read_block(graph_addr, &nn, sizeof(nn));
    if (s) goto error;

    if (config->set & SYNTIANT_NDP120_SET_NUM_NODES) {
        nn.num_nodes = config->num_nodes;
    } else {
        config->num_nodes = nn.num_nodes;
    }
    if (config->set & SYNTIANT_NDP120_SET_FLOWMAP) {
        nn.flowmap = config->flowmap;
    } else {
        config->flowmap = nn.flowmap;
    }
    if (config->set & SYNTIANT_NDP120_SET_ENABLE_CASCADE) {
        nn.enable_cascade = config->enable_cascade;
        nn.nn_output = (uint8_t) (config->node_idx & 0xff);
    } else {
        config->enable_cascade = nn.enable_cascade;
        nn.nn_output = 0xff; /*enable host notification from any NN*/
    }

    if (config->node_idx >= MAX_NDP120_NNGRAPH_NODES) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto error;
    }

    node = &nn.nn_graph[config->node_idx];
    if (config->set & SYNTIANT_NDP120_SET_NODE) {
        memset(node, 0, sizeof (*node));
        node->id = config->id;
        node->flowset_id = config->flow_id;
        node->status = config->status;
        node->type = config->type;
        node->action = config->action;
        node->num_inputs = config->num_inputs;
        node->num_outputs = config->num_outputs;
        node->timeout = config->orch_timeout;
        node->preroll = config->preroll;
        node->src_buffer = config->src_buffer;
        memcpy(&node->input, &config->input_edges, sizeof(node->input));
        memcpy(&node->next_ids, &config->next_ids, sizeof(node->next_ids));
    } else {
        config->id = node->id;
        config->flow_id = node->flowset_id;
        config->status = node->status;
        config->type = node->type;
        config->action = node->action;
        config->num_inputs = node->num_inputs;
        config->num_outputs = node->num_outputs;
        config->orch_timeout = node->timeout;
        config->preroll = node->preroll;
        config->src_buffer = node->src_buffer;
        memcpy(&config->input_edges, &node->input, sizeof(config->input_edges));
        memcpy(&config->next_ids, &node->next_ids, sizeof(config->next_ids));
    }

    if (config->set) {
        s = ndp_mcu_write_block(graph_addr, &nn, sizeof(nn));
        if (s) goto error;
    }

error:
    return s;
}

int syntiant_ndp_dsp_flow_setup_reset(ndp_dsp_data_flow_setup_t *setup)
{
    memset(setup, 0, sizeof(*setup));
    return SYNTIANT_NDP_ERROR_NONE;
}

static int flow_get_chan_and_len(
    ndp_dsp_data_flow_setup_t *setup, int src,
    ndp_dsp_data_flow_rule_t **src_chan, unsigned int *src_len) {
    int s = SYNTIANT_NDP_ERROR_NONE;

    switch (src) {
    case NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO:
        *src_chan = setup->src_pcm_audio;
        *src_len = ARRAY_LEN(setup->src_pcm_audio);
        break;

    case NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION:
        *src_chan = setup->src_function;
        *src_len = ARRAY_LEN(setup->src_function);
        break;

    case NDP120_DSP_DATA_FLOW_SRC_TYPE_NN:
        *src_chan = setup->src_nn;
        *src_len = ARRAY_LEN(setup->src_nn);
        break;

    case NDP120_DSP_DATA_FLOW_SRC_TYPE_MCU:
        *src_chan = setup->src_mcu;
        *src_len = ARRAY_LEN(setup->src_mcu);
        break;

    case NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR:
        *src_chan = setup->src_sensor;
        *src_len = ARRAY_LEN(setup->src_sensor);
        break;

    default:
        s = SYNTIANT_NDP_ERROR_ARG;
    }

    return s;
}

static int
compact_flow_rules(ndp_dsp_data_flow_setup_t *setup)
{
    int s;
    int src_type;
    ndp_dsp_data_flow_setup_t temp = *setup;

    s = syntiant_ndp_dsp_flow_setup_reset(setup);
    if (s) goto out;

    /* do two things here:
     * 1) Remove gaps in rules
     * 2) Group together sets while not changing the rule order in those sets.
     */
    for (src_type = 0; src_type < NDP120_DSP_DATA_FLOW_SRC_TYPE_COUNT; src_type++) {
        ndp_dsp_data_flow_rule_t *chan;
        unsigned src_len;
        int set_id;
        if (flow_get_chan_and_len(&temp, src_type, &chan, &src_len)) continue;
        do {
            unsigned i;
            set_id = -1;
            for (i = 0; i < src_len; i++) {
                ndp_dsp_data_flow_rule_t *rule = &chan[i];
                if (!NDP120_DSP_FLOW_RULE_IS_VALID(*rule)) continue;
                if (set_id == -1) {
                    set_id = rule->set_id;
                }
                if (rule->set_id == set_id) {
                    s = syntiant_ndp_dsp_flow_setup_add_rule(setup, rule, src_type);
                    if (s) goto out;
                    NDP120_DSP_FLOW_RULE_INVALIDATE(*rule);
                }
            }
        } while(set_id !=-1);
    }
out:
    return s;
}

int
syntiant_ndp_dsp_flow_setup_del_rule(ndp_dsp_data_flow_setup_t *setup,
    const ndp_dsp_data_flow_rule_t *rule, int src_type)
{
    ndp_dsp_data_flow_rule_t *src_chan;
    unsigned int i, src_len;
    int s = SYNTIANT_NDP_ERROR_NONE;

    s = flow_get_chan_and_len(setup, src_type, &src_chan, &src_len);
    if (s) goto error;

    for(i = 0; i < src_len; ++i) {
        if (!NDP120_DSP_FLOW_RULE_IS_VALID(src_chan[i])) continue;
            DEBUG_PRINTF("i: %d src_param: %d, dst_type: %d, dst_param: %d\n",
                i, src_chan[i].src_param, src_chan[i].dst_type, src_chan[i].dst_param);
        if (src_chan[i].set_id == rule->set_id &&
            src_chan[i].src_param == rule->src_param &&
            src_chan[i].dst_type == rule->dst_type &&
            src_chan[i].dst_param == rule->dst_param) {
               NDP120_DSP_FLOW_RULE_INVALIDATE(src_chan[i]);
               s = compact_flow_rules(setup);
               break;
        }
    }
error:
    return s;
}

int
syntiant_ndp_dsp_flow_setup_get_rules(
    struct syntiant_ndp_device_s *ndp, unsigned int flowset_id,
    ndp_dsp_data_flow_setup_t *filtered_flow_setup)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    unsigned idx;
    ndp_dsp_data_flow_setup_t complete_flow_setup = {0};

    s = syntiant_ndp_dsp_flow_setup_get(ndp, &complete_flow_setup);
    if (s) {
        goto error;
    }

    for (idx = 0; idx < NDP120_PCM_DATA_FLOW_RULE_MAX; idx++) {
        if ((complete_flow_setup.src_pcm_audio[idx].set_id == flowset_id)) {
            filtered_flow_setup->src_pcm_audio[idx] = complete_flow_setup.src_pcm_audio[idx];
        }
    }
    for (idx = 0; idx < NDP120_FUNC_DATA_FLOW_RULE_MAX; idx++) {
        if ((complete_flow_setup.src_function[idx].set_id == flowset_id)) {
            filtered_flow_setup->src_function[idx] = complete_flow_setup.src_function[idx];
        }
    }
    for (idx = 0; idx < NDP120_NN_DATA_FLOW_RULE_MAX; idx++) {
        if ((complete_flow_setup.src_nn[idx].set_id == flowset_id)) {
            filtered_flow_setup->src_nn[idx] = complete_flow_setup.src_nn[idx];
        }
    }
    for (idx = 0; idx < NDP120_MCU_DATA_FLOW_RULE_MAX; idx++) {
        if ((complete_flow_setup.src_mcu[idx].set_id == flowset_id)) {
            filtered_flow_setup->src_mcu[idx] = complete_flow_setup.src_mcu[idx];
        }
    }
    for (idx = 0; idx < NDP120_SENSOR_DATA_FLOW_RULE_MAX; idx++) {
        if ((complete_flow_setup.src_sensor[idx].set_id == flowset_id)) {
            filtered_flow_setup->src_sensor[idx] = complete_flow_setup.src_sensor[idx];
        }
    }

error:
    return s;
}


int
syntiant_ndp_dsp_flow_setup_add_rule(ndp_dsp_data_flow_setup_t *setup,
    const ndp_dsp_data_flow_rule_t *rule, int src_type)
{
    ndp_dsp_data_flow_rule_t *src_chan;
    unsigned int src_len, i;
    int s = SYNTIANT_NDP_ERROR_NONE;

    s = flow_get_chan_and_len(setup, src_type, &src_chan, &src_len);
    if (s) goto error;

    for (i = 0; i < src_len; ++i) {
        if (NDP120_DSP_FLOW_RULE_IS_VALID(src_chan[i])) continue;
        src_chan[i] = *rule;
        /* done */
        goto error;
    }

    s = SYNTIANT_NDP_ERROR_NOMEM;

error:
    return s;
}

static int
syntiant_ndp120_dsp_flow_setup_validate_src_and_dst_param(
    struct syntiant_ndp_device_s *ndp, const ndp_dsp_data_flow_rule_t rule,
    syntiant_ndp120_flow_src_type_t src_type)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int valid = 0;
    uint8_t i;
    syntiant_ndp120_device_t *ndp120 = &ndp->d.ndp120;
    uint32_t *algo_id = ndp120->algo_id;
    uint32_t *sensor_id = ndp120->sensor_id;

    switch (src_type) {
    case NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION:
        for (i = 0; i < ndp120->algo_count; i++) {
            if (rule.src_param == algo_id[i]) {
                valid++;
                break;
            }
        }
        break;

    case NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR:
        for (i = 0; i < ndp120->sensor_count; i++) {
            if (rule.src_param == sensor_id[i]) {
                valid++;
                break;
            }
        }
        break;

    case NDP120_DSP_DATA_FLOW_SRC_TYPE_NN:
        if (!ndp120->num_networks || rule.src_param < ndp120->num_networks) {
            valid++;
        }
        break;

    default:
        /* we don't have a way to validate all other flow src params
           hence passthru */
        valid++;
        break;
    }

    if (!valid) {
        s = SYNTIANT_NDP_ERROR_INVALID_SRC_PARAM;
        goto error;
    }
    valid = 0;

    switch (rule.dst_type) {
    case NDP120_DSP_DATA_FLOW_DST_TYPE_FUNCTION:
        for (i = 0; i < ndp120->algo_count; i++) {
            if (rule.dst_param == algo_id[i]) {
                valid++;
                break;
            }
        }
        break;


    case NDP120_DSP_DATA_FLOW_DST_TYPE_NN:
        if (!ndp120->num_networks || rule.dst_param < ndp120->num_networks) {
            valid++;
        }
        break;

    default:
        /* we don't have a way to validate all other flow dst params
           hence passthru */
        valid++;
        break;
    }

    if (!valid) {
        s = SYNTIANT_NDP_ERROR_INVALID_DST_PARAM;
        goto error;
    }
error:
    if (s) {
        DEBUG_PRINTF("Error %s in flow rule : [%d] %s%d-->%s%d\n",
            syntiant_ndp_error_name(s), rule.set_id,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_STR(src_type), rule.src_param,
            NDP120_DSP_DATA_FLOW_RULE_DST_STR(rule), rule.dst_param);
    }
    return s;
}

static int
syntiant_ndp120_dsp_flow_setup_validate_no_sync(struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *setup)
{
    int i, s = SYNTIANT_NDP_ERROR_NONE;
    ndp_dsp_data_flow_rule_t rule;

    for (i = 0; i < NDP120_PCM_DATA_FLOW_RULE_MAX; i++) {
        rule = setup->src_pcm_audio[i];
        if (!NDP120_DSP_FLOW_RULE_IS_VALID(rule)) continue;
        s = syntiant_ndp120_dsp_flow_setup_validate_src_and_dst_param(ndp, rule,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO);
        if (s) goto error;
    }

    for (i = 0; i < NDP120_FUNC_DATA_FLOW_RULE_MAX; i++) {
        rule = setup->src_function[i];
        if (!NDP120_DSP_FLOW_RULE_IS_VALID(rule)) continue;
        s = syntiant_ndp120_dsp_flow_setup_validate_src_and_dst_param(ndp, rule,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION);
        if (s) goto error;
    }

    for (i = 0; i < NDP120_NN_DATA_FLOW_RULE_MAX; i++) {
        rule = setup->src_nn[i];
        if (!NDP120_DSP_FLOW_RULE_IS_VALID(rule)) continue;
        s = syntiant_ndp120_dsp_flow_setup_validate_src_and_dst_param(ndp, rule,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_NN);
        if (s) goto error;
    }

    for (i = 0; i < NDP120_SENSOR_DATA_FLOW_RULE_MAX; i++) {
        rule = setup->src_sensor[i];
        if (!NDP120_DSP_FLOW_RULE_IS_VALID(rule)) continue;
        s = syntiant_ndp120_dsp_flow_setup_validate_src_and_dst_param(ndp, rule,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR);
        if (s) goto error;
    }

error:
    return s;
}

int
syntiant_ndp_dsp_flow_setup_apply(struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *setup)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int s0;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp120_dsp_flow_setup_apply_no_sync(ndp, setup);
    if (s) goto error;

    /* DSP restart */
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp, NDP120_DSP_MB_H2D_RESTART,
                                               NULL);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp120_dsp_flow_setup_apply_no_sync(struct syntiant_ndp_device_s *ndp,
    ndp_dsp_data_flow_setup_t *setup)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t fw_st_adx = ndp->d.ndp120.dsp_fw_state_addr;
    syntiant_pkg_parser_state_t *pstate = &ndp->pstate;

    if (!fw_st_adx) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }
    s = compact_flow_rules(setup);
    if (s) goto error;

    if (pstate->mode == PACKAGE_MODE_DONE) {
        /* do not validate in package parsing */
        s = syntiant_ndp120_dsp_flow_setup_validate_no_sync(ndp, setup);
        if (s) goto error;
    }

    s = ndp_mcu_write_block((uint32_t) (fw_st_adx +
            offsetof(ndp120_dsp_fw_base_t, data_flow)), (void*)setup, sizeof(*setup));
    if(s) goto error;

error:
    return s;
}

int
syntiant_ndp_dsp_flow_setup_get(
    struct syntiant_ndp_device_s *ndp, ndp_dsp_data_flow_setup_t *setup)
{
    int s0;
    int s = SYNTIANT_NDP_ERROR_NONE;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;


    s = syntiant_ndp120_dsp_flow_setup_get_no_sync(ndp, setup);
    if(s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp120_dsp_flow_setup_get_no_sync(
    struct syntiant_ndp_device_s *ndp, ndp_dsp_data_flow_setup_t *setup)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t fw_st_adx = ndp->d.ndp120.dsp_fw_state_addr;

    if (!fw_st_adx) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }

    s = ndp_mcu_read_block((uint32_t) (fw_st_adx +
           offsetof(ndp120_dsp_fw_base_t, data_flow)), (void*)setup, sizeof(*setup));
    if(s) goto error;

error:
    return s;
}

int
syntiant_ndp120_dsp_flow_get_put_set_id(struct syntiant_ndp_device_s *ndp, int *set_id)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int s0;
    uint32_t adx, payload_in_MSB = 0;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;


    adx = syntiant_ndp120_get_dsp_fw_pointer(ndp);
    if (!adx) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }

    adx += (uint32_t) offsetof(ndp120_dsp_fw_base_t, data_flow_current_set_id);

    if (*set_id < 0) {
        s = ndp_mcu_read(adx, set_id);
        if (s) goto error;
    } else if (*set_id <= 255) {
        adx = NDP120_DSP_MB_H2D_ADDR;
        payload_in_MSB = NDP120_H2D_MB_SET_PAYLOAD(payload_in_MSB,
                                                        (uint32_t)*set_id);
        s = ndp_mcu_write_block(adx, &payload_in_MSB, sizeof(uint32_t));
        if (s) goto error;

        /* Send MB command to DSP to set current_set_id */
        s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            NDP120_DSP_MB_H2D_EXT_SET_ID, NULL);
        if (s) goto error;
    } else {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto error;
    }
error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp120_orch_host_notification_network(struct syntiant_ndp_device_s *ndp, int *nn_number)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t graph_addr = ndp->d.ndp120.mcu_fw_orchestrator_graph_addr;
    struct ndp120_nn_graph nn;

    s = ndp_mcu_read_block(graph_addr, &nn, sizeof(nn));
    if (s) goto error;

    nn.nn_output = (uint8_t)*nn_number;

    s = ndp_mcu_write_block(graph_addr, &nn, sizeof(nn));
    if (s) goto error;
error:
    return s;
}

#ifdef SYNTIANT_NDP120_DEBUG
#define COLUMN_DUMP(SRC_TYPE) \
    flow_get_chan_and_len(setup, SRC_TYPE, &src_chan, &src_len); \
    for(i=0;i<src_len;++i) { \
        rule = &src_chan[i]; \
        if (!NDP120_DSP_FLOW_RULE_IS_VALID(*rule)) continue; \
        DEBUG_PRINTF("[%d] %s%d-->%s%d\n", \
        rule->set_id, \
        NDP120_DSP_DATA_FLOW_SRC_TYPE_STR(SRC_TYPE), rule->src_param, \
        NDP120_DSP_DATA_FLOW_RULE_DST_STR(*rule), rule->dst_param \
        ); \
    }

void syntiant_ndp_dsp_flow_setup_dump(ndp_dsp_data_flow_setup_t *setup)
{
    unsigned int i, src_len;
    ndp_dsp_data_flow_rule_t *src_chan, *rule;

    COLUMN_DUMP(NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO);
    COLUMN_DUMP(NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION);
    COLUMN_DUMP(NDP120_DSP_DATA_FLOW_SRC_TYPE_NN);
}
#else
void syntiant_ndp_dsp_flow_setup_dump(ndp_dsp_data_flow_setup_t *setup)
{
  (void) setup;
}
#endif

static void
syntiant_ndp120_dsp_pick_flowset_ids(ndp_dsp_data_flow_rule_t *src_rules,
    uint8_t num_rules, uint8_t *flow_map)
{
    int i;
    ndp_dsp_data_flow_rule_t *rule;

    for (i = 0; i < num_rules; i++) {
        rule = (src_rules + i);
        if (rule->dst_type != NDP120_DSP_DATA_FLOW_DST_TYPE_NONE &&
            rule->set_id != SYNTIANT_NDP120_DSP_FLOWSET_DISABLE_ALL) {
            *flow_map |= (uint8_t) (1 << rule->set_id);
        }
    }
}

int
syntiant_ndp120_dsp_get_flowsets(
    struct syntiant_ndp_device_s *ndp,
    struct syntiant_ndp120_flowsets *flowset)
{
    int s0, i, k = 0;
    uint8_t flow_map = 0, mask = 0, pos = 0;
    uint32_t rule_adx, rule_size, current_flowset_id;
    uint32_t fw_st_adx = ndp->d.ndp120.dsp_fw_state_addr;
    ndp_dsp_data_flow_rule_t src_rules[NDP120_FUNC_DATA_FLOW_RULE_MAX];

    int s = SYNTIANT_NDP_ERROR_NONE;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;


    if (!fw_st_adx) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        goto error;
    }

    fw_st_adx += (uint32_t) offsetof(ndp120_dsp_fw_base_t, data_flow);

    if (!flowset) goto error;
    memset(flowset, 0, sizeof(*flowset));

    for (i = 0; i < SYNTIANT_NDP120_MAX_FLOW_SETS; i++) {
        flowset->flowset_ids[i] = SYNTIANT_NDP120_DSP_FLOWSET_DISABLE_ALL;
    }

    rule_size = sizeof(src_rules[0]);
    memset(src_rules, 0, sizeof(src_rules));
    /* read flow rules with PCM as src */
    s = ndp_mcu_read_block(fw_st_adx, (void*)src_rules, rule_size *
          NDP120_FUNC_DATA_FLOW_RULE_MAX);
    if(s) goto error;
    syntiant_ndp120_dsp_pick_flowset_ids(src_rules,
        NDP120_PCM_DATA_FLOW_RULE_MAX, &flow_map);

    /* read flow rules with FUNC as src */
    rule_adx = fw_st_adx + (uint32_t) offsetof(ndp_dsp_data_flow_setup_t,
                  src_function);
    memset(src_rules, 0, sizeof(src_rules));
    s = ndp_mcu_read_block(rule_adx, (void*)src_rules, rule_size *
          NDP120_FUNC_DATA_FLOW_RULE_MAX);
    if(s) goto error;
    syntiant_ndp120_dsp_pick_flowset_ids(src_rules,
        NDP120_FUNC_DATA_FLOW_RULE_MAX, &flow_map);

    /* read flow rules with NN as src */
    rule_adx = fw_st_adx + (uint32_t) offsetof(ndp_dsp_data_flow_setup_t,
                  src_nn);
    memset(src_rules, 0, sizeof(src_rules));
    s = ndp_mcu_read_block(rule_adx, (void*)src_rules, rule_size *
          NDP120_NN_DATA_FLOW_RULE_MAX);
    if(s) goto error;
    syntiant_ndp120_dsp_pick_flowset_ids(src_rules,
        NDP120_NN_DATA_FLOW_RULE_MAX, &flow_map);

    /* read flow rules with MCU as src */
    rule_adx = fw_st_adx + (uint32_t) offsetof(ndp_dsp_data_flow_setup_t,
                  src_mcu);
    memset(src_rules, 0, sizeof(src_rules));
    s = ndp_mcu_read_block(rule_adx, (void*)src_rules, rule_size *
          NDP120_MCU_DATA_FLOW_RULE_MAX);
    if(s) goto error;
    syntiant_ndp120_dsp_pick_flowset_ids(src_rules,
        NDP120_MCU_DATA_FLOW_RULE_MAX, &flow_map);

    /* read current active flowset id */
    rule_adx = ndp->d.ndp120.dsp_fw_state_addr +
            (uint32_t) offsetof(ndp120_dsp_fw_base_t, data_flow_current_set_id);
    s = ndp_mcu_read(rule_adx, &current_flowset_id);
    if (s) goto error;

    flowset->active_flowset_id = (uint8_t) current_flowset_id;
    for (i = 0; i < SYNTIANT_NDP120_MAX_FLOW_SETS; i++) {
        mask = (uint8_t) (1U << i);
        if (flow_map & mask) {
            flowset->flowset_ids[k++] = pos;
            flowset->num_flowsets++;
        }
        pos++;
    }

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

/*---Experimental feature---*/
int syntiant_ndp120_config_auto_clock_scaling(
    struct syntiant_ndp_device_s *ndp, uint32_t enable) {
    int s0,s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t payload_in_MSB = 0;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    payload_in_MSB = NDP120_H2D_MB_SET_PAYLOAD(payload_in_MSB, enable);
    s = syntiant_ndp120_write_block(ndp, 1, NDP120_DSP_MB_H2D_ADDR,
        &payload_in_MSB, sizeof(uint32_t));
    if (s) goto error;

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP120_DSP_MB_H2D_EXT_AUTO_CLK_SCALING, NULL);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int get_put_int(struct syntiant_ndp_device_s *ndp, uint32_t adx,
    uint32_t mask, uint32_t *value) {
    int s;
    uint32_t valid;

    if (value == NULL) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto error;
    }

    s = syntiant_ndp120_scratch_get_valid(ndp, &valid);
    if (s && s != SYNTIANT_NDP_ERROR_CRC) goto error;
    s = 0;

    if (*value == 0xFFFFFFFF) { /* invalidate */
        s = syntiant_ndp120_scratch_set_valid(ndp, valid & (uint32_t)(~mask));
        if (s) goto error;
        *value = 0;
    } else if (*value) { /* put */
        s = ndp_mcu_write(adx, *value);
        if (s) goto error;
        valid |= mask;
        s = syntiant_ndp120_scratch_set_valid(ndp, valid);
        if (s) goto error;
    } else if (valid & mask) { /* get */
        s = ndp_mcu_read(adx, value);
        if (s) goto error;
    } else { /* get, but not valid */
        *value = 0;
    }

error:
    return s;
}

int syntiant_ndp120_get_put_pll_clk_freq_no_sync(
        struct syntiant_ndp_device_s *ndp, uint32_t *freq)
{
    return get_put_int(ndp, SCRATCH_PLL_CLK_FREQ_ADX,
            SYNTIANT_CONFIG_PLL_CLK_FREQ_VALID, freq);
}

int syntiant_ndp120_get_put_fll_clk_freq_no_sync(
        struct syntiant_ndp_device_s *ndp, uint32_t *freq)
{
    return get_put_int(ndp, SCRATCH_FLL_CLK_FREQ_ADX,
            SYNTIANT_CONFIG_FLL_CLK_FREQ_VALID, freq);
}

int syntiant_ndp120_get_put_ext_clk_freq_no_sync(
        struct syntiant_ndp_device_s *ndp, uint32_t *freq)
{
    return get_put_int(ndp, SCRATCH_EXT_CLK_FREQ_ADX,
            SYNTIANT_CONFIG_EXT_CLK_FREQ_VALID, freq);
}

int
syntiant_ndp120_get_main_clk_freq(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq)
{
    int s;
    int s0;

    DEBUG_PRINTF("->> syntiant_ndp120_get_main_clk_freq...\n");
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = ndp_internal_state.get_main_clk_freq(ndp, freq);
    if (s) goto error;

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;

error:
    return s;
}

int syntiant_ndp120_get_put_ext_clk_freq(struct syntiant_ndp_device_s *ndp,
        uint32_t *freq) {
    int s;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = syntiant_ndp120_get_put_ext_clk_freq_no_sync(ndp, freq);
    if (s) goto error;
    s = (ndp->iif.unsync)(ndp->iif.d);
error:
    return s;
}

int syntiant_ndp120_get_put_pll_clk_freq(struct syntiant_ndp_device_s *ndp,
        uint32_t *freq)
{
    int s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = syntiant_ndp120_get_put_pll_clk_freq_no_sync(ndp, freq);
    if (s) goto error;
error:
    s = (ndp->iif.unsync)(ndp->iif.d);
    return s;
}

syntiant_ndp_capability_t syntiant_ndp_get_dev_capability(
    struct syntiant_ndp_device_s *ndp, int is_image)
{
    int s = SYNTIANT_DEV_AUDIO;
    enum ndp_device_type_e dev_type = sc2_get_device_type(ndp);
    switch (dev_type) {
    case SYNTIANT_NDP200A0:
        s = SYNTIANT_DEV_IMAGE;
        break;
    case SYNTIANT_NDP250A0:
        if (is_image) {
            s = SYNTIANT_DEV_IMAGE;
        }
        break;
    case SYNTIANT_UNKNOWN_DEV:
        s = SYNTIANT_DEV_UNKNOWN;
        break;
    default:
        break;
    }
    return s;
}

int syntiant_ndp120_get_pdm_enable_status(struct syntiant_ndp_device_s *ndp,
                                          uint32_t *pdm_enable)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    unsigned int i;
    uint32_t audctrl, pdmctl;
    uint8_t pclk0_en, pclk1_en, enable;

    *pdm_enable = 0;

    for (i = 0; i < AUDIO_INTERFACE_COUNT; ++i) {
        s = ndp_mcu_read(DSP_CONFIG_PDMCTL(i), &pdmctl);
        if (s) goto error;

        s = ndp_mcu_read(CHIP_CONFIG_AUDCTRL(i), &audctrl);
        if (s) goto error;

        pclk0_en = CHIP_CONFIG_AUDCTRL_PCLK0_EN_EXTRACT(audctrl);
        pclk1_en = CHIP_CONFIG_AUDCTRL_PCLK1_EN_EXTRACT(audctrl);
        enable = DSP_CONFIG_PDMCTL_ENABLE_EXTRACT(pdmctl);

        if (enable && (pclk0_en || pclk1_en)) {
            *pdm_enable = 1;
            goto error;
        }
    }

error:
    return s;
}

int
syntiant_ndp120_set_get_input_size_no_sync(
    struct syntiant_ndp_device_s *ndp, const ndp_dsp_data_flow_rule_t *rule,
    syntiant_ndp120_flow_src_type_t src_type, uint32_t *input_size, uint32_t set)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t adx_w = NDP120_DSP_OPEN_RAM_START;
    uint32_t payload[3];

    payload[0] = set;
    if (input_size) {
        payload[1] = *input_size;
    }
    payload[2] = src_type;

    /* write set/get, input_size and src_type at the start of dsp open ram */
    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
        adx_w, payload, sizeof(payload));
    if (s) {
        DEBUG_PRINTF("Error in write block while setting input size\n");
        goto out;
    }
    adx_w += (uint32_t)sizeof(payload);

    if (rule) {
        /* write flow rule */
        s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
            adx_w, rule, sizeof(*rule));
        if (s) {
            DEBUG_PRINTF("Error in write block while setting input size\n");
            goto out;
        }
    }

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP120_DSP_MB_H2D_EXT_MISC_INPUT_SIZE, NULL);
    if (s) {
        DEBUG_PRINTF("Error in mailbox no sync while setting input size\n");
        goto out;
    }

    if (!set) {
        /* read input size */
        s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU,
            NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY), input_size, sizeof(*input_size));
        if (s) {
            DEBUG_PRINTF("Error read block while getting input size\n");
        }
    }
out:
    return s;
}

int syntiant_ndp_set_get_input_size(struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *input_size, uint32_t set)
{
    int s0, s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in syntiant_ndp120_set_input_size\n");
        goto out;
    }
    s = syntiant_ndp120_set_get_input_size_no_sync(ndp, rule, src_type,
        input_size, set);
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
out:
    return s;
}

int syntiant_ndp_set_get_dnn_run_delay_no_sync(
    struct syntiant_ndp_device_s *ndp, const ndp_dsp_data_flow_rule_t *rule,
    syntiant_ndp120_flow_src_type_t src_type, uint32_t *delay, uint32_t set)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t adx_w = NDP120_DSP_OPEN_RAM_START;
    uint32_t payload[3];

    if (!delay) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }
    payload[0] = set;
    payload[1] = *delay;
    payload[2] = src_type;

    /* write set/get, delay and src_type at the start of dsp open ram */
    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
        adx_w, &payload, sizeof(payload));
    if (s) {
        DEBUG_PRINTF("Error in write block while setting dnn run delay\n");
        goto out;
    }
    adx_w += (uint32_t)sizeof(payload);

    /* write flow rule */
    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
        adx_w, rule, sizeof(*rule));
    if (s) {
        DEBUG_PRINTF("Error in write block while setting dnn run delay\n");
        goto out;
    }

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP120_DSP_MB_H2D_EXT_SET_DNN_RUN_DELAY, NULL);
    if (s) {
        DEBUG_PRINTF("Error in mailbox no sync while setting dnn run delay\n");
        goto out;
    }

    if (!set) {
        /* read delay */
        s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU,
            NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY), delay, sizeof(*delay));
        if (s) {
            DEBUG_PRINTF("Error read block while setting dnn run delay\n");
        }
    }
out:
    return s;
}

static int syntiant_ndp_secure_send_dsp_flow_cmd(
    struct syntiant_ndp_device_s *ndp, ndp_dsp_data_flow_setup_t *flow_setup,
    uint32_t src)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t address = NDP_OPEN_RAM_RESULTS(NDP_MCU_MEMORY);
    uint32_t addr = NDP_MCU_OPEN_RAM_BGN;
    uint32_t cmd = SYNTIANT_NDP120_SEC_GET_DSP_FLOW;

    /* write secure cmd */
    s = ndp_mcu_write(addr, cmd);
    if (s) goto error;
    addr += (uint32_t) sizeof(cmd);
    /* write the length of payload */
    s = ndp_mcu_write(addr, (uint32_t) sizeof(src));
    if (s) goto error;
    addr += (uint32_t) sizeof(src);
    /* write payload */
    s = ndp_mcu_write_block(addr, &src, sizeof(src));
    if (s) goto error;

    /* send secure command */
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        SYNTIANT_NDP120_MB_MCU_SECURE_CMD, NULL);
    if (s) goto error;

    switch (src) {
        case NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO:
        case NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION:
            s = syntiant_ndp120_read_block(ndp, 1, address, &flow_setup->src_pcm_audio,
                         sizeof(flow_setup->src_pcm_audio));
            if (s) goto error;

            address += (uint32_t)sizeof(flow_setup->src_pcm_audio);

            s = syntiant_ndp120_read_block(ndp, 1, address, &flow_setup->src_function,
                         sizeof(flow_setup->src_function));
            if (s) goto error;
            break;

        case NDP120_DSP_DATA_FLOW_SRC_TYPE_NN:
        case NDP120_DSP_DATA_FLOW_SRC_TYPE_MCU:
            s = syntiant_ndp120_read_block(ndp, 1, address, &flow_setup->src_nn,
                         sizeof(flow_setup->src_nn));
            if (s) goto error;

            address += (uint32_t)sizeof(flow_setup->src_nn);

            s = syntiant_ndp120_read_block(ndp, 1, address, &flow_setup->src_mcu,
                         sizeof(flow_setup->src_mcu));
            if (s) goto error;
            break;
    }
error:
    return s;
}

int syntiant_ndp_secure_get_dsp_flow(struct syntiant_ndp_device_s *ndp,
        ndp_dsp_data_flow_setup_t *flow_setup)
{
    int s0;
    int s = SYNTIANT_NDP_ERROR_NONE;
    struct syntiant_ndp120_device_s *ndp120 = &ndp->d.ndp120;
    int secure_boot = ndp120->secure_boot_required || ndp120->chip_is_locked;

    if (!secure_boot) {
        return SYNTIANT_NDP_ERROR_UNSUP;
    }
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in syntiant_ndp120_secure_get_dsp_flow\n");
        return s;
    }

    if (flow_setup) {
        s = syntiant_ndp_secure_send_dsp_flow_cmd(ndp, flow_setup,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO);
        if(s) goto error;

        s = syntiant_ndp_secure_send_dsp_flow_cmd(ndp, flow_setup,
            NDP120_DSP_DATA_FLOW_SRC_TYPE_NN);
        if(s) goto error;
    }

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp120_read_write_algo_config_no_sync(struct syntiant_ndp_device_s *ndp,
    unsigned index, unsigned offset, void *data, unsigned size, int read)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp120_device_t *ndp120 = &ndp->d.ndp120;
    uint32_t adx = ndp120->dsp_fw_state_addr, off, algo_addr = 0;

    if (!adx) {
        s = SYNTIANT_NDP_ERROR_UNINIT;
        DEBUG_PKG_PARSE_PRINTF("dsp_fw_state_addr uninit\n");
        goto error;
    }
    if (index >= NDP120_DSP_ALGO_CONFIG_MAX_COUNT) {
        s = SYNTIANT_NDP_ERROR_ARG;
        DEBUG_PKG_PARSE_PRINTF("index %u exceeds max\n", index);
        goto error;
    }

    off = (uint32_t)offsetof(ndp120_dsp_fw_base_t, algo_config[index]);
    DEBUG_PKG_PARSE_PRINTF("index=%u offset=%u size=%u adx=%#x off=%#x %s\n",
        index, offset, size, adx, off, read ? "read" : "write");

    adx += off;
    DEBUG_PKG_PARSE_PRINTF("reading adx=%u\n", index, adx);
    s = ndp_mcu_read(adx, &algo_addr);
    if (s) {
        DEBUG_PKG_PARSE_PRINTF("read %#x fail %s\n", index, adx, s);
        s = SYNTIANT_NDP_ERROR_FAIL;
        goto error;
    }
    if (!algo_addr) {
        DEBUG_PKG_PARSE_PRINTF("algo addr %u not allocated\n", index);
        s = SYNTIANT_NDP_ERROR_UNALLOC;
        goto error;
    }
    adx = algo_addr + offset;
    DEBUG_PKG_PARSE_PRINTF("algo_addr=%#x offset=%#x -> adx=%#x\n",
        algo_addr, offset, adx);
    if (read) {
        s = ndp_mcu_read_block(adx, data, size);
    } else {
        s = ndp_mcu_write_block(adx, data, size);
    }
    if (s) {
        DEBUG_PKG_PARSE_PRINTF(
            "algo_id=%u at adx=%#x offset=%#x size=%#x %s failed%u\n",
            index, adx, offset, size, read ? "read" : "write", s);
        goto error;
    }
error:
    return s;
}

static int syntiant_ndp120_add_flow_input_no_sync(
    struct syntiant_ndp_device_s *ndp, const ndp_dsp_data_flow_rule_t *rule,
    ndp120_dsp_algo_mimo_params_t *input_data, uint8_t input_count)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t algo_config_sizes[NDP120_DSP_ALGO_CONFIG_MAX_COUNT] = {0};
    ndp120_dsp_algo_config_mimo_t algo_config = {0};
    uint32_t algo_config_index;

    if (!input_count || rule->algo_config_index == -1 ||
        input_count > NDP_DSP_MIMO_FLOW_INPUT_MAX_COUNT) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }
    algo_config_index = (uint32_t)rule->algo_config_index;

    algo_config.no_of_inputs = input_count;
    algo_config.exec_type = CUSTOM_MUTLI_INPUT_ALGO_CONFIG_EXEC_TYPE;
    memcpy(&algo_config.data, input_data, input_count * sizeof(*input_data));

    s = syntiant_ndp120_get_algo_config_area_sizes(ndp, algo_config_sizes,
        NDP120_DSP_ALGO_CONFIG_MAX_COUNT);
    if (s) {
        DEBUG_PRINTF("Error in syntiant_ndp120_get_algo_config_area_sizes\n");
        goto out;
    }

    if (!algo_config_sizes[rule->algo_config_index]) {
        s = syntiant_ndp120_alloc_algo_config_area_no_sync(ndp,
            algo_config_index, NDP120_DSP_ALGO_CONFIG_DEFAULT_SIZE);
        if (s) {
            DEBUG_PRINTF("Error in "
            "syntiant_ndp120_alloc_algo_config_area_no_sync\n");
            goto out;
        }
    }

    s = syntiant_ndp120_read_write_algo_config_no_sync(ndp, algo_config_index,
        ALGO_EXEC_MULTI_INPUT_OFFSET, &algo_config, sizeof(algo_config), 0);
    if (s) {
        DEBUG_PRINTF("Error in ndp120_read_write_algo_config_no_sync\n");
        goto out;
    }

out:
    return s;
}

int syntiant_ndp_add_flow_input(struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule,
    ndp120_dsp_algo_mimo_params_t *input_data, uint8_t input_count)
{
    int s0, s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in syntiant_ndp120_add_flow_input\n");
        goto out;
    }
    s = syntiant_ndp120_add_flow_input_no_sync(ndp, rule, input_data,
        input_count);
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
out:
    return s;
}

int syntiant_ndp_set_get_dnn_run_delay(struct syntiant_ndp_device_s *ndp,
    const ndp_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *delay, uint32_t set)
{
    int s0, s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in syntiant_ndp120_set_dnn_run_delay\n");
        goto out;
    }
    s = syntiant_ndp_set_get_dnn_run_delay_no_sync(ndp, rule, src_type,
        delay, set);
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
out:
    return s;
}

int syntiant_ndp_get_sensor_sample_size(struct syntiant_ndp_device_s *ndp,
    unsigned int *len)
{
    uint32_t adx;
    /* get size of sample */
    adx = ndp->d.ndp120.dsp_fw_state_addr +
        (uint32_t)offsetof(ndp120_dsp_fw_base_t, config.sensor_samp_size_bytes);
    return syntiant_ndp_read_block(ndp, 1, adx, len, sizeof(len));
}

int
syntiant_ndp120_get_active_aud_interface(
    struct syntiant_ndp_device_s *ndp, uint8_t *aud_interface)
{
    uint32_t pdm_valid[AUDIO_INTERFACE_COUNT] = {0};
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t i;
    for (i = 0; i < AUDIO_INTERFACE_COUNT ; i++) {
        s = syntiant_ndp120_scratch_get_pdm_valid(ndp, pdm_valid);
        if (s) {
            s = SYNTIANT_NDP_ERROR_CONFIG;
            goto error;
        }
        if (pdm_valid[i] & SYNTIANT_CONFIG_PDM_SAMPLE_RATE_VALID &&
            pdm_valid[i] & SYNTIANT_CONFIG_PDM_RATE_VALID &&
            pdm_valid[i] & SYNTIANT_CONFIG_PDM_CLK_MODE_VALID &&
            pdm_valid[i] & SYNTIANT_CONFIG_PDM_MODE_VALID) {
            *aud_interface |= (uint8_t) (1 << i);
        }
    }
error:
    return s;
}

#ifndef NDP250
int syntiant_ndp_dsp_get_put_capture_args(struct syntiant_ndp_device_s *ndp,
    ndp200_dsp_fw_image_sensor_config_t *capture_args, uint8_t write)
{
  int s = SYNTIANT_NDP_ERROR_NONE;
  int s0;
  uint32_t dsp_fw_adx;

  s = (ndp->iif.sync)(ndp->iif.d);
  if (s)
    return s;

  dsp_fw_adx = syntiant_ndp120_get_dsp_fw_pointer(ndp);
  if (!dsp_fw_adx) {
    s = SYNTIANT_NDP_ERROR_UNINIT;
    goto error;
  }

  dsp_fw_adx += (uint32_t)offsetof(ndp120_dsp_fw_state_t, image_sensor_config);

  if (write) {
    s = ndp_mcu_write_block(dsp_fw_adx, capture_args,
                            sizeof(ndp200_dsp_fw_image_sensor_config_t));
  } else {
    s = ndp_mcu_read_block(dsp_fw_adx, capture_args,
                           sizeof(ndp200_dsp_fw_image_sensor_config_t));
  }

error:
  s0 = (ndp->iif.unsync)(ndp->iif.d);
  s = s ? s : s0;
  return s;
}
#endif


static int
syntiant_ndp_set_get_nn_multi_input_size_no_sync(
    struct syntiant_ndp_device_s *ndp, nn_multi_input_size_mb_info_t *info)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t adx_w = NDP120_DSP_OPEN_RAM_START;

    if (info->nn_id >= NDP_DNN_MAX_NUM_NETWORKS) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }

    s = ndp_mcu_write_block(adx_w, info, sizeof(*info));
    if (s) {
        DEBUG_PRINTF("Error in write block while setting nn input size\n");
        goto out;
    }

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            NDP120_DSP_MB_H2D_EXT_NN_MULTI_INPUT_SIZE, NULL);
    if (s) {
        DEBUG_PRINTF("Error in mailbox no sync while setting nn input size\n");
        goto out;
    }

    if (info->set) {
        s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
                NDP120_DSP_MB_H2D_RESTART, NULL);
        if (s) {
            DEBUG_PRINTF("Error %d in dsp restart\n", s);
        }
    } else {
        s = ndp_mcu_read_block(NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY), info,
                sizeof(*info));
        if (s) {
            DEBUG_PRINTF("Error read block while getting input size infon");
        }
    }

out:
    return s;
}

int
syntiant_ndp_set_get_nn_multi_input_size(
    struct syntiant_ndp_device_s *ndp, nn_multi_input_size_mb_info_t *info)
{
    int s0, s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in syntiant_ndp_set_get_nn_multi_input_size\n");
        goto out;
    }

    s = syntiant_ndp_set_get_nn_multi_input_size_no_sync(ndp, info);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
out:
    return s;
}
int syntiant_ndp120_get_multi_channel_info(const uint8_t *data,
    uint32_t frame_idx, uint32_t saved_sample_size, int *channel)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    const uint8_t *frame = data + saved_sample_size * frame_idx;
    const ndp120_dsp_audio_sample_annotation_t *annotation =
        (const ndp120_dsp_audio_sample_annotation_t *)
        (frame + (saved_sample_size - sizeof(*annotation)));

    if (annotation->src_type != NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION) {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }

    *channel = (int)annotation->src_param;

error:
    return s;
}
