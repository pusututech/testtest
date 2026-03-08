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
#include <syntiant_ilib/ndp120_regs.h>
#include <syntiant_ilib/ndp120_spi_regs.h>
#include <syntiant_ilib/syntiant_ndp.h>
#include <syntiant_ilib/syntiant_ndp120.h>
#include <syntiant_ilib/syntiant_ndp_error.h>
#include <syntiant_ilib/syntiant_ndp_driver.h>
#include <syntiant_ilib/syntiant_ndp_ilib_version.h>

#include <syntiant_ilib/syntiant_ndp120_driver.h>
#include <syntiant_ilib/syntiant_ndp120_mailbox.h>
#include <syntiant_ilib/syntiant_ndp120_ph.h>
#include <syntiant_ilib/syntiant_ndp_config.h>
#include <syntiant_packager/syntiant_package_consts.h>
#include <syntiant-dsp-firmware/ndp120_dsp_fw_state.h>

#include <syntiant-firmware/ndp120_firmware.h>
#include <syntiant-firmware/ndp120_result.h>
#include <syntiant-firmware/ndp120_orchestrator.h>
#include <syntiant-dsp-firmware/ndp120_dsp_sample.h>
#include <syntiant-firmware/ndp120_ph.h>

#include "syntiant_ndp120_config.h"
#include "syntiant_ndp_devops.h"
#include "syntiant_ndp_common_config.h"

#define member_size(type, member) sizeof(((type *)0)->member)

#define FLL_LOCK_WAIT_IN_MSEC   500
#define PLL_LOCK_WAIT_IN_MSEC   500

#define I2C_DIVA_MAX	64
#define I2C_DIVB_MAX	4
#define MAX_ERROR  0xffffffffU

enum syntiant_ndp120_internal_constants_e {
    /* TODO merge these elsewhere */
    SYNTIANT_NDP120_TARGET_CLOCK_RATE = 16000000,
    SYNTIANT_NDP120_TARGET_OVERDRIVE_CLOCK_RATE = 24000000,
    SYNTIANT_NDP120_MAX_MCU_RATE = 19200000,
    SYNTIANT_NDP120_CLKCTL0_MCUCLKDIV_NO_DIV = 1,
    SYNTIANT_NDP120_CLKCTL0_MCUCLKDIV_DIV2 = 2
};

extern int toggle_all_pdmctl_update(struct syntiant_ndp_device_s *ndp);
extern int syntiant_ndp120_set_ema_setting_based_on_volt(
            struct syntiant_ndp_device_s *ndp, int operating_voltage);
extern int syntiant_ndp120_dev_wfi_control(struct syntiant_ndp_device_s *ndp,
        syntiant_ndp120_wfi_control_t wfi_control);

/* mode_0p9v_10p752MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_0p9v_10p752MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x148},
    {0x3,0x1},
    {0x4,0xd94},
    {0x5,0x14bc},
    {0x7,0xc94},
    {0x8,0x1285},
    {0xa,0x1fe},
    {0xb,0x9d8},
    {0xc,0x445},
    {0x17,0x0},
    {0x18,0x0},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x6},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_0p9v_15p360MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_0p9v_15p360MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x1d4},
    {0x3,0x6},
    {0x4,0xd94},
    {0x5,0x14bc},
    {0x7,0xc94},
    {0x8,0x1285},
    {0xa,0x1fe},
    {0xb,0xe10},
    {0xc,0x445},
    {0x17,0x0},
    {0x18,0x0},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x6},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_0p9v_21p504MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_0p9v_21p504MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x290},
    {0x3,0x2},
    {0x4,0xd94},
    {0x5,0x14bc},
    {0x7,0xc94},
    {0x8,0x1285},
    {0xa,0x1fe},
    {0xb,0x13b0},
    {0xc,0x445},
    {0x17,0x0},
    {0x18,0x0},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x6},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_0p9v_15p360MHz_4p096MHz */
static const ndp120_pll_preset_value_t mode_0p9v_15p360MHz_4p096MHz[] = {
    {0x0,0x1f8},
    {0x1,0xf},
    {0x2,0x38},
    {0x3,0x2},
    {0x4,0x9cc},
    {0x5,0xf80},
    {0x7,0x9fa},
    {0x8,0xfaf},
    {0xa,0x1fe},
    {0xb,0x1b0},
    {0xc,0x32},
    {0x17,0x0},
    {0x18,0x0},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x6},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_0p9v_21p504MHz_4p096MHz */
static const ndp120_pll_preset_value_t mode_0p9v_21p504MHz_4p096MHz[] = {
    {0x0,0x1f8},
    {0x1,0xf},
    {0x2,0x4e},
    {0x3,0x6},
    {0x4,0x992},
    {0x5,0x10b7},
    {0x7,0x9b3},
    {0x8,0x10fa},
    {0xa,0x1fe},
    {0xb,0x25c},
    {0xc,0x46},
    {0x17,0x0},
    {0x18,0x0},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x6},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p0v_49p152MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_1p0v_49p152MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x5dc},
    {0x3,0x0},
    {0x4,0xfc8},
    {0x5,0x1580},
    {0x7,0xec8},
    {0x8,0x14b5},
    {0xa,0x1fe},
    {0xb,0x2d00},
    {0xc,0xc83},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p0v_55p296MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_1p0v_55p296MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x697},
    {0x3,0x4},
    {0x4,0xfc8},
    {0x5,0x1580},
    {0x7,0xec8},
    {0x8,0x14b5},
    {0xa,0x1fe},
    {0xb,0x32a0},
    {0xc,0xc83},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p0v_49p152MHz_4p096MHz */
static const ndp120_pll_preset_value_t mode_1p0v_49p152MHz_4p096MHz[] = {
    {0x0,0x1f8},
    {0x1,0x8},
    {0x2,0x60},
    {0x3,0x0},
    {0x4,0xbc7},
    {0x5,0x12fa},
    {0x7,0xbf4},
    {0x8,0x11aa},
    {0xa,0x1fe},
    {0xb,0x2e1},
    {0xc,0xcd},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p1v_55p296MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_1p1v_55p296MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x697},
    {0x3,0x4},
    {0x4,0xf88},
    {0x5,0x16ac},
    {0x7,0xe88},
    {0x8,0x15f4},
    {0xa,0x1fe},
    {0xb,0x32a0},
    {0xc,0xfff},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p1v_76p800MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_1p1v_76p800MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0x927},
    {0x3,0x6},
    {0x4,0xf88},
    {0x5,0x16ac},
    {0x7,0xe88},
    {0x8,0x15f4},
    {0xa,0x1fe},
    {0xb,0x4650},
    {0xc,0xfff},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p1v_98p304MHz_32p768kHz */
static const ndp120_pll_preset_value_t mode_1p1v_98p304MHz_32p768kHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0xbb8},
    {0x3,0x0},
    {0x4,0xf88},
    {0x5,0x16ac},
    {0x7,0xe88},
    {0x8,0x15f4},
    {0xa,0x1fe},
    {0xb,0x5a00},
    {0xc,0xfff},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p1v_98p304MHz_0p512MHz */
static const ndp120_pll_preset_value_t mode_1p1v_98p304MHz_0p512MHz[] = {
    {0x0,0x1f8},
    {0x1,0x1},
    {0x2,0xc0},
    {0x3,0x0},
    {0x4,0xb86},
    {0x5,0x12a8},
    {0x7,0xba4},
    {0x8,0x12e5},
    {0xa,0x1fe},
    {0xb,0x5c2},
    {0xc,0x131},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};


/* mode_1p1v_76p800MHz_4p096MHz */
static const ndp120_pll_preset_value_t mode_1p1v_76p800MHz_4p096MHz[] = {
    {0x0,0x1f8},
    {0x1,0x4},
    {0x2,0x4b},
    {0x3,0x0},
    {0x4,0xa86},
    {0x5,0x11a8},
    {0x7,0xaa4},
    {0x8,0x11e5},
    {0xa,0x1fe},
    {0xb,0x240},
    {0xc,0x98},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* mode_1p1v_98p304MHz_4p096MHz */
static const ndp120_pll_preset_value_t mode_1p1v_98p304MHz_4p096MHz[] = {
    {0x0,0x1f8},
    {0x1,0x4},
    {0x2,0x60},
    {0x3,0x0},
    {0x4,0xa86},
    {0x5,0x11a8},
    {0x7,0xaa4},
    {0x8,0x11e5},
    {0xa,0x1fe},
    {0xb,0x2e1},
    {0xc,0x98},
    {0x17,0x0},
    {0x18,0x4},
    {0x19,0x0},
    {0x1a,0x0},
    {0x20,0x1},
    {0x23,0x0},
    {0x24,0x0},
    {0x27,0x14},
    {0x38,0x0},
    {0x0, 0x0}
};

/* Define the table of PLL settings */
const ndp120_pll_preset_t ndp120_pll_presets[] = {
    {"mode_0p9v_10p752MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 10752000, mode_0p9v_10p752MHz_32p768kHz},
    {"mode_0p9v_15p360MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 15360000, mode_0p9v_15p360MHz_32p768kHz},
    {"mode_0p9v_21p504MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 21504000, mode_0p9v_21p504MHz_32p768kHz},
    {"mode_0p9v_15p360MHz_4p096MHz", PLL_PRESET_OP_VOLTAGE_0p9, 4096000, 15360000, mode_0p9v_15p360MHz_4p096MHz},
    {"mode_0p9v_21p504MHz_4p096MHz", PLL_PRESET_OP_VOLTAGE_0p9, 4096000, 21504000, mode_0p9v_21p504MHz_4p096MHz},
    {"mode_1p0v_49p152MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p0, 32768, 49152000, mode_1p0v_49p152MHz_32p768kHz},
    {"mode_1p0v_55p296MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p0, 32768, 55296000, mode_1p0v_55p296MHz_32p768kHz},
    {"mode_1p0v_49p152MHz_4p096MHz", PLL_PRESET_OP_VOLTAGE_1p0, 4096000, 49152000, mode_1p0v_49p152MHz_4p096MHz},
    {"mode_1p1v_55p296MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p1, 32768, 55296000, mode_1p1v_55p296MHz_32p768kHz},
    {"mode_1p1v_76p800MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p1, 32768, 76800000, mode_1p1v_76p800MHz_32p768kHz},
    {"mode_1p1v_98p304MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p1, 32768, 98304000, mode_1p1v_98p304MHz_32p768kHz},
    {"mode_1p1v_98p304MHz_0p512MHz", PLL_PRESET_OP_VOLTAGE_1p1, 512000, 98304000, mode_1p1v_98p304MHz_0p512MHz},
    {"mode_1p1v_76p800MHz_4p096MHz", PLL_PRESET_OP_VOLTAGE_1p1, 4096000, 76800000, mode_1p1v_76p800MHz_4p096MHz},
    {"mode_1p1v_98p304MHz_4p096MHz", PLL_PRESET_OP_VOLTAGE_1p1, 4096000, 98304000, mode_1p1v_98p304MHz_4p096MHz},
    {  NULL, 0, 0, 0, NULL}
};

const ndp120_pll_preset_t ndp200_pll_presets[] = {
    {"mode_0p9v_21p504MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 21504000, mode_0p9v_21p504MHz_32p768kHz},
    {"mode_1p0v_49p152MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p0, 32768, 49152000, mode_1p0v_49p152MHz_32p768kHz},
    {"mode_1p0v_55p296MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p0, 32768, 55296000, mode_1p0v_55p296MHz_32p768kHz},
    {"mode_1p1v_55p296MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p1, 32768, 55296000, mode_1p1v_55p296MHz_32p768kHz},
    {"mode_1p1v_76p800MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p1, 32768, 76800000, mode_1p1v_76p800MHz_32p768kHz},
    {"mode_1p1v_98p304MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_1p1, 32768, 98304000, mode_1p1v_98p304MHz_32p768kHz},
    {  NULL, 0, 0, 0, NULL}
};

/* Define the table of FLL settings */
const ndp120_fll_preset_t ndp120_fll_presets[] = {
    {"mode_fll_0p9v_15p360MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 15360000, 768000},
    {"mode_fll_0p9v_16p896MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 16896000, 768000},
    { NULL, 0, 0, 0, 0}
};


/* exclude the null terminator element */
const unsigned ndp120_pll_presets_elements = ARRAY_LEN(ndp120_pll_presets) - 1;
const unsigned ndp120_fll_presets_elements = ARRAY_LEN(ndp120_fll_presets) - 1;

/* Define the table of FLL settings */
const ndp120_fll_preset_t ndp200_fll_presets[] = {
    {"mode_fll_0p9v_24p000MHz_32p768kHz", PLL_PRESET_OP_VOLTAGE_0p9, 32768, 24000000, 768000},
    { NULL, 0, 0, 0, 0}
};


extern struct syntiant_ndp_dev_fn_s ndp_internal_state;

const unsigned ndp200_pll_presets_elements = ARRAY_LEN(ndp200_pll_presets) - 1;
const unsigned ndp200_fll_presets_elements = ARRAY_LEN(ndp200_fll_presets) - 1;

static int
syntiant_ndp120_config_clk_xtal_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_clk_xtal_t *config)
{
    uint32_t data, data_old;
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp120_config_clk_xtal_t config_out = { 0 };

    if (!config->set && !config->get) goto error;

    s = ndp_mcu_read(NDP120_CHIP_CONFIG_CLKCTL2, &data);
    if (s) goto error;

    data_old = data;
    config_out.out = NDP120_CHIP_CONFIG_CLKCTL2_XTAL_OUT_EXTRACT(data);
    config_out.osc = NDP120_CHIP_CONFIG_CLKCTL2_XTAL_OSC_EXTRACT(data);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OUT) {
        data = NDP120_CHIP_CONFIG_CLKCTL2_XTAL_OUT_MASK_INSERT(data, config->out);
    }
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OSC) {
        data = NDP120_CHIP_CONFIG_CLKCTL2_XTAL_OSC_MASK_INSERT(data, config->osc);
    }
    if (data != data_old) {
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_CLKCTL2, data);
        if (s) goto error;
    }
    *config = config_out;

error:
    return s;
}

static int
update_pll_registers(struct syntiant_ndp_device_s *ndp)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t data;

    /* read/modify/write just in case other fields are added to register */
    s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL24, &data);
    if (s) goto error;

    data = NDP120_PLL_CONFIG_PLLCTL24_REG_UPDATE_MASK_INSERT(data, 1);
    s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL24, data);
    if (s) goto error;

    data = NDP120_PLL_CONFIG_PLLCTL24_REG_UPDATE_MASK_INSERT(data, 0);
    s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL24, data);
    if (s) goto error;

error:
    return s;
}

static int
config_calc_mult_mult(unsigned int* core_clock_rate,
            unsigned int input_clock_rate, unsigned int* clock_mult,
            unsigned int* clock_div)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    /*
     * compute clock multiplier with 3 frac bits, but note
     * the FLL target is actually core_clock_rate / 2
     * numerator factor is / 2 for core_clock_rate / 2,
     * and * 2 for 1 fractional bit with which to round up
     */
    *clock_mult = (uint32_t) (*core_clock_rate << (3 - 1 + 1)) / input_clock_rate;

    /* round up */
    *clock_mult = (*clock_mult / 2) + (*clock_mult & 0x1);

    /*
     * compute reciprocal of clock multiplier with (all) 14 frac bits
     * for tracking.
     * A simple multiplication by 2^14 would overflow the clock rate
     * in the worst case (4MHz), so we multiply by the maximum
     * 2^10 and divide the core clock by 2^4(+1-1) to ensure no overflow
     * again note the FLL target is actually core_clock_rate / 2
     * denominator factor is / 2 for core_clock_rate / 2,
     * and * 2 for 1 fractional bit with which to round up
     */
    *clock_div = (uint32_t) (input_clock_rate << 10)
                 / (*core_clock_rate >> (4 + 1 + 1));

    /* round up */
    *clock_div = (*clock_div / 2) + (*clock_div & 0x1);

    /*
     * Update core clock with real divisor
     * * 2 for core_clock_rate / 2,
     * * 2  for 1 fractional bit with which to round up
     */
    *core_clock_rate = (input_clock_rate * (*clock_mult)) >> (3 - 1 - 1);
    *core_clock_rate = (*core_clock_rate / 2) + (*core_clock_rate & 0x1);

    return s;
}

static int
syntiant_ndp120_config_clk_src_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_clk_src_t *config)
{
    uint32_t data, data_old;
    uint8_t ctl, ctl_old;
    syntiant_ndp120_config_clk_src_t config_out = { 0 };
    int s = SYNTIANT_NDP_ERROR_NONE;
    const char *chip_name;
    enum pbi_version_chip_type_t_ chip_type = 0;
    chip_name = syntiant_ndp120_get_config_devtype(ndp->device_type,
        &chip_type);
    if (!strcmp(chip_name,"unknown")) {
        s = SYNTIANT_NDP_ERROR_FAIL;
        goto error;
    }
    if (!config->set && !config->get) goto error;

    s = ndp_mcu_read(NDP120_CHIP_CONFIG_CLKCTL1, &data);
    if (s) goto error;

    data_old = data;
    config_out.refsel = NDP120_CHIP_CONFIG_CLKCTL1_REFSEL_EXTRACT(data);
    config_out.clksel = NDP120_CHIP_CONFIG_CLKCTL1_CLKSEL_EXTRACT(data);
    config_out.extsel = NDP120_CHIP_CONFIG_CLKCTL1_EXTSEL_EXTRACT(data);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_REFSEL) {
        /* config->refsel ? xtalin : clkin */
        data = NDP120_CHIP_CONFIG_CLKCTL1_REFSEL_MASK_INSERT(
            data, config->refsel);
        /* make sure ie and smt is 1 regardless of refsel value */
        data = NDP120_CHIP_CONFIG_CLKCTL1_CLK_IE_MASK_INSERT(data, 1);
        data = NDP120_CHIP_CONFIG_CLKCTL1_CLK_SMT_MASK_INSERT(data, 1);
    }
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_CLKSEL) {
        data = NDP120_CHIP_CONFIG_CLKCTL1_CLKSEL_MASK_INSERT(
            data, config->clksel);
        DEBUG_PRINTF("config_clk_src: setting clksel=%s\n",
            config->clksel ? "PLL" : "FLL");
    }
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_EXTSEL) {
        data = NDP120_CHIP_CONFIG_CLKCTL1_EXTSEL_MASK_INSERT(
            data, config->extsel);
        DEBUG_PRINTF("config_clk_src: setting extsel=%s\n",
            config->extsel ? "EXT" : "INT");
    }
    if (data != data_old) {
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_CLKCTL1, data);
        if (s) goto error;
    }

    s = ndp_mcu_read(NDP120_CHIP_CONFIG_CLKCTL0, &data);
    if (s) goto error;

    data_old = data;
    config_out.force_dnn_clk
        = NDP120_CHIP_CONFIG_CLKCTL0_FORCE_DNN_CLK_EXTRACT(data);
    config_out.force_aesotp_clk
        = NDP120_CHIP_CONFIG_CLKCTL0_FORCE_AESOTP_CLK_EXTRACT(data);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_FORCE_DNN_CLK) {
        data = NDP120_CHIP_CONFIG_CLKCTL0_FORCE_DNN_CLK_MASK_INSERT(
            data, config->force_dnn_clk);
    }
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_FORCE_AESOTP_CLK) {
        data = NDP120_CHIP_CONFIG_CLKCTL0_FORCE_AESOTP_CLK_MASK_INSERT(
            data, config->force_aesotp_clk);
    }
    if (data != data_old) {
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_CLKCTL0, data);
        if (s) goto error;
    }

    s = ndp_spi_read(NDP120_SPI_CTL, &ctl);
    if (s) goto error;

    ctl_old = ctl;

    config_out.force_ext = NDP120_SPI_CTL_EXTSEL_EXTRACT(ctl);
    config_out.force_int = NDP120_SPI_CTL_INTSEL_EXTRACT(ctl);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_FORCE_EXT) {
        ctl = (uint8_t) NDP120_SPI_CTL_EXTSEL_MASK_INSERT(
            ctl, config->force_ext);
    }
    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_FORCE_INT) {
        if (config->force_int) {
            /* have to clear extsel for intsel to take effect */
            ctl = (uint8_t) NDP120_SPI_CTL_EXTSEL_MASK_INSERT(ctl, 0);
        }
        ctl = (uint8_t) NDP120_SPI_CTL_INTSEL_MASK_INSERT(
            ctl, config->force_int);
    }
    if (ctl != ctl_old) {
        s = ndp_spi_write(NDP120_SPI_CTL, ctl);
        if (s) goto error;
    }
    *config = config_out;

    /* don't check error -- DSP may not be loaded */
    (void)syntiant_ndp120_update_clock_rate_in_dsp(ndp);

error:
    return s;
}

static int inspect_frequency_voltage_combination(
        int operating_voltage, uint32_t freq)
{
    int s = SYNTIANT_NDP_ERROR_CONFIG;

    switch (operating_voltage) {
        case PLL_PRESET_OP_VOLTAGE_0p9:
            if (freq == SYNTINAT_NDP120_LOWPOWER_MODE_10p752MHz ||
                freq == SYNTINAT_NDP120_LOWPOWER_MODE_15p360MHz ||
                freq == SYNTIANT_NDP120_LOWPOWER_MODE_16p896MHz ||
                freq == SYNTINAT_NDP120_LOWPOWER_MODE_21p504MHz ||
                freq == SYNTINAT_NDP120_LOWPOWER_MODE_24p000MHz ||
                freq == SYNTINAT_NDP120_LOWPOWER_MODE_30p720MHz) {
                s = SYNTIANT_NDP_ERROR_NONE;
            }
            break;

        case PLL_PRESET_OP_VOLTAGE_1p0:
            if (freq == SYNTINAT_NDP120_NORMALPOWER_MODE_49p152MHz ||
                freq == SYNTINAT_NDP120_NORMALPOWER_MODE_55p286MHz ||
                freq == SYNTINAT_NDP120_NORMALPOWER_MODE_61p440MHz) {
                s = SYNTIANT_NDP_ERROR_NONE;
            }
            break;

        case PLL_PRESET_OP_VOLTAGE_1p1:
            if (freq == SYNTINAT_NDP120_NORMALPOWER_MODE_55p286MHz||
                freq == SYNTINAT_NDP120_HIGHPOWER_MODE_76p800MHz ||
                freq == SYNTINAT_NDP120_HIGHPOWER_MODE_98p304MHz) {
                s = SYNTIANT_NDP_ERROR_NONE;
            }
            break;

        default:
            s = SYNTIANT_NDP_ERROR_CONFIG;
            break;
    }
    return s;
}

int
syntiant_ndp120_config_clk_src_all_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t input_freq = 0;

    syntiant_ndp120_config_clk_src_t *config =
                    (syntiant_ndp120_config_clk_src_t *) cfg;
    DEBUG_PRINTF("->> syntiant_ndp120_config_clk_src_all_no_sync...\n");

    if (config->extsel) {
        /* for external clk source freq should be freq <= 21.504 MHz, 0.9V*/
        s = syntiant_ndp120_get_put_ext_clk_freq_no_sync(ndp, &input_freq);
        if (s) goto error;
        s = inspect_frequency_voltage_combination(PLL_PRESET_OP_VOLTAGE_0p9,
            input_freq);
        if (s) {
            DEBUG_PRINTF("Invalid clk freq (%d) and voltage combination\n",
                input_freq);
            goto error;
        }
        s = syntiant_ndp120_set_ema_setting_based_on_volt(ndp,
            PLL_PRESET_OP_VOLTAGE_0p9);
        if (s) goto error;
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_REFSEL) {
        syntiant_ndp120_config_clk_xtal_t config_clk_xtal = {
            0, SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OUT | SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OSC, 0, 0
        };
        if (config->refsel) {
            config_clk_xtal.osc = config_clk_xtal.out = 1;
        }
        s = syntiant_ndp120_config_clk_xtal_no_sync(ndp, &config_clk_xtal);
        if (s) goto error;
        /* delay 100 ms */
    }

    s = syntiant_ndp120_config_clk_src_no_sync(ndp, config);
    if(s) goto error;

error:
    return s;
}

static int
wait_for_pll_lock(struct syntiant_ndp_device_s *ndp, long int timeout_ms)
{
    int s, locked = 0;
    uint32_t data;
    syntiant_ms_time timeout;
    syntiant_get_ms_time(&timeout);

    DEBUG_PRINTF("->> wait_for_pll_lock:\n");
    do {
        /* write to data_strobe */
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL15, &data);
        if (s) {
            DEBUG_PRINTF("wait_for_pll_lock: read PLLCTL15 failed s=%d\n", s);
            goto error;
        }
        data = NDP120_PLL_CONFIG_PLLCTL15_SAMPLE_STROBE_MASK_INSERT(data, 1);
        s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL15, data);
        if (s) {
            DEBUG_PRINTF("wait_for_pll_lock: write PLLCTL15 failed s=%d\n", s);
            goto error;
        }
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLSTS7, &data);
        if (s) {
            DEBUG_PRINTF("wait_for_pll_lock: read PLLSTS7 failed s=%d\n", s);
            goto error;
        }
        if (NDP120_PLL_CONFIG_PLLSTS7_LOCK_DETECT_EXTRACT(data)) {
            DEBUG_PRINTF("wait_for_pll_lock: PLL locked! (PLLSTS7=%#x)\n", data);
            locked = 1;
            goto error;
        }
    } while (syntiant_get_ms_elapsed(&timeout) < (unsigned long)timeout_ms);
    DEBUG_PRINTF("wait_for_pll_lock: timeout (PLLSTS7=%#x)\n", data);
error:
    return locked;
}

static int
wait_for_fll_lock(struct syntiant_ndp_device_s *ndp, long int timeout_ms)
{
    int s, locked = 0;
    uint32_t data;
    syntiant_ms_time timeout;
    syntiant_get_ms_time(&timeout);

    DEBUG_PRINTF("->> wait_for_fll_lock:\n");
    do {
        s = ndp_mcu_read(NDP120_CHIP_CONFIG_FLLSTS0, &data);
        if (s) {
            DEBUG_PRINTF("wait_for_fll_lock: read FLLSTS0 failed s=%d\n", s);
            goto error;
        }
        if (NDP120_CHIP_CONFIG_FLLSTS0_LOCKED_EXTRACT(data)) {
            DEBUG_PRINTF("wait_for_fll_lock: FLL locked! (FLLSTS0=%#x)\n", data);
            locked = 1;
            goto error;
        }
    } while (syntiant_get_ms_elapsed(&timeout) < (unsigned long)timeout_ms);
    DEBUG_PRINTF("wait_for_fll_lock: timeout (FLLSTS0=%#x)\n", data);
error:
    return locked;
}

/* use PLL or else FLL */
static void select_fll_pll(struct syntiant_ndp_device_s *ndp, int pll) {
    syntiant_ndp120_config_clk_src_t src_config = { 0 };
    DEBUG_PRINTF("~~> select_fll_pll: switching clock (pll=%d)\n", pll);
    src_config.set |= SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_CLKSEL;
    src_config.set |= SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_EXTSEL;
    src_config.clksel = !!pll;
    src_config.extsel = 0;
    syntiant_ndp120_config_clk_src_no_sync(ndp, &src_config);
}

int
syntiant_ndp120_config_clk_fll_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_clk_fll_t *config)
{
    const ndp120_fll_preset_t *preset;
    uint8_t ctl;
    unsigned int input_clock_rate = 0;
    unsigned int core_clock_rate = 0;
    unsigned int clock_mult, clock_div, module_clock_div;
    uint32_t clkctl0, fllctl0, fllctl1, fllctl2;

    /* this value index different for each config */
    uint32_t data;
    uint32_t valid;
    uint32_t adx;
    syntiant_ndp120_config_clk_fll_t config_out = { 0 };
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    if (!config->set && !config->get) goto error;

    s = syntiant_ndp120_scratch_get_valid(ndp, &valid);
    if (s && s != SYNTIANT_NDP_ERROR_CRC) goto error;
    s = 0;

    if (config->get) {
        if (valid & SYNTIANT_CONFIG_FLL_PRESET_VALID) {
            adx = SCRATCH_FLL_PRESET;
            s = ndp_mcu_read(adx, &config_out.preset);
            if (s) goto error;
        } else {
            config_out.preset = ndp->d.ndp120.prev_config_preset;
        }
        s = ndp_mcu_read(NDP120_CHIP_CONFIG_FLLSTS0, &data);
        if (s) goto error;
        config_out.locked = NDP120_CHIP_CONFIG_FLLSTS0_LOCKED_EXTRACT(data);
        DEBUG_PRINTF("FLL: config_out.locked=%d\n", config_out.locked);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_FLL_PRESET) {
        if (sc2_get_device_type(ndp) == SYNTIANT_NDP200A0) {
            if (config->preset >= (ARRAY_LEN(ndp200_fll_presets) - 1)) {
                s = SYNTIANT_NDP_ERROR_ARG;
                goto error;
            }
            preset = &ndp200_fll_presets[config->preset];
        } else {
            if (config->preset >= (ARRAY_LEN(ndp120_fll_presets) - 1)) {
                s = SYNTIANT_NDP_ERROR_ARG;
                goto error;
            }
            preset = &ndp120_fll_presets[config->preset];
        }

        DEBUG_PRINTF("syntiant_ndp120_config_clk_fll_no_sync: "
            "preset=%d input_freq=%d output_freq=%d pdm_freq=%d\n",
            config->preset, preset->input_freq, preset->output_freq,
            preset->pdm_freq);

        s = inspect_frequency_voltage_combination(preset->operating_voltage,
            preset->output_freq);
        if (s) {
            DEBUG_PRINTF("Invalid clk freq and voltage combination\n");
            goto error;
        }

        s = ndp_spi_read(NDP120_SPI_CTL, &ctl);
        if (s) goto error;

        /* retrieve input clock */
        s = syntiant_ndp120_get_put_ext_clk_freq_no_sync(
            ndp, (uint32_t *)&input_clock_rate);
        if (s) goto error;
        DEBUG_PRINTF("syntiant_ndp120_config_clk_fll_no_sync: input_clock_rate=%d\n",
            input_clock_rate);

        /* for ndp200 there is no external clock */
        if (sc2_get_device_type(ndp) == SYNTIANT_NDP200A0) {
            input_clock_rate = preset->input_freq;
        }

        /* Determine internal clock rate */
        /* Ensure what FLL plans to use as input freq is the same
           as previously set */
        if ((preset->input_freq != input_clock_rate) || !input_clock_rate) {
            s = SYNTIANT_NDP_ERROR_CONFIG;
            goto error;
        }

        /* -------------------------------------------------------
         * Configures the internal FLL
         * ------------------------------------------------------- */

        /* find out if external clock is already on and turn it off */
        if (NDP120_SPI_CTL_EXTSEL_EXTRACT(ctl)) {
            ctl = (uint8_t) NDP120_SPI_CTL_EXTSEL_MASK_INSERT(ctl, 0);
            s = ndp_spi_write(NDP120_SPI_CTL, ctl);
            if (s) goto error;
        }

        /* select FLL */
        select_fll_pll(ndp, 0);

        /* turn on FLL ref clock clockgate in fllctl0 */
        fllctl0 = NDP120_CHIP_CONFIG_FLLCTL0_DEFAULT;
        fllctl0 = NDP120_CHIP_CONFIG_FLLCTL0_CLK_ENABLE_INSERT(fllctl0, 1);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_FLLCTL0, fllctl0);
        if (s) goto error;

        /* calculate targeted core clock rate */
        core_clock_rate = preset->output_freq;
        config_calc_mult_mult(&core_clock_rate, input_clock_rate,
            &clock_mult, &clock_div);
        DEBUG_PRINTF("config_calc_mult_mult: core_clock_rate=%d, "
            "input_clock_rate=%d, clock_mult=%#x, clock_div=%#x\n",
            core_clock_rate, input_clock_rate, clock_mult, clock_div);

        /* Forward write (no read/modify/write til clock rate is high */
        fllctl1 = NDP120_CHIP_CONFIG_FLLCTL1_DEFAULT;
        fllctl1 = NDP120_CHIP_CONFIG_FLLCTL1_FREQMULT_MASK_INSERT(
            fllctl1, clock_mult);
        fllctl1 = NDP120_CHIP_CONFIG_FLLCTL1_FREQDIV_MASK_INSERT(
            fllctl1, clock_div);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_FLLCTL1, fllctl1);
        if (s) goto error;

        /* fix for #108 [HLS - ClockMult] FLL loop gain bug */
        fllctl2 = NDP120_CHIP_CONFIG_FLLCTL2_DEFAULT;
        fllctl2 = NDP120_CHIP_CONFIG_FLLCTL2_LOOPGAIN1_MASK_INSERT(
            fllctl2, 0x7);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_FLLCTL2, fllctl2);
        if (s) goto error;

        /* Turn on enable, enable tracking, and clockgate enable */
        fllctl0 = NDP120_CHIP_CONFIG_FLLCTL0_DEFAULT;
        fllctl0 = NDP120_CHIP_CONFIG_FLLCTL0_ENABLETRACKING_MASK_INSERT(fllctl0, 1);
        fllctl0 = NDP120_CHIP_CONFIG_FLLCTL0_ENABLE_MASK_INSERT(fllctl0, 1);
        fllctl0 = NDP120_CHIP_CONFIG_FLLCTL0_CLK_ENABLE_INSERT(fllctl0, 1);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_FLLCTL0, fllctl0);
        if (s) goto error;

        /* wait for FLL lock */
        if (!wait_for_fll_lock(ndp, FLL_LOCK_WAIT_IN_MSEC)) {
            s = SYNTIANT_NDP_ERROR_FAIL;
            DEBUG_PRINTF("FLL unlocked\n");
            goto error;
        }
        DEBUG_PRINTF("FLL locked\n");

        /* -------------------------------------------------------
         *    This sections updates internal clock dividers
         * ------------------------------------------------------- */
        module_clock_div = SYNTIANT_NDP120_CLKCTL0_MCUCLKDIV_NO_DIV;
        /* For NDP200 don't divide the clk */
        if (core_clock_rate > SYNTIANT_NDP120_MAX_MCU_RATE &&
                sc2_get_device_type(ndp) != SYNTIANT_NDP200A0) {
            module_clock_div = SYNTIANT_NDP120_CLKCTL0_MCUCLKDIV_DIV2;
        }

        clkctl0 = NDP120_CHIP_CONFIG_CLKCTL0_MCUCLKDIV_MASK_INSERT(
            NDP120_CHIP_CONFIG_CLKCTL0_DEFAULT, module_clock_div);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_CLKCTL0, clkctl0);
        if (s) goto error;

        adx = SCRATCH_FLL_PRESET;
        s = ndp_mcu_write(adx, config->preset);
        if (s) goto error;
        valid |= SYNTIANT_CONFIG_FLL_PRESET_VALID;
        s = syntiant_ndp120_scratch_set_valid(ndp, valid);
        if (s) goto error;
        ndp->d.ndp120.prev_config_preset = config->preset;

        /* save core clock rate in scratch area */
        data = core_clock_rate;
        s = syntiant_ndp120_get_put_fll_clk_freq_no_sync(ndp, &data);
        if (s) goto error;

        s = syntiant_ndp120_set_ema_setting_based_on_volt(ndp,
            preset->operating_voltage);
        if (s) goto error;
    }

    *config = config_out;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;

    return s;
}

int
syntiant_ndp120_config_clk_pll_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg)
{
    const ndp120_pll_preset_t *preset;
    const ndp120_pll_preset_value_t *preset_value;

    /* this value index different for each config */
    uint32_t data;
    uint32_t valid;
    uint32_t adx;
    syntiant_ndp120_config_clk_pll_t config_out = { 0 };
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp120_config_clk_pll_t *config = (syntiant_ndp120_config_clk_pll_t *) cfg;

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
            adx = SCRATCH_PLL_PRESET;
            s = ndp_mcu_read(adx, &config_out.preset);
            if (s) goto error;
        } else {
            config_out.preset = ndp->d.ndp120.prev_config_preset;
        }
        /* write to data_strobe */
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL15, &data);
        if (s) goto error;
        data = NDP120_PLL_CONFIG_PLLCTL15_SAMPLE_STROBE_MASK_INSERT(data, 1);
        s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL15, data);
        if (s) goto error;
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLSTS7, &data);
        if (s) goto error;
        config_out.locked = NDP120_PLL_CONFIG_PLLSTS7_LOCK_DETECT_EXTRACT(data);
        DEBUG_PRINTF("PLL config_out.locked=%d\n", config_out.locked);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_CLK_PLL_PRESET) {
        if (config->preset >= (ARRAY_LEN(ndp120_pll_presets) - 1)) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto error;
        }
        preset = &ndp120_pll_presets[config->preset];
        preset_value = preset->values;

        s = inspect_frequency_voltage_combination(preset->operating_voltage,
            preset->output_freq);
        if (s) {
            DEBUG_PRINTF("Invalid clk freq and voltage combination\n");
            goto error;
        }

        /* select FLL */
        select_fll_pll(ndp, 0);

        /* disable PLL */
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL0, &data);
        if (s) goto error;
        data = NDP120_PLL_CONFIG_PLLCTL0_PLL_ENABLE_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL0, data);
        if (s) goto error;

        /* tell the pll to update the regs */
        s = update_pll_registers(ndp);
        if (s) goto error;

        /* updates for other regs*/
        /* Offsets are byte offsets, must multiply by 4 for proper reg */
        while (preset_value->offset != 0 || preset_value->value != 0) {
            adx = NDP120_PLL_CONFIG + (uint32_t) (preset_value->offset << 2);
            s = ndp_mcu_write(adx, preset_value->value);
            if (s) goto error;
            ++preset_value;
        }
        adx = SCRATCH_PLL_PRESET;
        s = ndp_mcu_write(adx, config->preset);
        if (s) goto error;
        valid |= SYNTIANT_CONFIG_PLL_PRESET_VALID;
        s = syntiant_ndp120_scratch_set_valid(ndp, valid);
        if (s) goto error;
        ndp->d.ndp120.prev_config_preset = config->preset;

        data = preset->output_freq;
        s = syntiant_ndp120_get_put_pll_clk_freq_no_sync(ndp, &data);
        if (s) goto error;

        /* tell the pll to update the regs */
        s = update_pll_registers(ndp);
        if (s) goto error;

        /* toggle the pll_config.pllctl0.dco_norm_enable 1 --> 0 --> 1 */
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL0, &data);
        if (s) goto error;
        data = NDP120_PLL_CONFIG_PLLCTL0_DCO_NORM_ENABLE_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL0, data);
        if (s) goto error;

        /* tell the pll to update the regs */
        s = update_pll_registers(ndp);
        if (s) goto error;

        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL0, &data);
        if (s) goto error;

        data = NDP120_PLL_CONFIG_PLLCTL0_DCO_NORM_ENABLE_MASK_INSERT(data, 1);
        s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL0, data);
        if (s) goto error;

        /* tell the pll to update the regs */
        s = update_pll_registers(ndp);
        if (s) goto error;

        /* enable PLL */
        s = ndp_mcu_read(NDP120_PLL_CONFIG_PLLCTL0, &data);
        if (s) goto error;
        data = NDP120_PLL_CONFIG_PLLCTL0_PLL_ENABLE_MASK_INSERT(data, 1);
        s = ndp_mcu_write(NDP120_PLL_CONFIG_PLLCTL0, data);
        if (s) goto error;

        /* tell the pll to update the regs */
        s = update_pll_registers(ndp);
        if (s) goto error;

        if (!wait_for_pll_lock(ndp, PLL_LOCK_WAIT_IN_MSEC)) {
            DEBUG_PRINTF("PLL unlocked...\n");
        } else {
            DEBUG_PRINTF("PLL locked\n");
        }
        if (!config->no_switch) {
            select_fll_pll(ndp, 1);
            /* Since PLL doesn't lock always at the first instance, setting
             * a wait loop to give it sufficient time for locking
             */
            if (!wait_for_pll_lock(ndp, PLL_LOCK_WAIT_IN_MSEC)) {
                s = SYNTIANT_NDP_ERROR_FAIL;
                DEBUG_PRINTF("PLL still unlocked\n");
                goto error;
            }
            DEBUG_PRINTF("PLL locked 2\n");
        }

        /* if crystal is used, after PLL locks, set ie and smt to 0 */
        s = ndp_mcu_read(NDP120_CHIP_CONFIG_CLKCTL1, &data);
        if (s) goto error;

        if (NDP120_CHIP_CONFIG_CLKCTL1_REFSEL_EXTRACT(data)) {
            data = NDP120_CHIP_CONFIG_CLKCTL1_CLK_IE_MASK_INSERT(data, 0);
            data = NDP120_CHIP_CONFIG_CLKCTL1_CLK_SMT_MASK_INSERT(data, 0);
            s = ndp_mcu_write(NDP120_CHIP_CONFIG_CLKCTL1, data);
            if (s) goto error;
        }

        /* disable the oscillator */
        s = ndp_mcu_read(NDP120_CHIP_CONFIG_FLLCTL0, &data);
        if (s) goto error;
        data = NDP120_CHIP_CONFIG_FLLCTL0_ENABLE_OSC_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_FLLCTL0, data);
        if (s) goto error;
        s = syntiant_ndp120_set_ema_setting_based_on_volt(ndp,
            preset->operating_voltage);
        if (s) goto error;
    }

    *config = config_out;

error:
    return s;
}

static int determine_main_clk_src(struct syntiant_ndp_device_s *ndp, uint32_t *src)
{
    int s;

    /* raw reg values */
    uint8_t spi_ctl;
    uint32_t mcu_chip_config_clkctl1;

    /* extracted fields */
    uint32_t spi_ctl_extsel;
    uint32_t spi_ctl_intsel;

    uint32_t mcu_chip_config_clksel;
    uint32_t mcu_chip_config_refsel;
    uint32_t mcu_chip_config_extsel;

    /* mux logic */
    uint32_t extsel;
    uint32_t clksel;
    uint32_t refsel;

    *src = 0;

    s = ndp_spi_read(NDP120_SPI_CTL, &spi_ctl);
    if (s) goto error;

    s = ndp_mcu_read(NDP120_CHIP_CONFIG_CLKCTL1, &mcu_chip_config_clkctl1);
    if (s) goto error;

    spi_ctl_extsel = NDP120_SPI_CTL_EXTSEL_EXTRACT(spi_ctl);
    spi_ctl_intsel = NDP120_SPI_CTL_INTSEL_EXTRACT(spi_ctl);

    mcu_chip_config_clksel = NDP120_CHIP_CONFIG_CLKCTL1_CLKSEL_EXTRACT(mcu_chip_config_clkctl1);
    mcu_chip_config_refsel = NDP120_CHIP_CONFIG_CLKCTL1_REFSEL_EXTRACT(mcu_chip_config_clkctl1);
    mcu_chip_config_extsel = NDP120_CHIP_CONFIG_CLKCTL1_EXTSEL_EXTRACT(mcu_chip_config_clkctl1);

    extsel = spi_ctl_extsel || ((!spi_ctl_intsel) && mcu_chip_config_extsel);
    clksel = (!spi_ctl_intsel) && mcu_chip_config_clksel;
    refsel = (!spi_ctl_extsel) && mcu_chip_config_refsel;

    (void)refsel; /* not using this right now */

    if (extsel) {
        *src = SYNTIANT_NDP120_MAIN_CLK_SRC_EXT;
    } else if (clksel) {
        *src = SYNTIANT_NDP120_MAIN_CLK_SRC_PLL;
    } else {
        *src = SYNTIANT_NDP120_MAIN_CLK_SRC_FLL;
    }

error:
    return s;
}

int
syntiant_ndp120_get_main_clk_freq_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq)
{
    int s;
    uint32_t src;

    DEBUG_PRINTF("~~> syntiant_ndp120_get_main_clk_freq_no_sync...\n");
    /* clear before "get" operation */
    *freq = 0;

    s = determine_main_clk_src(ndp, &src);
    if (s) goto error;

    switch (src) {
    case SYNTIANT_NDP120_MAIN_CLK_SRC_EXT:
        s = syntiant_ndp120_get_put_ext_clk_freq_no_sync(ndp, freq);
        break;
    case SYNTIANT_NDP120_MAIN_CLK_SRC_PLL:
        s = syntiant_ndp120_get_put_pll_clk_freq_no_sync(ndp, freq);
        break;
    case SYNTIANT_NDP120_MAIN_CLK_SRC_FLL:
        s = syntiant_ndp120_get_put_fll_clk_freq_no_sync(ndp, freq);
        break;
    default:
        s = SYNTIANT_NDP_ERROR_CONFIG;
        break;
    }
    if (!*freq) {
        *freq = ndp->d.ndp120.core_clock_freq;
        DEBUG_PRINTF("~~> get_main_clk_freq: using saved core_clock_freq %d\n",
            *freq);
    }
error:
    return s;
}

static int
syntiant_ndp120_config_i2s_disable(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_i2s_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t i2sctl, audctrl2;

    s = ndp_mcu_read(NDP120_DSP_CONFIG_I2SCTL(config->interface), &i2sctl);
    if (s) goto out;

    /* disable i2sctl */
    i2sctl = NDP120_DSP_CONFIG_I2SCTL_ENABLE_MASK_INSERT(i2sctl, 0);
    s = ndp_mcu_write(NDP120_DSP_CONFIG_I2SCTL(config->interface), i2sctl);
    if (s) goto out;

    /* disable aud2ctl */
    s = ndp_mcu_read(NDP120_CHIP_CONFIG_AUDCTRL2, &audctrl2);
    if (s) goto out;
    audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_OE_MASK_INSERT(audctrl2,
            NDP120_CHIP_CONFIG_AUDCTRL2_OE_DISABLE);
    audctrl2 =  NDP120_CHIP_CONFIG_AUDCTRL2_IE_MASK_INSERT(audctrl2,
            NDP120_CHIP_CONFIG_AUDCTRL2_IE_DISABLE);
    /* reset aud2 out block */
    audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_RSTB_MASK_INSERT(audctrl2, 0);
    s = ndp_mcu_write(NDP120_CHIP_CONFIG_AUDCTRL2, audctrl2);
    if (s) goto out;

out:
    return s;
}

static
int syntiant_ndp120_reset_and_enable_i2s(
        struct syntiant_ndp_device_s *ndp, uint32_t interface)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t adx;
    uint32_t payload_in_MSB[NDP120_DSP_MB_H2D_SIZE] = {0};

    adx = NDP120_DSP_MB_H2D_ADDR;
    payload_in_MSB[0] = NDP120_H2D_MB_SET_PAYLOAD(payload_in_MSB[0],
            interface);
    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU, adx,
		payload_in_MSB, sizeof(payload_in_MSB));
    if (s) {
        goto error;
    }
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            NDP120_DSP_MB_H2D_EXT_RESET_AND_ENABLE_I2S, NULL);
    if (s) {
        goto error;
    }

error:
    return s;
}

int
syntiant_ndp120_config_i2s_no_sync(
    struct syntiant_ndp_device_s *ndp, void *void_config)
{
    syntiant_ndp120_config_i2s_t *config =
        (syntiant_ndp120_config_i2s_t *) void_config;
    int s = SYNTIANT_NDP_ERROR_NONE;
    int i;
    uint32_t temp;
    uint32_t data, data_old;
    uint32_t dsp_fw_state_ptr;
    uint32_t tdmchnctl;

    uint32_t frphasestep = 0;
    ndp120_dsp_fw_aud2_config_t aud2_config, aud2_config_old;

    DEBUG_PRINTF("->> syntiant_ndp120_config_i2s_no_sync...\n");
    if (config->interface > NDP120_CHIP_CONFIG_AUDCTRL_COUNT) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto done;
    }
    if (!config->set && !config->get) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto done;
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_DISABLE) {
        return syntiant_ndp120_config_i2s_disable(ndp, config);
    }

    s = ndp_mcu_read(NDP120_DSP_CONFIG_I2SCTL(config->interface), &data);
    if (s) goto done;

    data_old = data;

    if (config-> set) {
        /* enable = 0 */
        data = NDP120_DSP_CONFIG_I2SCTL_ENABLE_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP120_DSP_CONFIG_I2SCTL(config->interface), data);
        if (s) goto done;

        /* init = 1 */
        /* init = 0 */
        for (i = 1; i >= 0; --i) {
            data = NDP120_DSP_CONFIG_I2SCTL_INIT_MASK_INSERT(data, (uint32_t)i);
            s = ndp_mcu_write(NDP120_DSP_CONFIG_I2SCTL(config->interface), data);
            if (s) goto done;
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_MODE) {
        switch (config->mode) {
        case SYNTIANT_NDP120_CONFIG_VALUE_I2S_MODE_STANDARD:
        /* fall-through */
        case SYNTIANT_NDP120_CONFIG_VALUE_I2S_MODE_TDM:
            data = NDP120_DSP_CONFIG_I2SCTL_MODE_MASK_INSERT(data, config->mode);
            break;
        default:
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }
    }

    if (config->set) {
        if (config->freq < 16000 || config->freq > 48000) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_FRAMESIZE) {
        if (config->framesize > 0x20) {
            s = SYNTIANT_NDP_ERROR_ARG;;
            goto done;
        }
        data = NDP120_DSP_CONFIG_I2SCTL_FRAMESIZE_MASK_INSERT(data, config->framesize);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_SAMPLESIZE) {
        if (config->samplesize > 0x20) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }

        data = NDP120_DSP_CONFIG_I2SCTL_SAMPLESIZE_MASK_INSERT(data, config->samplesize);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_MSB_INDEX) {
        if (config->msb_index > 0x1e) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }
        data = NDP120_DSP_CONFIG_I2SCTL_MSBINDEX_MASK_INSERT(data, config->msb_index);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_PACKED) {
        data = NDP120_DSP_CONFIG_I2SCTL_PACKED_MASK_INSERT(data, (uint32_t)!!config->packed);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_EDGE) {
        data = NDP120_DSP_CONFIG_I2SCTL_NEGEDGEENABLE_MASK_INSERT(data, (uint32_t)!!config->edge);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_DELAYED_FLOP_SENSITIVITY) {
        data = NDP120_DSP_CONFIG_I2SCTL_DELAYEDFLOPSENSITIVITY_MASK_INSERT(data, (uint32_t)!!config->delayed_flop_sensitivity);
    }

    if (config->interface == NDP120_DSP_AUDIO_CHAN_AUD2) {
        uint32_t audctrl2, audctrl2_old;
        uint32_t main_clk = 0;
        uint32_t aud2clkoutdiv, aud2clkdiv, framesize, packed;

        framesize = NDP120_DSP_CONFIG_I2SCTL_FRAMESIZE_EXTRACT(data);
        packed = NDP120_DSP_CONFIG_I2SCTL_PACKED_EXTRACT(data);

        /* is this only for aud2? ¯\_(ツ)_/¯ */
        if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUDIO_OUT_FS_EXT_ENABLE) {
            data = NDP120_DSP_CONFIG_I2SCTL_AUDIO_OUT_FS_EXT_ENABLE_MASK_INSERT(data,
                    (uint32_t) !!config->audio_out_fs_ext_enable);
        }

        s = syntiant_ndp120_get_main_clk_freq_no_sync(ndp, &main_clk);
        if (s) goto done;

        DEBUG_PRINTF("~~> using main clock %u\n", main_clk);

        /* audctrl2 */
        s = ndp_mcu_read(NDP120_CHIP_CONFIG_AUDCTRL2, &audctrl2);
        if (s) goto done;
        audctrl2_old = audctrl2;

        if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUD2CLKOUTNEEDED) {
            audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_AUD2CLKOUTNEEDED_MASK_INSERT(
                audctrl2, (uint32_t) !!config->aud2clkoutneeded);
        }

        temp = (4 * config->freq * framesize * (packed ? 2 : 1));
        if (temp != 0 && config->set) {
            aud2clkoutdiv = main_clk / temp;
            aud2clkdiv = aud2clkoutdiv / 2;

            audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_AUD2CLKOUTDIV_MASK_INSERT(
                audctrl2, aud2clkoutdiv);
            audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_AUD2CLKDIV_MASK_INSERT(
                audctrl2, aud2clkdiv);
        }

        if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUD2_OUT_MODE) {
            switch (config->aud2_out_mode) {
                case SYNTIANT_NDP120_CONFIG_VALUE_I2S_AUD2_OUT_MODE_MASTER:
                    audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_OE_MASK_INSERT(
                        audctrl2, NDP120_CHIP_CONFIG_AUDCTRL2_OE_I2S_MASTER);
                    audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_IE_MASK_INSERT(
                        audctrl2, NDP120_CHIP_CONFIG_AUDCTRL2_IE_I2S_MASTER);
                    break;
                case SYNTIANT_NDP120_CONFIG_VALUE_I2S_AUD2_OUT_MODE_SLAVE:
                    audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_OE_MASK_INSERT(
                        audctrl2, NDP120_CHIP_CONFIG_AUDCTRL2_OE_I2S_SLAVE);
                    audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_IE_MASK_INSERT(
                        audctrl2, NDP120_CHIP_CONFIG_AUDCTRL2_IE_I2S_SLAVE);
                    break;
            }
        }

        audctrl2 = NDP120_CHIP_CONFIG_AUDCTRL2_RSTB_MASK_INSERT(audctrl2, 1);

        if (config->set && audctrl2 != audctrl2_old) {
            s = ndp_mcu_write(NDP120_CHIP_CONFIG_AUDCTRL2, audctrl2);
            if (s) goto done;
        }
        dsp_fw_state_ptr = syntiant_ndp120_get_dsp_fw_pointer(ndp);
        if (!dsp_fw_state_ptr) {
            s = SYNTIANT_NDP_ERROR_UNINIT;
            goto done;
        }

        dsp_fw_state_ptr += (uint32_t)offsetof(ndp120_dsp_fw_state_t, aud2_config);
        s = ndp_mcu_read_block(dsp_fw_state_ptr, &aud2_config, sizeof(aud2_config));
        if (s) goto done;

        memcpy(&aud2_config_old, &aud2_config, sizeof(aud2_config));

        if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUD2_SRC_TYPE) {
            aud2_config.src_type = (uint8_t)config->aud2_src_type;
        }

        if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUD2_SRC_PARAM) {
            aud2_config.src_param = (uint8_t)config->aud2_src_param;
        }

        if (memcmp(&aud2_config, &aud2_config_old, sizeof(aud2_config))) {
            s = ndp_mcu_write_block(dsp_fw_state_ptr, &aud2_config, sizeof(aud2_config));
            if (s) goto done;
        }

        if (config->get) {
            config->aud2clkoutneeded = NDP120_CHIP_CONFIG_AUDCTRL2_AUD2CLKOUTNEEDED_EXTRACT(audctrl2_old);
            config->aud2_out_mode = NDP120_CHIP_CONFIG_AUDCTRL2_OE_EXTRACT(audctrl2_old) == NDP120_CHIP_CONFIG_AUDCTRL2_OE_I2S_MASTER ?
                SYNTIANT_NDP120_CONFIG_VALUE_I2S_AUD2_OUT_MODE_MASTER :
                SYNTIANT_NDP120_CONFIG_VALUE_I2S_AUD2_OUT_MODE_SLAVE;

            config->aud2_src_type = aud2_config_old.src_type;
            config->aud2_src_param = aud2_config_old.src_param;
            config->packed = NDP120_DSP_CONFIG_I2SCTL_PACKED_EXTRACT(data_old);

            aud2clkoutdiv = NDP120_CHIP_CONFIG_AUDCTRL2_AUD2CLKOUTDIV_EXTRACT(audctrl2_old);
            config->freq = main_clk  / aud2clkoutdiv / 4  / 16 / (config->packed ? 2 : 1);
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_DUAL_CHANNEL_TDM) {
        /* Configuring AUD2 as TDM4 channel output interface */
        if (config->interface != NDP120_DSP_AUDIO_CHAN_AUD2) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }

        data = NDP120_DSP_CONFIG_I2SCTL_DUALCHANTDM_MASK_INSERT(data,
            (uint32_t)!!config->dual_channel_tdm);
        /* set TDMCHNCTL[3] ; Assumption: 4 ch input from aud0 and aud1
         * Only TDM4 has been supported since NDP120 can take upto 4 ch input.
         */
        s = ndp_mcu_read(NDP120_DSP_CONFIG_TDMCHNCTL(
              NDP120_DSP_CONFIG_TDMCHNCTL_COUNT - 1), &tdmchnctl);
        if (s) goto done;
        tdmchnctl = NDP120_DSP_CONFIG_TDMCHNCTL_TDMCHNLLEFTSEL_MASK_INSERT(
            tdmchnctl, 2);
        tdmchnctl = NDP120_DSP_CONFIG_TDMCHNCTL_TDMCHNLRIGHTSEL_MASK_INSERT(
            tdmchnctl, 3);
        s = ndp_mcu_write(NDP120_DSP_CONFIG_TDMCHNCTL(
              NDP120_DSP_CONFIG_TDMCHNCTL_COUNT - 1), tdmchnctl);
        if (s) goto done;
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_LEFTCHENABLE) {
        data = NDP120_DSP_CONFIG_I2SCTL_LEFTCHENABLE_MASK_INSERT(data,
            (uint32_t)!!config->leftchenable);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_RIGHTCHENABLE) {
        data = NDP120_DSP_CONFIG_I2SCTL_RIGHTCHENABLE_MASK_INSERT(data,
            (uint32_t)!!config->rightchenable);
    }

    if (config->get) {
        uint32_t farrowcfg;
        config->mode = NDP120_DSP_CONFIG_I2SCTL_MODE_EXTRACT(data_old);
        config->framesize = NDP120_DSP_CONFIG_I2SCTL_FRAMESIZE_EXTRACT(data_old);
        config->samplesize = NDP120_DSP_CONFIG_I2SCTL_SAMPLESIZE_EXTRACT(data_old);
        config->msb_index = NDP120_DSP_CONFIG_I2SCTL_MSBINDEX_EXTRACT(data_old);
        config->packed = NDP120_DSP_CONFIG_I2SCTL_PACKED_EXTRACT(data_old);
        config->edge = NDP120_DSP_CONFIG_I2SCTL_NEGEDGEENABLE_EXTRACT(data_old);
        config->delayed_flop_sensitivity = NDP120_DSP_CONFIG_I2SCTL_DELAYEDFLOPSENSITIVITY_EXTRACT(data_old);
        config->audio_out_fs_ext_enable = NDP120_DSP_CONFIG_I2SCTL_AUDIO_OUT_FS_EXT_ENABLE_EXTRACT(data_old);
        config->dual_channel_tdm = NDP120_DSP_CONFIG_I2SCTL_DUALCHANTDM_EXTRACT(data_old);
        config->leftchenable = NDP120_DSP_CONFIG_I2SCTL_LEFTCHENABLE_EXTRACT(data_old);
        config->rightchenable = NDP120_DSP_CONFIG_I2SCTL_RIGHTCHENABLE_EXTRACT(data_old);
        s = ndp_mcu_read(NDP120_DSP_CONFIG_FARROWCFG(config->interface), &farrowcfg);
        /* fallthru (farrowcfg is not used) */
    }

    if (config->set) {
        /* write initial i2sctl */
        if (data != data_old) {
            s = ndp_mcu_write(NDP120_DSP_CONFIG_I2SCTL(config->interface), data);
            if (s) goto done;
        }

        if (config->interface < NDP120_CHIP_CONFIG_AUDCTRL_COUNT) {
            if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUD_IN_MODE) {
                /* if aud in block is master, then configure the clock*/
                if (config->aud_in_mode == NDP120_CHIP_CONFIG_AUDCTRL_MODE_I2S_MASTER) {
                    syntiant_ndp120_config_pdm_t pdm_config = {0};
                    pdm_config.set = SYNTIANT_NDP120_CONFIG_SET_PDM_PDM_RATE |
                            SYNTIANT_NDP120_CONFIG_SET_PDM_SAMPLE_RATE |
                            SYNTIANT_NDP120_CONFIG_SET_PDM_CLK_MODE |
                            SYNTIANT_NDP120_CONFIG_SET_PDM_MODE |
                            SYNTIANT_NDP120_CONFIG_SET_PDM_CLK;
                    pdm_config.get = 0;
                    pdm_config.interface = config->interface;
                    pdm_config.pdm_rate = (2 * config->framesize *
                        config->freq) / (config->packed ? 2 : 1);
                    pdm_config.sample_rate = config->freq;
                    pdm_config.mode = SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_STEREO;
                    pdm_config.clk_mode =
                        SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_DUAL_INTERNAL;
                    pdm_config.clk = 1;
                    s = syntiant_ndp120_config_pdm_no_sync(ndp, &pdm_config);
                    if (s) {
                        goto done;
                    }
                }
            } else {
                config->aud_in_mode = NDP120_CHIP_CONFIG_AUDCTRL_MODE_I2S_SLAVE;
            }
            /* update audctrl */
            s = ndp_mcu_read(NDP120_CHIP_CONFIG_AUDCTRL(config->interface), &data);
            if (s) goto done;
            data = NDP120_CHIP_CONFIG_AUDCTRL_MODE_MASK_INSERT(data, config->aud_in_mode);
            data = NDP120_CHIP_CONFIG_AUDCTRL_IE_MASK_INSERT(data, 0x7);
            data = NDP120_CHIP_CONFIG_AUDCTRL_PCLK0_EN_MASK_INSERT(data, 0x1);
            data = NDP120_CHIP_CONFIG_AUDCTRL_PCLK1_EN_MASK_INSERT(data, 0x1);
            s = ndp_mcu_write(NDP120_CHIP_CONFIG_AUDCTRL(config->interface), data);
            if (s) goto done;

            /* pdmctl.rstb --> 1 */
            data = 0;
            data = NDP120_DSP_CONFIG_PDMCTL_RSTB_INSERT(data, 1);
            s = ndp_mcu_write(NDP120_DSP_CONFIG_PDMCTL(config->interface), data);
            if (s) goto done;

            /* enable pdmfiltstage2bypass */
            s = ndp_mcu_read(NDP120_DSP_CONFIG_PDMCFG_A(config->interface), &data);
            if (s) goto done;

            if (config->freq == 48000) {
                frphasestep = 0x6000000;
            } else if (config->freq == 32000) {
                frphasestep = 0x4000000;
            } else { /* default is 16 Khz */
                frphasestep = 0;
            }

            /* disable pdmfiltstage2bypass if using default sampling rate
               of 16000 */
            data = NDP120_DSP_CONFIG_PDMCFG_A_PDMFILTSTAGE2BYPASS_MASK_INSERT(
                   data, (uint32_t)!frphasestep);
            s = ndp_mcu_write(NDP120_DSP_CONFIG_PDMCFG_A(config->interface),
                              data);
            if (s) goto done;

            s = ndp_mcu_read(NDP120_DSP_CONFIG_FARROWCFG(config->interface), &data);
            if (s) goto done;

            data = NDP120_DSP_CONFIG_FARROWCFG_FRPHASESTEP_MASK_INSERT(data, frphasestep);
            s = ndp_mcu_write(NDP120_DSP_CONFIG_FARROWCFG(config->interface), data);
            if (s) goto done;
        }

        /* agc, pdmcfg_b: */
        if (config->interface < NDP120_CHIP_CONFIG_AUDCTRL_COUNT) {
            for (i = 0; i < NDP120_DSP_CONFIG_PDMCTL_COUNT; ++i) {
                s = ndp_mcu_read(NDP120_DSP_CONFIG_MISCCFG(
                      (uint32_t) (config->interface << 1) + (uint32_t)i), &data);
                if (s) goto done;
                /* hard coded gain settings needed in input audio paths (work
                 * around for HW issue)
                 */
                data = NDP120_DSP_CONFIG_MISCCFG_AGCSHIFTDIR_MASK_INSERT(data, 1);
                data = NDP120_DSP_CONFIG_MISCCFG_AGCSHIFTCNT_MASK_INSERT(data, 3);
                data = NDP120_DSP_CONFIG_MISCCFG_ZCGAINCHANGEENABLE_MASK_INSERT(
                    data, 0);

                data = NDP120_DSP_CONFIG_MISCCFG_AGCFINEGRAINMUL_MASK_INSERT(
                    data, (uint32_t) 1<<13);
                s = ndp_mcu_write(NDP120_DSP_CONFIG_MISCCFG(
                      (uint32_t) (config->interface << 1) + (uint32_t)i), data);
                if (s) goto done;

                /* disable dc removal mode */
                s = ndp_mcu_read(NDP120_DSP_CONFIG_PDMCFG_B(
                      (uint32_t) (config->interface << 1) + (uint32_t)i), &data);
                if (s) goto done;
                data = NDP120_DSP_CONFIG_PDMCFG_B_DCREMOVALMODE_MASK_INSERT(
                    data, NDP120_DSP_CONFIG_PDMCFG_B_DCREMOVALMODE_OFF);
                s = ndp_mcu_write(NDP120_DSP_CONFIG_PDMCFG_B(
                      (uint32_t) (config->interface << 1) + (uint32_t)i), data);
                if (s) goto done;
            }
        } else if (config->interface == NDP120_CHIP_CONFIG_AUDCTRL_COUNT) {
            for (i = 0; i < NDP120_DSP_CONFIG_PDMCTL_COUNT; ++i) {
                s = ndp_mcu_read(NDP120_DSP_CONFIG_MISCCFG(
                      (uint32_t) (config->interface << 1) + (uint32_t)i), &data);
                if (s) goto done;
                data = NDP120_DSP_CONFIG_MISCCFG_ZCGAINCHANGEENABLE_MASK_INSERT(
                  data, 0);
                s = ndp_mcu_write(NDP120_DSP_CONFIG_MISCCFG(
                      (uint32_t) (config->interface << 1) + (uint32_t)i), data);
                if (s) goto done;
            }
        } else {
            s = SYNTIANT_NDP_ERROR_CONFIG;
            goto done;
        }

        /* i2sctl.enable = 1 */
        s = ndp_mcu_read(NDP120_DSP_CONFIG_I2SCTL(config->interface), &data);
        if (s) goto done;
        data = NDP120_DSP_CONFIG_I2SCTL_ENABLE_INSERT(data, 1);
        s = ndp_mcu_write(NDP120_DSP_CONFIG_I2SCTL(config->interface), data);
        if (s) goto done;

        s = toggle_all_pdmctl_update(ndp);
        if (s) goto done;
        if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_AUD_IN_MODE) {
            if (config->aud_in_mode == NDP120_CHIP_CONFIG_AUDCTRL_MODE_I2S_MASTER) {
                s = syntiant_ndp120_reset_and_enable_i2s(ndp, config->interface);
            }
        }
    }

done:
    return s;
}

#if 0

static void clear_i2c_state(void){
    /* clear state */
    i2c_state.status  = 0;
    i2c_state.phase   = 0;
    i2c_state.num_bytes = 0;
    i2c_state.device_addr = 0;
    i2c_state.timeout_count = 0;
    i2c_state.timeout_limit = 2000000;
}
#endif

static int i2c_reset(struct syntiant_ndp_device_s *ndp) {
    int s;
    uint32_t data;
    /* Enable the interface */
    s = ndp_mcu_read(NDP120_CHIP_CONFIG_I2CCFG0, &data);
    if (s) goto done;
    /* hw_enable has to be 0;
       1 means i2c is "literally means the I2C block is
       completely under control of a HW state machine" */
    data = NDP120_CHIP_CONFIG_I2CCFG0_HW_ENABLE_MASK_INSERT(data, 0);
    data = NDP120_CHIP_CONFIG_I2CCFG0_RESET_MASK_INSERT(data, 1);
    s = ndp_mcu_write(NDP120_CHIP_CONFIG_I2CCFG0, data);
    if (s) goto done;
    data = NDP120_CHIP_CONFIG_I2CCFG0_RESET_MASK_INSERT(data, 0);
    s = ndp_mcu_write(NDP120_CHIP_CONFIG_I2CCFG0, data);
    if (s) goto done;

done:
    return s;
}

int syntiant_ndp120_config_i2c_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t main_clk_freq, cur_delay, num_stages, divider_a, divider_b, data;
    syntiant_ndp120_config_i2c_t *config = (syntiant_ndp120_config_i2c_t *)cfg;
    unsigned int last_error = MAX_ERROR, current_error;
    uint32_t actual_fscl, calc_div_a;

    DEBUG_PRINTF("->> syntiant_ndp120_config_i2c...\n");
    s = syntiant_ndp120_get_main_clk_freq_no_sync(ndp, &main_clk_freq);
    if(s) goto done;
    if (main_clk_freq == 0) {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto done;
    }

    if (config->get) {
        /* read cur freq */
        s = ndp_mcu_read(NDP120_I2C_CONFIG_CR, &data);
        if (s) goto done;
        divider_a = NDP120_I2C_CONFIG_CR_DIV_A_EXTRACT(data);

        /*divider_a = main_clk_freq / (config->clk_rate * 22 + 1);*/
        if (divider_a) {
            config->clk_rate = main_clk_freq / (divider_a * 22 + 1);
        } else {
            config->clk_rate = 0;
        }

        s = ndp_mcu_read(NDP120_CHIP_CONFIG_I2CCFG0, &data);
        if (s) goto done;
        config->enable = !!NDP120_CHIP_CONFIG_I2CCFG0_ENABLE_INTERFACE_EXTRACT(data);

        goto done;
    }

    DEBUG_PRINTF("  enable=%d\n", config->enable);
    DEBUG_PRINTF("clk_rate=%d\n", config->clk_rate);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2C_ENABLE) {
        if (config->enable) {
            /* Enable the interface */
            s = i2c_reset(ndp);
            if (s) {
                DEBUG_PRINTF(">>> i2c_reset failed s=%d\n", s);
                goto done;
            }

            s = ndp_mcu_read(NDP120_CHIP_CONFIG_I2CCFG0, &data);
            if (s) goto done;
            /* data = D(NDP120_CHIP_CONFIG_I2CCFG0); */
            data = NDP120_CHIP_CONFIG_I2CCFG0_ENABLE_INTERFACE_MASK_INSERT(data, 1);
            data = NDP120_CHIP_CONFIG_I2CCFG0_CLK_ENABLE_MASK_INSERT(data, 1);
            data = NDP120_CHIP_CONFIG_I2CCFG0_PULLUP_MODE_MASK_INSERT(data,
                NDP120_CHIP_CONFIG_I2CCFG0_PULLUP_MODE_DISABLE);
            s = ndp_mcu_write(NDP120_CHIP_CONFIG_I2CCFG0, data);
            if (s) goto done;

            s = ndp_mcu_read(NDP120_I2C_CONFIG_CR, &data);
            if (s) goto done;
            data = NDP120_I2C_CONFIG_CR_MS_MASK_INSERT(data, 1);
            data = NDP120_I2C_CONFIG_CR_NEA_MASK_INSERT(data, 1);
            data = NDP120_I2C_CONFIG_CR_ACKEN_MASK_INSERT(data, 1);
            data = NDP120_I2C_CONFIG_CR_CLRFIFO_MASK_INSERT(data, 1);
            DEBUG_PRINTF("data=%#08x\n", data);
            s = ndp_mcu_write(NDP120_I2C_CONFIG_CR, data);
            if (s) goto done;

        } else {
            /* Disable the interface */
            s = ndp_mcu_read(NDP120_CHIP_CONFIG_I2CCFG0, &data);
            if (s) goto done;
            data = NDP120_CHIP_CONFIG_I2CCFG0_ENABLE_INTERFACE_MASK_INSERT(data, 0);
            data = NDP120_CHIP_CONFIG_I2CCFG0_HW_ENABLE_MASK_INSERT(data, 0);
            data = NDP120_CHIP_CONFIG_I2CCFG0_CLK_ENABLE_MASK_INSERT(data, 0);
            s = ndp_mcu_write(NDP120_CHIP_CONFIG_I2CCFG0, data);
            if (s) goto done;
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2C_CLK_RATE) {
        DEBUG_PRINTF("main_clk_freq=%d clk_rate=%d\n", main_clk_freq, config->clk_rate);
        /*divider_a = main_clk_freq / (config->clk_rate * 22 + 1);*/
        divider_b = 0;
        divider_a = 0;
        for (calc_div_a = 0; calc_div_a < I2C_DIVA_MAX; calc_div_a++) {
            actual_fscl = main_clk_freq / (22 * (calc_div_a + 1) *
                            (divider_b + 1));
            current_error = ((actual_fscl > config->clk_rate) ?
                            (actual_fscl - config->clk_rate) :
                            (config->clk_rate - actual_fscl));
            if (last_error > current_error) {
                divider_a = calc_div_a;
                last_error = current_error;
            } else {
                break;
            }
        }

        /* Turn on the I2C Controller mode */
        /* Config I2CS */
        s = ndp_mcu_read(NDP120_I2C_CONFIG_CR, &data);
        if (s) goto done;
        data = NDP120_I2C_CONFIG_CR_DIV_A_MASK_INSERT(data, divider_a);
        data = NDP120_I2C_CONFIG_CR_DIV_B_MASK_INSERT(data, divider_b);
        DEBUG_PRINTF("data=%#08x\n", data);
        s = ndp_mcu_write(NDP120_I2C_CONFIG_CR, data);
        if (s) goto done;

        /* Set I2C Glitch Filter */
        /* cur_delay = (uint32_t)((uint32_t)1e9 / main_clk_freq / 2); */
        cur_delay = (uint32_t)1e9 / main_clk_freq;
        cur_delay >>= 1; /* divide by 2 */
        num_stages = cur_delay < I2C_GLITCH_FILTER_NANOSECONDS ?
            (I2C_GLITCH_FILTER_NANOSECONDS - 1) / cur_delay : 0;

        s = ndp_mcu_read(NDP120_CHIP_CONFIG_I2CSHADOWGFCR, &data);
        if (s) goto done;
        data = NDP120_CHIP_CONFIG_I2CSHADOWGFCR_GFILTER_DEPTH_MASK_INSERT(data, num_stages);
        s = ndp_mcu_write(NDP120_CHIP_CONFIG_I2CSHADOWGFCR, data);
        if (s) goto done;
    }

done:
    return s;
}

static unsigned int syntiant_ndp120_device_types[] = {
    0x30, 0x31, 0x32, 0x33, /* QFN48  NDP120A0 Samples */
    0x34, 0x35, 0x36, 0x37, /* QFN48  NDP120B0         */
    0x38, 0x39, 0x3A, 0x3B, /* WLBA42 NDP120B0         */
    0x3C, /* Unlocked NDP120B0            */
    0x3D, /* Serial flash NDP120B0        */
    0x3E, /* Secure boot NDP120B0         */
    0x3F, /* Secure serial flash NDP120B0 */
    0x40, 0x41, 0x42, 0x43, /* NDP200A0                */
    0x0  /* len of list */
};

static unsigned int syntiant_ndp115_device_types[] = {
    0x48,                   /* NDP115A0 */
    0x49,                   /* NDP115A0 with serial flash */
    0x4A, 0x4B,             /* NDP115A0 with secure boot */
    0x0  /* len of list */
};

int syntiant_ndp120_init(struct syntiant_ndp_device_s *ndp,
                     enum syntiant_ndp_init_mode_e init_mode)
{
    int s;
    ndp_internal_state.get_main_clk_freq = syntiant_ndp120_get_main_clk_freq_no_sync;
    ndp_internal_state.config_i2s_no_sync = syntiant_ndp120_config_i2s_no_sync;
    ndp_internal_state.config_i2c = syntiant_ndp120_config_i2c_no_sync;
    ndp_internal_state.config_clk_xtal = syntiant_ndp120_config_clk_xtal_no_sync;
    ndp_internal_state.config_clk_fll = syntiant_ndp120_config_clk_fll_no_sync;
    ndp_internal_state.config_clk_pll = syntiant_ndp120_config_clk_pll_no_sync;
    ndp_internal_state.config_clk_src = syntiant_ndp120_config_clk_src_all_no_sync;
    s = syntiant_ndp120_dev_init(ndp, init_mode);
    if (s) {
        DEBUG_PRINTF("->> syntiant_ndp120_init failes:%d\n", s);
        goto out;
    }

out:
    return s;
}

int
syntiant_ndp120_dsp_flow_setup_reset(ndp120_dsp_data_flow_setup_t *setup)
{
    return syntiant_ndp_dsp_flow_setup_reset(setup);
}

int
syntiant_ndp120_dsp_flow_setup_add_rule(ndp120_dsp_data_flow_setup_t *setup,
    const ndp120_dsp_data_flow_rule_t *rule, int src_type)
{
    return syntiant_ndp_dsp_flow_setup_add_rule(setup, rule, src_type);
}

int
syntiant_ndp120_dsp_flow_setup_del_rule(ndp120_dsp_data_flow_setup_t *setup,
    const ndp120_dsp_data_flow_rule_t *rule, int src_type)
{
    return syntiant_ndp_dsp_flow_setup_del_rule(setup, rule, src_type);
}

int
syntiant_ndp120_dsp_flow_setup_get_rules(
    struct syntiant_ndp_device_s *ndp, unsigned int flowset_id,
    ndp120_dsp_data_flow_setup_t *filtered_flow_setup)
{
    return syntiant_ndp_dsp_flow_setup_get_rules(ndp,flowset_id,
          filtered_flow_setup);
}

int
syntiant_ndp120_dsp_flow_setup_apply(struct syntiant_ndp_device_s *ndp,
                                     ndp120_dsp_data_flow_setup_t *setup)
{
    return syntiant_ndp_dsp_flow_setup_apply(ndp, setup);
}

int
syntiant_ndp120_dsp_flow_setup_get(
    struct syntiant_ndp_device_s *ndp, ndp120_dsp_data_flow_setup_t *setup)
{
    return syntiant_ndp_dsp_flow_setup_get(ndp, setup);
}

int syntiant_ndp120_set_get_input_size(struct syntiant_ndp_device_s *ndp,
    const ndp120_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *input_size, uint32_t set)
{
    return syntiant_ndp_set_get_input_size(ndp, rule, src_type,
        input_size, set);
}

int syntiant_ndp120_secure_get_dsp_flow(struct syntiant_ndp_device_s *ndp,
        ndp120_dsp_data_flow_setup_t *flow_setup)
{
    return syntiant_ndp_secure_get_dsp_flow(ndp, flow_setup);
}

int syntiant_ndp120_add_flow_input(struct syntiant_ndp_device_s *ndp,
    const ndp120_dsp_data_flow_rule_t *rule,
    ndp120_dsp_algo_mimo_params_t *input_data, uint8_t input_count)
{
    return syntiant_ndp_add_flow_input(ndp, rule, input_data, input_count);
}

int syntiant_ndp120_set_get_dnn_run_delay(struct syntiant_ndp_device_s *ndp,
    const ndp120_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *delay, uint32_t set)
{
    return syntiant_ndp_set_get_dnn_run_delay(ndp, rule, src_type, delay, set);
}

#ifdef SYNTIANT_NDP120_DEBUG
void syntiant_ndp120_dsp_flow_setup_dump(ndp120_dsp_data_flow_setup_t *setup)
{
    syntiant_ndp_dsp_flow_setup_dump(setup);
}
#else
void syntiant_ndp120_dsp_flow_setup_dump(ndp_dsp_data_flow_setup_t *setup) {
    (void)setup;
}
#endif

/* ========================= */
/* EXPORTED DRIVER FUNCTIONS */
/* ========================= */

struct syntiant_ndp_driver_s syntiant_ndp120_driver = {
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_MAJOR_VERSION,    /* major version */
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_MINOR_VERSION,    /* minor version */
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_PATCH_VERSION,    /* patch number */
    syntiant_ndp120_device_types,
    SYNTIANT_NDP_FAMILY_CORE_2,
    syntiant_ndp120_init,
    syntiant_ndp120_uninit,
    syntiant_ndp120_op_size,
    syntiant_ndp120_interrupts,
    syntiant_ndp120_poll,
    syntiant_ndp120_load,
    syntiant_ndp120_get_config,
    syntiant_ndp120_send_data,
    syntiant_ndp120_extract_data,
    syntiant_ndp120_get_match_summary,
    syntiant_ndp120_get_match_binary,
    syntiant_ndp120_get_match_strength,
    syntiant_ndp120_read_block,
    syntiant_ndp120_write_block,
    NULL
};

struct syntiant_ndp_driver_s syntiant_ndp115_driver = {
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_MAJOR_VERSION,    /* major version */
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_MINOR_VERSION,    /* minor version */
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_PATCH_VERSION,    /* patch number */
    syntiant_ndp115_device_types,
    SYNTIANT_NDP_FAMILY_CORE_2,
    syntiant_ndp120_init,
    syntiant_ndp120_uninit,
    syntiant_ndp120_op_size,
    syntiant_ndp120_interrupts,
    syntiant_ndp120_poll,
    syntiant_ndp120_load,
    syntiant_ndp120_get_config,
    syntiant_ndp120_send_data,
    syntiant_ndp120_extract_data,
    syntiant_ndp120_get_match_summary,
    syntiant_ndp120_get_match_binary,
    syntiant_ndp120_get_match_strength,
    syntiant_ndp120_read_block,
    syntiant_ndp120_write_block,
    NULL
};

