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
#include <syntiant_ilib/syntiant_ndp.h>
#include <syntiant_ilib/syntiant_ndp120.h>
#include <syntiant_ilib/syntiant_ndp250.h>
#include <syntiant_ilib/syntiant_ndp_error.h>
#include <syntiant_ilib/syntiant_ndp_driver.h>

#include <syntiant_ilib/syntiant_ndp120_driver.h>
#include <syntiant_ilib/syntiant_ndp120_mailbox.h>
#include <syntiant_ilib/syntiant_ndp120_ph.h>
#include <syntiant_packager/syntiant_package_consts.h>
#include <syntiant-dsp-firmware/ndp120_dsp_fw_state.h>

#include <syntiant-firmware/ndp120_firmware.h>
#include <syntiant-firmware/ndp120_result.h>
#include <syntiant-firmware/ndp120_orchestrator.h>
#include <syntiant-firmware/ndp250a0_regs.h>
#include <syntiant-firmware/ndp250a0_spi_regs.h>
#include <syntiant-dsp-firmware/ndp120_dsp_sample.h>
#include <syntiant-firmware/ndp120_ph.h>

#include "syntiant_ndp120_config.h"
#include "syntiant_ndp250_config.h"

#define XTAL_LOCK_WAIT_IN_MSEC      3000
#define PLL_LOCK_WAIT_IN_MSEC       40
#define PLL_FREQ_MULT_FACTOR_CONST  8192
#define PLL_CUSTOM_PRESET_CNT       1

enum syntiant_ndp120_internal_constants_e {
    /* TODO merge these elsewhere */
    SYNTIANT_NDP120_TARGET_CLOCK_RATE = 16000000,
    SYNTIANT_NDP120_TARGET_OVERDRIVE_CLOCK_RATE = 24000000,
    SYNTIANT_NDP120_MAX_MCU_RATE = 19200000,
    SYNTIANT_NDP120_CLKCTL0_MCUCLKDIV_NO_DIV = 1,
    SYNTIANT_NDP120_CLKCTL0_MCUCLKDIV_DIV2 = 2
};

struct pll_struct_s {
    uint32_t ref_div_ratio;
    uint32_t out_div_ratio;
    uint32_t loop_div_ratio;
    uint32_t freq_mult_factor;
    uint32_t loop_bw;
    uint32_t frac_mode;
    uint32_t frac_max;
    uint32_t frac_inc;
};

const ndp120_pll_preset_t ndp250_pll_presets[] = {
    {"mode_0p8v_10p752MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768  , 10752000 , 0},
    {"mode_0p8v_15p360MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768  , 15360000 , 0},
    {"mode_0p8v_21p504MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768  , 21504000 , 0},
    {"mode_0p8v_36p864MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768  , 36864000 , 0},
    {"mode_0p8v_49p152MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768  , 49152000 , 0},
    {"mode_0p8v_76p800MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768  , 76800000 , 0},
    {"mode_0p9v_98p304MHz_32p768kHz" , PLL_NDP250_PRESET_OP_VOLTAGE_0p9, 32768  , 98304000 , 0},
    {"mode_0p9v_119p808MHz_32p768kHz", PLL_NDP250_PRESET_OP_VOLTAGE_0p9, 32768  , 119808000, 0},

    /* Below is the custom frequency. Actual voltage used will be adjusted
       based on requested output frequency. I.e. if output frequency >= 80
       Mhz, then voltage = 0.9V */
    {"mode_customHz", PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 0, 0, 0},
    {NULL, 0, 0, 0, NULL}
};

/* TODO: Define the table of FLL settings */
const ndp120_fll_preset_t ndp250_fll_presets[] = {
    {"mode_fll_TBD", PLL_NDP250_PRESET_OP_VOLTAGE_0p8, 32768, 15360000, 768000},
    { NULL, 0, 0, 0, 0}
};

const unsigned ndp250_pll_presets_elements = ARRAY_LEN(ndp250_pll_presets) - 1;
const unsigned ndp250_fll_presets_elements = ARRAY_LEN(ndp250_fll_presets) - 1;

static int syntiant_ndp250_pll_power_down(struct syntiant_ndp_device_s *ndp,
                                          uint32_t power_down)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;

    /* power down pll */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL1, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL1_PWRDN_MASK_INSERT(data, power_down);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL1, data);
    if (s) goto error;
error:
    return s;
}

static int syntiant_ndp250_pll_reset(struct syntiant_ndp_device_s *ndp) /* reset_pll */
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;
    syntiant_ms_time timeout;
    syntiant_get_ms_time(&timeout);

    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL0, &data);
    if (s) goto error;

    data = NDP_CHIP_CONFIG_CLKCTL0_PLLRSTB_MASK_INSERT(data, 0);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_CLKCTL0, data);
    if (s) goto error;

    /* wait for 100 ms */
    while (syntiant_get_ms_elapsed(&timeout) < (unsigned long) 100);

    data = NDP_CHIP_CONFIG_CLKCTL0_PLLRSTB_MASK_INSERT(data, 1);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_CLKCTL0, data);
    if (s) goto error;

error:
    return s;
}
static int syntiant_ndp250_pll_bypass(struct syntiant_ndp_device_s *ndp,
                                      uint32_t enable) /* enable_bypass_pll */
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL1, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL1_BYPASS_MASK_INSERT(data, enable);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL1, data);
    if (s) goto error;
error:
    return s;
}
static int syntiant_ndp250_pll_fast_lock(struct syntiant_ndp_device_s *ndp,
                                         uint32_t enable)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL1, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL1_FASTEN_MASK_INSERT(data, enable);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL1, data);
    if (s) goto error;
error:
    return s;
}
static int syntiant_ndp250_pll_saturation(struct syntiant_ndp_device_s *ndp,
                                          uint32_t enable)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL1, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL1_ENSAT_MASK_INSERT(data, enable);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL1, data);
    if (s) goto error;
error:
    return s;
}

static int syntiant_ndp250_pll_config(struct syntiant_ndp_device_s *ndp,
                                      struct pll_struct_s *pll_struct)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL0, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL0_CLKR_MASK_INSERT(data,
                                          pll_struct->ref_div_ratio - 1);
    data = NDP_CHIP_CONFIG_PLLCTL0_CLKF_MASK_INSERT(data,
                                          pll_struct->loop_div_ratio - 1);
    data = NDP_CHIP_CONFIG_PLLCTL0_CLKOD_MASK_INSERT(data,
                                          pll_struct->out_div_ratio - 1);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL0, data);
    if (s) goto error;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL1, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL1_BWADJ_MASK_INSERT(data,
                                          pll_struct->loop_bw - 1);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL1, data);
    if (s) goto error;

    if (pll_struct->frac_mode) {
        s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL2, &data);
        if (s) goto error;
        data = NDP_CHIP_CONFIG_PLLCTL2_FRAC_MAX_MASK_INSERT(data,
                                                pll_struct->frac_max);
        data = NDP_CHIP_CONFIG_PLLCTL2_FRAC_INC_MASK_INSERT(data,
                                                pll_struct->frac_inc);
        s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL2, data);
        if (s) goto error;
    }

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLCTL1, &data);
    if (s) goto error;
    data = NDP_CHIP_CONFIG_PLLCTL1_FRAC_MODE_EN_MASK_INSERT(data,
                                                    pll_struct->frac_mode);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PLLCTL1, data);
    if (s) goto error;

error:
    return s;
}

static int
wait_for_xtal_lock(struct syntiant_ndp_device_s *ndp, long int timeout_ms)
{
    int s, locked = 0;
    uint32_t data;
    syntiant_ms_time timeout;
    syntiant_get_ms_time(&timeout);

    do {
        /* write to data_strobe */
        s = ndp_mcu_read(NDP_CHIP_CONFIG_OSCCTL, &data);
        if (s) {
            DEBUG_PRINTF("wait_for_xtal_lock: read OSCCTL failed s=%d\n", s);
            goto error;
        }
        if (NDP_CHIP_CONFIG_OSCCTL_XTAL_FOK_EXTRACT(data)) {
            DEBUG_PRINTF("wait_for_xtal_lock: XTAL locked!\n");
            locked = 1;
            goto error;
        }
    } while (syntiant_get_ms_elapsed(&timeout) < (unsigned long)timeout_ms);
    DEBUG_PRINTF("wait_for_xtal_lock: timeout\n");
error:
    return locked;
}

static int
wait_for_pll_lock(struct syntiant_ndp_device_s *ndp, long int timeout_ms)
{
    int s, locked = 0;
    uint32_t data;
    syntiant_ms_time timeout;
    syntiant_get_ms_time(&timeout);

    do {
        /* write to data_strobe */
        s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLSTS0, &data);
        if (s) {
            DEBUG_PRINTF("wait_for_pll_lock: read PLLCTSTS0 failed s=%d\n", s);
            goto error;
        }
        if (NDP_CHIP_CONFIG_PLLSTS0_PLL_LOCK_EXTRACT(data)) {
            DEBUG_PRINTF("wait_for_pll_lock: PLL locked!\n");
            locked = 1;
            goto error;
        }
    } while (syntiant_get_ms_elapsed(&timeout) < (unsigned long)timeout_ms);
    DEBUG_PRINTF("wait_for_pll_lock: timeout (PLLSTS0=%#x)\n", data);
error:
    return locked;
}

static int
syntiant_ndp250_config_clk_src_no_sync(
    struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_clk_src_t *config)
{
    uint32_t data, data_old, data_osc;
    uint32_t xll_refsel, xll_rc_xtal_sel = 0;
    uint8_t ctl, ctl_old;
    syntiant_ndp250_config_clk_src_t config_out = { 0 };
    int s = SYNTIANT_NDP_ERROR_NONE;
    enum pbi_version_chip_type_t_ chip_type = 0;
    const char *chip_name = syntiant_ndp120_get_config_devtype(ndp->device_type,
        &chip_type);
    if (!strcmp(chip_name,"unknown")) {
        s = SYNTIANT_NDP_ERROR_FAIL;
        goto error;
    }
    if (!config->set && !config->get) goto error;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL1, &data);
    if (s) goto error;

    data_old = data;

    config_out.clksel = NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_EXTRACT(data);
    if (config_out.clksel) {
        /* pll */
        xll_refsel = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_EXTRACT(data);
        xll_rc_xtal_sel = NDP_CHIP_CONFIG_CLKCTL1_PLL_RC_XTAL_SEL_EXTRACT(data);
    } else {
        /* fll */
        xll_refsel = NDP_CHIP_CONFIG_CLKCTL1_FLL_REFSEL_EXTRACT(data);
        xll_rc_xtal_sel = NDP_CHIP_CONFIG_CLKCTL1_FLL_RC_XTAL_SEL_EXTRACT(data);
    }
    if (xll_refsel) {
        config_out.refsel = SYNTIANT_NDP250_REFSEL_SRC_CLKIN;
    } else if (xll_rc_xtal_sel) {
        config_out.refsel = SYNTIANT_NDP250_REFSEL_SRC_XTALIN;
    } else {
        config_out.refsel = SYNTIANT_NDP250_REFSEL_SRC_RCIN;
    }
    config_out.extsel = NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_EXTRACT(data);

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_CLKSEL) {
        data = NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_MASK_INSERT(
            data, config->clksel);
        DEBUG_PRINTF("config_clk_src: setting clksel=%s\n",
            config->clksel ? "PLL" : "FLL");
    }

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_REFSEL) {
        /* need to config oscctl if either rc or xtal is used */
        s = ndp_mcu_read(NDP_CHIP_CONFIG_OSCCTL, &data_osc);
        if (s) goto error;

        /* config->refsel ? clkin : rc/xtalin */
        if (config->refsel == SYNTIANT_NDP250_REFSEL_SRC_RCIN) {
            if (NDP_CHIP_CONFIG_OSCCTL_RC_EN_EXTRACT(data_osc) !=
                SYNTIANT_NDP250_RC_OSC_MODE_NORMAL) {
                data_osc = NDP_CHIP_CONFIG_OSCCTL_RC_EN_MASK_INSERT(data_osc,
                                         SYNTIANT_NDP250_RC_OSC_MODE_NORMAL);
                s = ndp_mcu_write(NDP_CHIP_CONFIG_OSCCTL, data_osc);
                if (s) goto error;
            }

            xll_refsel = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_XTAL_RC_IN;
            xll_rc_xtal_sel = NDP_CHIP_CONFIG_CLKCTL1_PLL_RC_XTAL_SEL_RC;
        } else if (config->refsel == SYNTIANT_NDP250_REFSEL_SRC_XTALIN) {
            data_osc = NDP_CHIP_CONFIG_OSCCTL_XTAL_EN_MASK_INSERT(data_osc, 1);
            data_osc = NDP_CHIP_CONFIG_OSCCTL_XTAL_BYP_MASK_INSERT(data_osc,
                                                                   0);
            s = ndp_mcu_write(NDP_CHIP_CONFIG_OSCCTL, data_osc);
            if (s) goto error;

            /* wait for xtal to lock first */
            if (!wait_for_xtal_lock(ndp, XTAL_LOCK_WAIT_IN_MSEC)) {
                DEBUG_PRINTF("XTAL not locked...\n");
                s = SYNTIANT_NDP_ERROR_FAIL;
                goto error;
            }
            printf("XTAL locked\n");
            xll_refsel = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_XTAL_RC_IN;
            xll_rc_xtal_sel = NDP_CHIP_CONFIG_CLKCTL1_PLL_RC_XTAL_SEL_XTAL;
        } else if (config->refsel == SYNTIANT_NDP250_REFSEL_SRC_CLKIN) {
            xll_refsel = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_CLKIN;
        }

        /* program relsel for both pll and fll since we might not have
           the knowledge of whether pll or fll is to be used at this point */
        data = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_MASK_INSERT(data, xll_refsel);
        data = NDP_CHIP_CONFIG_CLKCTL1_PLL_RC_XTAL_SEL_MASK_INSERT(data,
                                                        xll_rc_xtal_sel);
        data = NDP_CHIP_CONFIG_CLKCTL1_FLL_REFSEL_MASK_INSERT(data, xll_refsel);
        data = NDP_CHIP_CONFIG_CLKCTL1_FLL_RC_XTAL_SEL_MASK_INSERT(data,
                                                        xll_rc_xtal_sel);
        /* set ie bit in order to connect ext clock pad if refsel is clkin */
        data = NDP_CHIP_CONFIG_CLKCTL1_CLK_IE_MASK_INSERT(data, (uint32_t)
                 (config->refsel == SYNTIANT_NDP250_REFSEL_SRC_CLKIN ? 1U : 0U));
        data = NDP_CHIP_CONFIG_CLKCTL1_CLK_SMT_MASK_INSERT(data, (uint32_t)
                 (config->refsel == SYNTIANT_NDP250_REFSEL_SRC_CLKIN ? 1U : 0U));
    }

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_EXTSEL) {
        data = NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_MASK_INSERT(
            data, config->extsel);
        DEBUG_PRINTF("config_clk_src: setting extsel=%s\n",
            config->extsel ? "EXT" : "INT");
        if (config->extsel) {
            data = NDP_CHIP_CONFIG_CLKCTL1_CLK_IE_MASK_INSERT(data, 1);
            data = NDP_CHIP_CONFIG_CLKCTL1_CLK_SMT_MASK_INSERT(data, 1);
        }
    }

    if (data != data_old) {
        s = ndp_mcu_write(NDP_CHIP_CONFIG_CLKCTL1, data);
        if (s) goto error;
    }

    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL1, &data);
    if (s) goto error;
    DEBUG_PRINTF("syntiant_ndp250_config_clk_src_no_sync: clkctl1=0x%x\n", data);

    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL0, &data);
    if (s) goto error;

    data_old = data;
    config_out.force_dnn_clk
        = NDP_CHIP_CONFIG_CLKCTL0_FORCE_DNN_CLK_EXTRACT(data);
    config_out.force_aesotp_clk
        = NDP_CHIP_CONFIG_CLKCTL0_FORCE_AESOTP_CLK_EXTRACT(data);

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_DNN_CLK) {
        data = NDP_CHIP_CONFIG_CLKCTL0_FORCE_DNN_CLK_MASK_INSERT(
            data, config->force_dnn_clk);
    }
    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_AESOTP_CLK) {
        data = NDP_CHIP_CONFIG_CLKCTL0_FORCE_AESOTP_CLK_MASK_INSERT(
            data, config->force_aesotp_clk);
    }
    if (data != data_old) {
        s = ndp_mcu_write(NDP_CHIP_CONFIG_CLKCTL0, data);
        if (s) goto error;
    }

    s = ndp_spi_read(NDP_SPI_CTL, &ctl);
    if (s) goto error;

    ctl_old = ctl;

    config_out.force_ext = NDP_SPI_CTL_EXTSEL_EXTRACT(ctl);
    config_out.force_int = NDP_SPI_CTL_INTSEL_EXTRACT(ctl);

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_EXT) {
        ctl = (uint8_t) NDP_SPI_CTL_EXTSEL_MASK_INSERT(
            ctl, config->force_ext);
    }
    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_INT) {
        if (config->force_int) {
            /* have to clear extsel for intsel to take effect */
            ctl = (uint8_t) NDP_SPI_CTL_EXTSEL_MASK_INSERT(ctl, 0);
        }
        ctl = (uint8_t) NDP_SPI_CTL_INTSEL_MASK_INSERT(
            ctl, config->force_int);
    }
    if (ctl != ctl_old) {
        s = ndp_spi_write(NDP_SPI_CTL, ctl);
        if (s) goto error;
    }
    *config = config_out;
    /* don't check error -- DSP may not be loaded */
    (void)syntiant_ndp120_update_clock_rate_in_dsp(ndp);

error:
    return s;
}

static int
ndp250_config_voltage(struct syntiant_ndp_device_s *ndp, unsigned voltage_option)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data, old_vsel;
    uint32_t vsel = voltage_option == PLL_NDP250_PRESET_OP_VOLTAGE_0p9 ?
        NDP250_DCDC_VSEL_VOLTAGE_0P90V : NDP250_DCDC_VSEL_VOLTAGE_0P80V;

    /* Make sure hardware has completed startup phase first */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_PMUSTS, &data);
    if (s) {
        printf("ndp250_config_voltage: pmusts read failed s=%d\n", s);
        goto error;
    }

    if (!NDP_CHIP_CONFIG_PMUSTS_BOOT_DONE_EXTRACT(data)) {
        printf("ndp250_config_voltage: ndp250 hardware startup not yet complete\n");
        goto error;
    }

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PMUCTL, &data);
    if (s) {
        printf("ndp250_config_voltage: ~~> pmuctl read failed s=%d\n", s);
        goto error;
    }
    old_vsel = NDP_CHIP_CONFIG_PMUCTL_DCDC_VSEL_EXTRACT(data);
    DEBUG_PRINTF("~~> current voltage 0.%uV\n", NDP250_DCDC_VSEL_VOLTAGE(old_vsel));

    /* if requested voltage is same as current then skip */
    if (vsel == old_vsel) goto error;

    if (vsel >= NDP250_DCDC_VSEL_VOLTAGE_0P90V) {
        printf("~~> setting voltage 0.%uV\n", NDP250_DCDC_VSEL_VOLTAGE(vsel));
    }
    data = NDP_CHIP_CONFIG_PMUCTL_DCDC_VSEL_MASK_INSERT(data, vsel);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_PMUCTL, data);
    if (s) {
        printf("ndp250_config_voltage: ~~> pmuctl write failed s=%d\n", s);
        goto error;
    }
    old_vsel = vsel;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_PMUCTL, &data);
    if (s) {
        printf("ndp250_config_voltage: ~~> pmuctl read failed s=%d\n", s);
        goto error;
    }
    vsel = NDP_CHIP_CONFIG_PMUCTL_DCDC_VSEL_EXTRACT(data);
    DEBUG_PRINTF("~~> readback voltage 0.%uV\n", NDP250_DCDC_VSEL_VOLTAGE(vsel));
    if (vsel != old_vsel) {
        printf("ndp250_config_voltage: ~~> set voltage failed\n");
        s = SYNTIANT_NDP_ERROR_FAIL;
    }

error:
    return s;
}

/* use PLL or else FLL */
static void select_fll_pll(struct syntiant_ndp_device_s *ndp, int pll)
{
    syntiant_ndp250_config_clk_src_t src_config = { 0 };

    DEBUG_PRINTF("switching clock (pll=%d)...\n", pll);
    src_config.set |= SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_CLKSEL;
    src_config.set |= SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_EXTSEL;
    src_config.clksel = !!pll;
    src_config.extsel = 0;
    /* we should have already configured refsel by now */
    syntiant_ndp250_config_clk_src_no_sync(ndp, &src_config);
}

int
syntiant_ndp250_config_clk_misc_no_sync(
    struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_clk_misc_t *config)
{
    uint32_t data, data_old;
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp250_config_clk_misc_t config_out = { 0 };
    syntiant_ndp120_device_t *ndp250 = &ndp->d.ndp120;

    if (!config->set && !config->get) goto error;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_OSCCTL, &data);
    if (s) goto error;

    data_old = data;
    config_out.xtal_sel = NDP_CHIP_CONFIG_OSCCTL_XTAL_SEL_EXTRACT(data);
    config_out.pll_frac_mode = ndp250->pll_frac_mode;

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_MISC_XTAL_SEL) {
        data = NDP_CHIP_CONFIG_OSCCTL_XTAL_SEL_MASK_INSERT(data,
                                                           config->xtal_sel);
    }
    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_MISC_PLL_FRAC_MODE) {
        ndp250->pll_frac_mode = config->pll_frac_mode;
    }
    if (data != data_old) {
        s = ndp_mcu_write(NDP_CHIP_CONFIG_OSCCTL, data);
        if (s) goto error;
    }
    *config = config_out;

error:
    return s;
}

int
syntiant_ndp250_get_put_ext_clk_freq_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq)
{
    int s;
    unsigned voltage_option;

    if (*freq && *freq != -1U) {
        /* Set core voltage, so adjust dcdc voltage accordingly */
        if (*freq >= SYNTIANT_NDP250_PLL_0P9V_ENTRY_FREQ) {
            voltage_option = PLL_NDP250_PRESET_OP_VOLTAGE_0p9;
        } else {
            voltage_option = PLL_NDP250_PRESET_OP_VOLTAGE_0p8;
        }
        /* configure voltage based on frequency */
        s = ndp250_config_voltage(ndp, voltage_option);
        if (s) {
            DEBUG_PRINTF("config voltage failed s=%d\n", s);
            goto error;
        }
    }
    s = get_put_int(ndp, SCRATCH_EXT_CLK_FREQ_ADX,
                    SYNTIANT_CONFIG_EXT_CLK_FREQ_VALID, freq);
error:
    return s;
}

int
syntiant_ndp250_get_put_ext_clk_freq(struct syntiant_ndp_device_s *ndp,
    uint32_t *freq) {
    int s;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = syntiant_ndp250_get_put_ext_clk_freq_no_sync(ndp, freq);
    if (s) goto error;
    s = (ndp->iif.unsync)(ndp->iif.d);
error:
    return s;
}

int
syntiant_ndp250_config_clk_src_all_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg)
{
    uint32_t input_freq = 0;
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp250_config_clk_src_t *config =
                (syntiant_ndp250_config_clk_src_t *) cfg;

    if (config->extsel) {
        /* for external clk source freq should be freq <= 21.504 MHz, 0.9V*/
        s = syntiant_ndp250_get_put_ext_clk_freq_no_sync(ndp, &input_freq);
        if (s) goto error;

#if 0
        s = syntiant_ndp120_set_ema_setting_based_on_volt(ndp,
            PLL_NDP250_PRESET_OP_VOLTAGE_0p9);
        if (s) goto error;
#endif
    }

    s = syntiant_ndp250_config_clk_src_no_sync(ndp, config);
    if (s) goto error;
error:
    return s;
}

int
syntiant_ndp250_config_clk_pll_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    struct pll_struct_s pll_struct = {0};
    const ndp120_pll_preset_t *preset = ndp250_pll_presets;
    uint32_t target_input_freq, target_output_freq,
             target_voltage = PLL_NDP250_PRESET_OP_VOLTAGE_0p8;

    /* this value index different for each config */
    uint32_t data, valid;
    syntiant_ndp250_config_clk_pll_t config_out = { 0 };
    syntiant_ndp250_config_clk_pll_t *config = cfg;
    syntiant_ndp120_device_t *ndp250 = &ndp->d.ndp120;

    if (!config->set && !config->get) goto error;

    if (config->set && config->get) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto error;
    }

    s = syntiant_ndp120_scratch_get_valid(ndp, &valid);
    if (s && s != SYNTIANT_NDP_ERROR_CRC) goto error;
    s = 0;

    if (config->get) {
        if (valid & SYNTIANT_CONFIG_PLL_PRESET_VALID) {
            s = ndp_mcu_read(SCRATCH_PLL_PRESET, &config_out.preset);
            if (s) goto error;
        } else {
            config_out.preset = ndp250->prev_config_preset;
        }

        s = ndp_mcu_read(NDP_CHIP_CONFIG_PLLSTS0, &data);
        if (s) goto error;
        config_out.locked = NDP_CHIP_CONFIG_PLLSTS0_PLL_LOCK_EXTRACT(data);
        DEBUG_PRINTF("PLL config_out.locked=%d\n", config_out.locked);
    }

    /* by default, set ratios to 1 and enable frac mode */
    pll_struct.ref_div_ratio = 1;
    pll_struct.out_div_ratio = 1;
    pll_struct.frac_mode = ndp250->pll_frac_mode;

    if (config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_PLL_PRESET) {
        if (config->preset >= ndp250_pll_presets_elements) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto error;
        }
        preset += config->preset;
        target_input_freq = preset->input_freq;
        target_output_freq = preset->output_freq;

        /* check to see if it's custom freq */
        if (config->preset >= (ndp250_pll_presets_elements
                               - PLL_CUSTOM_PRESET_CNT)) {
            if (!(config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_PLL_INPUT_FREQ)
               ||
               !(config->set & SYNTIANT_NDP250_CONFIG_SET_CLK_PLL_OUTPUT_FREQ))
            {
                DEBUG_PRINTF("Need to specify both input and output clk "
                             "freq\n");
                s = SYNTIANT_NDP_ERROR_ARG;
                goto error;
            }
            if (config->input_freq != SYNTIANT_NDP250_PLL_INPUT_FREQ_32P768KHZ
                 || config->output_freq >
                    SYNTIANT_NDP250_PLL_MAX_CUSTOM_OUTPUT_FREQ
                 || config->output_freq <
                    SYNTIANT_NDP250_PLL_MIN_CUSTOM_OUTPUT_FREQ) {
                s = SYNTIANT_NDP_ERROR_ARG;
                DEBUG_PRINTF("Invalid clk freq\n");
                s = SYNTIANT_NDP_ERROR_ARG;
                goto error;
            }

            DEBUG_PRINTF("Requested custom input freq=%d, output freq=%d\n",
                          config->input_freq, config->output_freq);

            target_input_freq = config->input_freq;
            target_output_freq = config->output_freq;

            /* enable frac mode */
            pll_struct.frac_mode = ndp250->pll_frac_mode = 1;
        }

        /* If want frequency => 80 MHz, need to set voltage to 0.9 V before
           trying to lock PLL at higher frequency.  If want frequency <
           80 Mhz, keep the current voltage even if it's 0.9V since the
           current voltage is suitable for current operating frequency */
        if (target_output_freq >= SYNTIANT_NDP250_PLL_0P9V_ENTRY_FREQ) {
            target_voltage = PLL_NDP250_PRESET_OP_VOLTAGE_0p9;
            s = ndp250_config_voltage(ndp, PLL_NDP250_PRESET_OP_VOLTAGE_0p9);
            if (s) {
                DEBUG_PRINTF("config voltage 0v9 failed s=%d\n", s);
                goto error;
            }
        }

        pll_struct.freq_mult_factor = pll_struct.out_div_ratio *
                                      target_output_freq / target_input_freq;
        /* below is used for VCO */
        pll_struct.loop_div_ratio = (pll_struct.freq_mult_factor <
                                     PLL_FREQ_MULT_FACTOR_CONST) ?
                                     pll_struct.freq_mult_factor:
                                     PLL_FREQ_MULT_FACTOR_CONST - 1;
        pll_struct.loop_bw = pll_struct.loop_div_ratio / 2;
        pll_struct.frac_max = 256;
        pll_struct.frac_inc = (target_output_freq * pll_struct.frac_max /
                               target_input_freq) -
                              (pll_struct.freq_mult_factor *
                               pll_struct.frac_max);
        /* select FLL */
        select_fll_pll(ndp, 0);

        /* disable PLL */
        s = syntiant_ndp250_pll_power_down(ndp, 1);
        if (s) goto error;

        s = ndp_mcu_write(SCRATCH_PLL_PRESET, config->preset);
        if (s) goto error;
        valid |= SYNTIANT_CONFIG_PLL_PRESET_VALID;
        s = syntiant_ndp120_scratch_set_valid(ndp, valid);
        if (s) goto error;
        ndp250->prev_config_preset = config->preset;

        data = target_output_freq;
        s = syntiant_ndp120_get_put_pll_clk_freq_no_sync(ndp, &data);
        if (s) goto error;

        /* disable bypass pll */
        s = syntiant_ndp250_pll_bypass(ndp, 0);
        if (s) goto error;

        /* disable fast lock */
        s = syntiant_ndp250_pll_fast_lock(ndp, 0);
        if (s) goto error;

        /* disable saturation */
        s = syntiant_ndp250_pll_saturation(ndp, 0);
        if (s) goto error;

        /* config pll */
        s= syntiant_ndp250_pll_config(ndp, &pll_struct);
        if (s) goto error;

        /* power up pll */
        s = syntiant_ndp250_pll_power_down(ndp, 0);
        if (s) goto error;

        /* reset pll */
        s = syntiant_ndp250_pll_reset(ndp);
        if (s) goto error;


        if (!wait_for_pll_lock(ndp, PLL_LOCK_WAIT_IN_MSEC)) {
            DEBUG_PRINTF("PLL unlocked...\n");
            goto error;
        }
        DEBUG_PRINTF("PLL locked\n");

        /* select PLL */
        select_fll_pll(ndp, 1);

        /* Once PLL locks, we should adjust voltage downward if needed */
        if (target_voltage < PLL_NDP250_PRESET_OP_VOLTAGE_0p9) {
            s = ndp250_config_voltage(ndp, PLL_NDP250_PRESET_OP_VOLTAGE_0p8);
            if (s) {
                DEBUG_PRINTF("config voltage 0v8 failed s=%d\n", s);
                goto error;
            }
        }

        /* disable the oscillator to save some power;
           but remember to turn it on when we use FLL next time */
        s = ndp_mcu_read(NDP_CHIP_CONFIG_FLLCTL0, &data);
        if (s) goto error;

        data = NDP_CHIP_CONFIG_FLLCTL0_ENABLE_OSC_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP_CHIP_CONFIG_FLLCTL0, data);
        if (s) goto error;
#if 0
        s = syntiant_ndp120_set_ema_setting_based_on_volt(ndp,
            preset->operating_voltage);
        if (s) goto error;
#endif
    }

    *config = config_out;

error:
    return s;
}
