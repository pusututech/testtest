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
#include <syntiant_ilib/syntiant_ndp_ilib_version.h>
#include <syntiant-dsp-firmware/ndp120_dsp_sample.h>
#include <syntiant-dsp-firmware/ndp250_dsp_dnn.h>
#include <syntiant-dsp-firmware/ndp250_dsp_fw_structs.h>
#include <syntiant-dsp-firmware/ndp250_dsp_algo_interface.h>
#include <syntiant-dsp-firmware/ndp120_dsp_mailbox.h>
#include <syntiant_ilib/syntiant_ndp120.h>
#include <syntiant_ilib/syntiant_ndp120_mailbox.h>
#include <syntiant_ilib/syntiant_ndp200.h>
#include "syntiant_ndp_common_config.h"
#include <syntiant_ilib/syntiant_ndp250.h>
#include <syntiant_ilib/syntiant_ndp_error.h>
#include <syntiant_ilib/syntiant_ndp_config.h>
#include <syntiant-firmware/ndp250a0_regs.h>
#include <syntiant-firmware/ndp250a0_spi_regs.h>
#include <syntiant-firmware/ndp250_firmware.h>
#include <syntiant-firmware/ndp120_mb.h>
#include "syntiant_ndp_devops.h"
#include "syntiant_ndp120_config.h"
#include "syntiant_ndp250_config.h"

#define SYNTIANT_DEF_QUALITY_FACTOR 50
#define SYNTIANT_MAX_QUALITY_FACTOR 100

extern struct syntiant_ndp_dev_fn_s ndp_internal_state;

static unsigned int syntiant_ndp250_device_types[] = {
    0x4C,                   /* NDP250A0 */
    0x50,                   /* NDP250b0? */
    0x0  /* len of list */
};

#define DNN_PAYLOAD_MAX_SIZE   4
#define SC3_MEM_MASK 0xFFFFFF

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
    uint32_t mcu_chip_config_fll_refsel, mcu_chip_config_pll_refsel;
    uint32_t mcu_chip_config_extsel;

    /* mux logic */
    uint32_t extsel;
    uint32_t clksel;
    uint32_t refsel;

    *src = 0;

    s = ndp_spi_read(NDP_SPI_CTL, &spi_ctl);
    if (s) goto error;

    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL1, &mcu_chip_config_clkctl1);
    if (s) goto error;

    spi_ctl_extsel = NDP_SPI_CTL_EXTSEL_EXTRACT(spi_ctl);
    spi_ctl_intsel = NDP_SPI_CTL_INTSEL_EXTRACT(spi_ctl);

    mcu_chip_config_clksel = NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_EXTRACT(
                             mcu_chip_config_clkctl1);
    mcu_chip_config_fll_refsel = NDP_CHIP_CONFIG_CLKCTL1_FLL_REFSEL_EXTRACT(
                                 mcu_chip_config_clkctl1);
    mcu_chip_config_pll_refsel = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_EXTRACT(
                                 mcu_chip_config_clkctl1);
    mcu_chip_config_extsel = NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_EXTRACT(
                             mcu_chip_config_clkctl1);

    extsel = spi_ctl_extsel    || ((!spi_ctl_intsel) && mcu_chip_config_extsel);
    clksel = (!spi_ctl_intsel) && mcu_chip_config_clksel;
    refsel = (!spi_ctl_extsel) &&  (clksel ? mcu_chip_config_pll_refsel:
                                             mcu_chip_config_fll_refsel);

    /* FIXME we should deal with refsel */
    /* also, we need to store the xtal freq somewhere */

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

int syntiant_ndp250_get_main_clk_freq_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq) {
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t src;

    DEBUG_PRINTF("syntiant_ndp250_get_main_clk_freq_no_sync...\n");
    *freq = 0; /* "get" operation */

    s = determine_main_clk_src(ndp, &src);
    if (s) goto error;

    switch (src) {
    case SYNTIANT_NDP120_MAIN_CLK_SRC_EXT:
        s = syntiant_ndp250_get_put_ext_clk_freq_no_sync(ndp, freq);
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
error:
    return s;
}

static int
syntiant_ndp250_config_i2s_disable(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_i2s_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t i2sctl, audoutctrl;

    s = ndp_mcu_read(NDP_DSP_CONFIG_I2SCTL(config->interface), &i2sctl);
    if (s) goto out;

    /* disable i2sctl */
    i2sctl = NDP_DSP_CONFIG_I2SCTL_ENABLE_MASK_INSERT(i2sctl, 0);
    s = ndp_mcu_write(NDP_DSP_CONFIG_I2SCTL(config->interface), i2sctl);
    if (s) goto out;

    /* disable aud out ctl */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_AUDCTRLABE, &audoutctrl);
    if (s) goto out;
    audoutctrl = NDP_CHIP_CONFIG_AUDCTRLABE_OE_MASK_INSERT(audoutctrl,
            NDP_CHIP_CONFIG_AUDCTRLABE_OE_DISABLE);
    audoutctrl =  NDP_CHIP_CONFIG_AUDCTRLABE_IE_MASK_INSERT(audoutctrl,
            NDP_CHIP_CONFIG_AUDCTRLABE_IE_DISABLE);
    /* reset aud out block */
    audoutctrl = NDP_CHIP_CONFIG_AUDCTRLABE_RSTB_MASK_INSERT(audoutctrl, 0);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_AUDCTRLABE, audoutctrl);
    if (s) goto out;

out:
    return s;
}

static int
syntiant_ndp250_read_write_dnn_power_cfg_no_sync(struct syntiant_ndp_device_s
    *ndp, uint32_t *data, uint32_t size, int write)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t payload_in_openram[2] = {0};
    uint32_t adx_w = NDP120_DSP_OPEN_RAM_START;
    uint32_t adx_r = NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY);

    if (data == NULL || size != DNN_PAYLOAD_MAX_SIZE) {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        DEBUG_PRINTF("Error: Invalid args in syntiant_ndp250_read_write_dnn_power_cfg_no_sync\n");
        goto out;
    }

    if (write) {
        if (*data <= SC3_MEM_MASK) {
            payload_in_openram[0] = size;
            payload_in_openram[1] = *data;
        } else {
            s = SYNTIANT_NDP_ERROR_CONFIG;
            DEBUG_PRINTF("Error: Invalid data in syntiant_ndp250_read_write_dnn_power_cfg_no_sync\n");
            goto out;
        }
    }

    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU, adx_w,
            payload_in_openram, sizeof(payload_in_openram));
    if (s) {
        DEBUG_PRINTF("Error: Invalid write block in syntiant_ndp250_read_write_dnn_power_cfg_no_sync\n");
        goto out;
    }
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp, NDP120_DSP_MB_H2D_EXT_RW_POWER_PROFILE, NULL);
    if (s) {
        DEBUG_PRINTF("Error: Invalid mailbox req in syntiant_ndp250_read_write_dnn_power_cfg_no_sync\n");
        goto out;
    }
    if (!write) {
        s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU, adx_r,
            data, size);
        if (s) {
        DEBUG_PRINTF("Error: Invalid read block in syntiant_ndp250_read_write_dnn_power_cfg_no_sync\n");
        goto out;
        }
    }
out:
    return s;
}

int syntiant_ndp250_config_power(struct syntiant_ndp_device_s *ndp, int sleep_time)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int s0;
    uint32_t addr = ndp_get_mcu_open_ram_address(ndp);
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    addr += (uint32_t)sizeof(uint32_t);

    /* write sleep_time */
    s = syntiant_ndp120_write_block(
        ndp, SYNTIANT_NDP120_MCU, addr, &sleep_time, sizeof(sleep_time));
    if (s) goto error;
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp, NDP120_MBIN_REQ_H2M_EXT_PUT_TO_SLEEP, NULL);
    if (s) goto error;


error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;

}

int
syntiant_ndp250_config_i2s_no_sync(struct syntiant_ndp_device_s *ndp,
    void *void_config) {

    syntiant_ndp250_config_i2s_t *config =
        (syntiant_ndp250_config_i2s_t *) void_config;
    int s = SYNTIANT_NDP_ERROR_NONE;
    int i;
    uint32_t temp;
    uint32_t data, data_old;
    uint32_t dsp_fw_state_ptr;
    uint32_t tdmchnctl;

    uint32_t frphasestep = 0;
    ndp120_dsp_fw_aud2_config_t audout_config, audout_config_old;

    DEBUG_PRINTF("->> syntiant_ndp250_config_i2s_no_sync...\n");
    if (config->interface > 3) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto done;
    }
    if (!config->set && !config->get) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto done;
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_DISABLE) {
        return syntiant_ndp250_config_i2s_disable(ndp, config);
    }

    s = ndp_mcu_read(NDP_DSP_CONFIG_I2SCTL(config->interface), &data);
    if (s) goto done;

    data_old = data;

    if (config-> set) {
        /* enable = 0 */
        data = NDP_DSP_CONFIG_I2SCTL_ENABLE_MASK_INSERT(data, 0);
        s = ndp_mcu_write(NDP_DSP_CONFIG_I2SCTL(config->interface), data);
        if (s) goto done;

        /* init = 1 */
        /* init = 0 */
        for (i = 1; i >= 0; --i) {
            data = NDP_DSP_CONFIG_I2SCTL_INIT_MASK_INSERT(data, (uint32_t)i);
            s = ndp_mcu_write(NDP_DSP_CONFIG_I2SCTL(config->interface), data);
            if (s) goto done;
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_MODE) {
        switch (config->mode) {
        case SYNTIANT_NDP120_CONFIG_VALUE_I2S_MODE_STANDARD:
        /* fall-through */
        case SYNTIANT_NDP120_CONFIG_VALUE_I2S_MODE_TDM:
            data = NDP_DSP_CONFIG_I2SCTL_MODE_MASK_INSERT(data, config->mode);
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
        data = NDP_DSP_CONFIG_I2SCTL_FRAMESIZE_MASK_INSERT(data,
            config->framesize);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_SAMPLESIZE) {
        if (config->samplesize > 0x20) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }

        data = NDP_DSP_CONFIG_I2SCTL_SAMPLESIZE_MASK_INSERT(data,
            config->samplesize);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_MSB_INDEX) {
        if (config->msb_index > 0x1e) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }
        data = NDP_DSP_CONFIG_I2SCTL_MSBINDEX_MASK_INSERT(data,
            config->msb_index);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_PACKED) {
        data = NDP_DSP_CONFIG_I2SCTL_PACKED_MASK_INSERT(data,
            (uint32_t)!!config->packed);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_EDGE) {
        data = NDP_DSP_CONFIG_I2SCTL_NEGEDGEENABLE_MASK_INSERT(data,
            (uint32_t)!!config->edge);
    }

    if (config->set &
        SYNTIANT_NDP120_CONFIG_SET_I2S_DELAYED_FLOP_SENSITIVITY) {
        data = NDP_DSP_CONFIG_I2SCTL_DELAYEDFLOPSENSITIVITY_MASK_INSERT(data,
            (uint32_t)!!config->delayed_flop_sensitivity);
    }

    if (config->interface == NDP250_DSP_AUDIO_CHAN_ABE) {
        uint32_t audoutctrl, audoutctrl_old;
        uint32_t main_clk;
        uint32_t audclkoutdiv, audclkdiv, framesize, packed;

        framesize = NDP_DSP_CONFIG_I2SCTL_FRAMESIZE_EXTRACT(data);
        packed = NDP_DSP_CONFIG_I2SCTL_PACKED_EXTRACT(data);

        if (config->set &
            SYNTIANT_NDP120_CONFIG_SET_I2S_AUDIO_OUT_FS_EXT_ENABLE) {
            data = NDP_DSP_CONFIG_I2SCTL_AUDIO_OUT_FS_EXT_ENABLE_MASK_INSERT(data,
                    (uint32_t) !!config->audio_out_fs_ext_enable);
        }

        s = syntiant_ndp250_get_main_clk_freq_no_sync(ndp, &main_clk);
        if (s) goto done;

        DEBUG_PRINTF("==> using main clock of %d\n", main_clk);

        /* audoutctrl */
        s = ndp_mcu_read(NDP_CHIP_CONFIG_AUDCTRLABE, &audoutctrl);
        if (s) goto done;
        audoutctrl_old = audoutctrl;

        if (config->set & SYNTIANT_NDP250_CONFIG_SET_I2S_ABECLKOUTNEEDED) {
            audoutctrl =
            NDP_CHIP_CONFIG_AUDCTRLABE_ABECLKOUTNEEDED_MASK_INSERT(audoutctrl,
                (uint32_t) !!config->abeclkoutneeded);
        }

        temp = (4 * config->freq * framesize * (packed ? 2 : 1));
        if (temp != 0 && config->set) {
            audclkoutdiv = main_clk / temp;
            audclkdiv = audclkoutdiv / 2;

            audoutctrl = NDP_CHIP_CONFIG_AUDCTRLABE_ABECLKOUTDIV_MASK_INSERT(
                audoutctrl, audclkoutdiv);
            audoutctrl = NDP_CHIP_CONFIG_AUDCTRLABE_ABECLKDIV_MASK_INSERT(
                audoutctrl, audclkdiv);
        }

        if (config->set & SYNTIANT_NDP250_CONFIG_SET_I2S_ABE_OUT_MODE) {
            switch (config->abe_out_mode) {
                case SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_OUT_MODE_MASTER:
                    audoutctrl =
                        NDP_CHIP_CONFIG_AUDCTRLABE_OE_MASK_INSERT(audoutctrl,
                        NDP_CHIP_CONFIG_AUDCTRLABE_OE_I2S_MASTER);
                    audoutctrl =
                        NDP_CHIP_CONFIG_AUDCTRLABE_IE_MASK_INSERT(audoutctrl,
                        NDP_CHIP_CONFIG_AUDCTRLABE_IE_I2S_MASTER);
                    break;
                case SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_OUT_MODE_SLAVE:
                    audoutctrl =
                        NDP_CHIP_CONFIG_AUDCTRLABE_OE_MASK_INSERT(audoutctrl,
                        NDP_CHIP_CONFIG_AUDCTRLABE_OE_I2S_SLAVE);
                    audoutctrl =
                        NDP_CHIP_CONFIG_AUDCTRLABE_IE_MASK_INSERT(audoutctrl,
                        NDP_CHIP_CONFIG_AUDCTRLABE_IE_I2S_SLAVE);
                    break;
            }
        }

        audoutctrl =
            NDP_CHIP_CONFIG_AUDCTRLABE_RSTB_MASK_INSERT(audoutctrl, 1);

        if (config->set && audoutctrl != audoutctrl_old) {
            s = ndp_mcu_write(NDP_CHIP_CONFIG_AUDCTRLABE, audoutctrl);
            if (s) goto done;
        }
        dsp_fw_state_ptr = syntiant_ndp120_get_dsp_fw_pointer(ndp);
        if (!dsp_fw_state_ptr) {
            s = SYNTIANT_NDP_ERROR_UNINIT;
            goto done;
        }

        dsp_fw_state_ptr += (uint32_t)offsetof(ndp120_dsp_fw_state_t,
            aud2_config);
        s = ndp_mcu_read_block(dsp_fw_state_ptr, &audout_config,
            sizeof(audout_config));
        if (s) {
            goto done;
        }

        memcpy(&audout_config_old, &audout_config, sizeof(audout_config));

        if (config->set & SYNTIANT_NDP250_CONFIG_SET_I2S_ABE_SRC_TYPE) {
            audout_config.src_type = (uint8_t)config->abe_src_type;
        }

        if (config->set & SYNTIANT_NDP250_CONFIG_SET_I2S_ABE_SRC_PARAM) {
            audout_config.src_param = (uint8_t)config->abe_src_param;
        }

        if (memcmp(&audout_config, &audout_config_old, sizeof(audout_config))) {
            s = ndp_mcu_write_block(dsp_fw_state_ptr, &audout_config,
                sizeof(audout_config));
            if (s) {
                goto done;
            }
        }

        if (config->get) {
            config->abeclkoutneeded =
                NDP_CHIP_CONFIG_AUDCTRLABE_ABECLKOUTNEEDED_EXTRACT(
                audoutctrl_old);
            config->abe_out_mode =
                NDP_CHIP_CONFIG_AUDCTRLABE_OE_EXTRACT(audoutctrl_old) ==
                NDP_CHIP_CONFIG_AUDCTRLABE_OE_I2S_MASTER ?
                SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_OUT_MODE_MASTER :
                SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_OUT_MODE_SLAVE;

            config->abe_src_type = audout_config_old.src_type;
            config->abe_src_param = audout_config_old.src_param;
            config->packed = NDP_DSP_CONFIG_I2SCTL_PACKED_EXTRACT(data_old);

            audclkoutdiv =
                NDP_CHIP_CONFIG_AUDCTRLABE_ABECLKOUTDIV_EXTRACT(
                audoutctrl_old);
            config->freq = main_clk  / audclkoutdiv / 4  / 16 /
                (config->packed ? 2 : 1);
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_DUAL_CHANNEL_TDM) {
        /* Configuring ABE as TDM4 channel output interface */
        if (config->interface != NDP250_DSP_AUDIO_CHAN_ABE) {
            s = SYNTIANT_NDP_ERROR_ARG;
            goto done;
        }

        data = NDP_DSP_CONFIG_I2SCTL_DUALCHANTDM_MASK_INSERT(data,
            (uint32_t)!!config->dual_channel_tdm);
        /* T0DO fix tdm mode config */
        s = ndp_mcu_read(NDP_DSP_CONFIG_TDMCHNCTL(
            NDP_DSP_CONFIG_TDMCHNCTL_COUNT - 1), &tdmchnctl);
        if (s) goto done;
        tdmchnctl = NDP_DSP_CONFIG_TDMCHNCTL_TDMCHNLLEFTSEL_MASK_INSERT(
            tdmchnctl, 2);
        tdmchnctl = NDP_DSP_CONFIG_TDMCHNCTL_TDMCHNLRIGHTSEL_MASK_INSERT(
            tdmchnctl, 3);
        s = ndp_mcu_write(NDP_DSP_CONFIG_TDMCHNCTL(
            NDP_DSP_CONFIG_TDMCHNCTL_COUNT - 1), tdmchnctl);
        if (s) goto done;
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_LEFTCHENABLE) {
        data = NDP_DSP_CONFIG_I2SCTL_LEFTCHENABLE_MASK_INSERT(data,
            (uint32_t)!!config->leftchenable);
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2S_RIGHTCHENABLE) {
        data = NDP_DSP_CONFIG_I2SCTL_RIGHTCHENABLE_MASK_INSERT(data,
            (uint32_t)!!config->rightchenable);
    }

    if (config->get) {
        uint32_t farrowcfg;
        config->mode = NDP_DSP_CONFIG_I2SCTL_MODE_EXTRACT(data_old);
        config->framesize = NDP_DSP_CONFIG_I2SCTL_FRAMESIZE_EXTRACT(data_old);
        config->samplesize =
            NDP_DSP_CONFIG_I2SCTL_SAMPLESIZE_EXTRACT(data_old);
        config->msb_index = NDP_DSP_CONFIG_I2SCTL_MSBINDEX_EXTRACT(data_old);
        config->packed = NDP_DSP_CONFIG_I2SCTL_PACKED_EXTRACT(data_old);
        config->edge = NDP_DSP_CONFIG_I2SCTL_NEGEDGEENABLE_EXTRACT(data_old);
        config->delayed_flop_sensitivity =
            NDP_DSP_CONFIG_I2SCTL_DELAYEDFLOPSENSITIVITY_EXTRACT(data_old);
        config->audio_out_fs_ext_enable =
            NDP_DSP_CONFIG_I2SCTL_AUDIO_OUT_FS_EXT_ENABLE_EXTRACT(data_old);
        config->dual_channel_tdm =
            NDP_DSP_CONFIG_I2SCTL_DUALCHANTDM_EXTRACT(data_old);
        config->leftchenable =
            NDP_DSP_CONFIG_I2SCTL_LEFTCHENABLE_EXTRACT(data_old);
        config->rightchenable =
            NDP_DSP_CONFIG_I2SCTL_RIGHTCHENABLE_EXTRACT(data_old);
        s = ndp_mcu_read(NDP_DSP_CONFIG_FARROWCFG(config->interface),
            &farrowcfg);
        /* fallthru (farrowcfg is not used) */
    }

    if (config->set) {
        /* write initial i2sctl */
        if (data != data_old) {
            s = ndp_mcu_write(NDP_DSP_CONFIG_I2SCTL(config->interface), data);
            if (s) goto done;
        }
        if (config->interface < 3) {
            /* update audctrl */
            s = ndp_mcu_read(NDP_CHIP_CONFIG_AUDCTRL(config->interface),
                &data);
            if (s) goto done;
            data = NDP_CHIP_CONFIG_AUDCTRL_MODE_MASK_INSERT(data,
                NDP_CHIP_CONFIG_AUDCTRL_MODE_I2S_SLAVE);
            data = NDP_CHIP_CONFIG_AUDCTRL_IE_MASK_INSERT(data, 0x7);
            data = NDP_CHIP_CONFIG_AUDCTRL_PCLK0_EN_MASK_INSERT(data, 0x1);
            data = NDP_CHIP_CONFIG_AUDCTRL_PCLK1_EN_MASK_INSERT(data, 0x1);
            s = ndp_mcu_write(NDP_CHIP_CONFIG_AUDCTRL(config->interface),
                data);
            if (s) goto done;

            /* pdmctl.rstb --> 1 */
            data = 0;
            data = NDP_DSP_CONFIG_PDMCTL_RSTB_INSERT(data, 1);
            s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCTL(config->interface), data);
            if (s) {
                goto done;
            }

            /* enable pdmfiltstage2bypass */
            s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCFG_A(config->interface),
                &data);
            if (s) goto done;

            if (config->freq == 48000) {
                frphasestep = 0x6000000;
            } else if (config->freq == 32000) {
                frphasestep = 0x4000000;
            } else { /* default is 16 Khz */
                frphasestep = 0;
            }

            data = NDP_DSP_CONFIG_PDMCFG_A_PDMFILTSTAGE2BYPASS_MASK_INSERT(
                data, (uint32_t)!frphasestep);
            s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCFG_A(config->interface),
                data);
            if (s) goto done;
        }

        /* agc, pdmcfg_b: */
        for (i = 0; i <= 1; ++i) {
            s = ndp_mcu_read(NDP_DSP_CONFIG_MISCCFG(
                (uint32_t) (config->interface << 1) + (uint32_t)i), &data);
            if (s) goto done;
            data = NDP_DSP_CONFIG_MISCCFG_AGCSHIFTDIR_MASK_INSERT(data, 0);
            data = NDP_DSP_CONFIG_MISCCFG_AGCSHIFTCNT_MASK_INSERT(data, 0);

            data = NDP_DSP_CONFIG_MISCCFG_AGCFINEGRAINMUL_MASK_INSERT(data,
                (uint32_t) 1<<13);
            s = ndp_mcu_write(NDP_DSP_CONFIG_MISCCFG(
                (uint32_t) (config->interface << 1) + (uint32_t)i), data);
            if (s) goto done;

            if (config->interface < 3) {
                /* disable dc removal mode */
                s = ndp_mcu_read(NDP_DSP_CONFIG_PDMCFG_B(
                    (uint32_t) (config->interface << 1) + (uint32_t)i), &data);
                if (s) goto done;
                data = NDP_DSP_CONFIG_PDMCFG_B_DCREMOVALMODE_MASK_INSERT(
                    data, NDP_DSP_CONFIG_PDMCFG_B_DCREMOVALMODE_OFF);
                s = ndp_mcu_write(NDP_DSP_CONFIG_PDMCFG_B(
                    (uint32_t) (config->interface << 1) + (uint32_t)i), data);
                if (s) goto done;
            }
        }

        /* i2sctl.enable = 1 */
        s = ndp_mcu_read(NDP_DSP_CONFIG_I2SCTL(config->interface), &data);
        if (s) goto done;
        data = NDP_DSP_CONFIG_I2SCTL_ENABLE_INSERT(data, 1);
        s = ndp_mcu_write(NDP_DSP_CONFIG_I2SCTL(config->interface), data);
        if (s) goto done;

        s = toggle_all_pdmctl_update(ndp);
        if (s) goto done;
    }

done:
    return s;
}

int syntiant_ndp250_config_i2s(struct syntiant_ndp_device_s *ndp,
      syntiant_ndp250_config_i2s_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = ndp_internal_state.config_i2s_no_sync(ndp, config);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

static int i2c_reset(struct syntiant_ndp_device_s *ndp, uint32_t intf)
{
    int s;
    uint32_t data;
    /* Enable the interface */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_I2CCFG0(intf), &data);
    if (s) goto done;
    data = NDP_CHIP_CONFIG_I2CCFG0_HW_ENABLE_MASK_INSERT(data, 0);
    data = NDP_CHIP_CONFIG_I2CCFG0_RESET_MASK_INSERT(data, 1);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_I2CCFG0(intf), data);
    if (s) goto done;
    data = NDP_CHIP_CONFIG_I2CCFG0_RESET_MASK_INSERT(data, 0);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_I2CCFG0(intf), data);
    if (s) goto done;

done:
    return s;
}

static int syntiant_ndp250_config_i2c_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg)
{

    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t main_clk_freq, cur_delay, num_stages, divider_a, divider_b, data;
    syntiant_ndp250_config_i2c_t *config = (syntiant_ndp250_config_i2c_t *)cfg;
    uint32_t intf = config->interface, cr_reg;

    DEBUG_PRINTF("->> syntiant_ndp250_config_i2c_no_sync...\n");
    s = syntiant_ndp250_get_main_clk_freq_no_sync(ndp, &main_clk_freq);
    if(s) goto done;
    if (main_clk_freq == 0) {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto done;
    }
    /* except the address, other Macros are same for i2c0,1 in this function */
    if (intf) {
        cr_reg = NDP_I2C1_CONFIG_CR;
    } else {
        cr_reg = NDP_I2C0_CONFIG_CR;
    }

    if (config->get) {
        /* read cur freq */
        s = ndp_mcu_read(cr_reg, &data);
        if (s) goto done;
        divider_a = NDP_I2C0_CONFIG_CR_DIV_A_EXTRACT(data);

        /*divider_a = main_clk_freq / (config->clk_rate * 22 + 1);*/
        if (divider_a) {
            config->clk_rate = main_clk_freq / (divider_a * 22 + 1);
        } else {
            config->clk_rate = 0;
        }

        s = ndp_mcu_read(NDP_CHIP_CONFIG_I2CCFG0(intf), &data);
        if (s) goto done;
        config->enable =
            !!NDP_CHIP_CONFIG_I2CCFG0_ENABLE_INTERFACE_EXTRACT(data);

        goto done;
    }

    DEBUG_PRINTF("  enable=%d\n", config->enable);
    DEBUG_PRINTF("clk_rate=%d\n", config->clk_rate);

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2C_ENABLE) {
        if (config->enable) {
            /* Enable the interface */
            s = i2c_reset(ndp, intf);
            if (s) {
                DEBUG_PRINTF(">>> i2c_reset failed s=%d\n", s);
                goto done;
            }

            s = ndp_mcu_read(NDP_CHIP_CONFIG_I2CCFG0(intf), &data);
            if (s) goto done;
            data =
                NDP_CHIP_CONFIG_I2CCFG0_ENABLE_INTERFACE_MASK_INSERT(data, 1);
            data = NDP_CHIP_CONFIG_I2CCFG0_CLK_ENABLE_MASK_INSERT(data, 1);
            data = NDP_CHIP_CONFIG_I2CCFG0_PULLUP_MODE_MASK_INSERT(data,
                NDP_CHIP_CONFIG_I2CCFG0_PULLUP_MODE_DISABLE);
            s = ndp_mcu_write(NDP_CHIP_CONFIG_I2CCFG0(intf), data);
            if (s) goto done;

            s = ndp_mcu_read(cr_reg, &data);
            if (s) goto done;
            data = NDP_I2C0_CONFIG_CR_MS_MASK_INSERT(data, 1);
            data = NDP_I2C0_CONFIG_CR_NEA_MASK_INSERT(data, 1);
            data = NDP_I2C0_CONFIG_CR_ACKEN_MASK_INSERT(data, 1);
            data = NDP_I2C0_CONFIG_CR_CLRFIFO_MASK_INSERT(data, 1);
            DEBUG_PRINTF("data=%#08x\n", data);
            s = ndp_mcu_write(cr_reg, data);
            if (s) goto done;

        } else {
            /* Disable the interface */
            s = ndp_mcu_read(NDP_CHIP_CONFIG_I2CCFG0(intf), &data);
            if (s) goto done;
            data =
                NDP_CHIP_CONFIG_I2CCFG0_ENABLE_INTERFACE_MASK_INSERT(data, 0);
            data = NDP_CHIP_CONFIG_I2CCFG0_HW_ENABLE_MASK_INSERT(data, 0);
            data = NDP_CHIP_CONFIG_I2CCFG0_CLK_ENABLE_MASK_INSERT(data, 0);
            s = ndp_mcu_write(NDP_CHIP_CONFIG_I2CCFG0(intf), data);
            if (s) goto done;
        }
    }

    if (config->set & SYNTIANT_NDP120_CONFIG_SET_I2C_CLK_RATE) {
        DEBUG_PRINTF("main_clk_freq=%d clk_rate=%d\n", main_clk_freq,
            config->clk_rate);
        /*divider_a = main_clk_freq / (config->clk_rate * 22 + 1);*/
        divider_a = int_ceil(main_clk_freq, config->clk_rate * 22 + 1);
        divider_b = 0;

        /* Turn on the I2C Controller mode */
        /* Config I2CS */
        s = ndp_mcu_read(cr_reg, &data);
        if (s) goto done;
        data = NDP_I2C0_CONFIG_CR_DIV_A_MASK_INSERT(data, divider_a);
        data = NDP_I2C0_CONFIG_CR_DIV_B_MASK_INSERT(data, divider_b);
        DEBUG_PRINTF("data=%#08x\n", data);
        s = ndp_mcu_write(cr_reg, data);
        if (s) goto done;

        /* Set I2C Glitch Filter */
        /* cur_delay = (uint32_t)((uint32_t)1e9 / main_clk_freq / 2); */
        cur_delay = (uint32_t)1e9 / main_clk_freq;
        cur_delay >>= 1; /* divide by 2 */
        num_stages = cur_delay < I2C_GLITCH_FILTER_NANOSECONDS  ?
            (I2C_GLITCH_FILTER_NANOSECONDS - 1) / cur_delay : 0;

        s = ndp_mcu_read(NDP_CHIP_CONFIG_I2CSHADOWGFCR(intf), &data);
        if (s) goto done;
        data = NDP_CHIP_CONFIG_I2CSHADOWGFCR_GFILTER_DEPTH_MASK_INSERT(data,
            num_stages);
        s = ndp_mcu_write(NDP_CHIP_CONFIG_I2CSHADOWGFCR(intf), data);
        if (s) goto done;
    }
done:
    return s;
}

int syntiant_ndp250_config_i2c(struct syntiant_ndp_device_s *ndp,
      syntiant_ndp250_config_i2c_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = ndp_internal_state.config_i2c(ndp, config);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp250_img_extract(struct syntiant_ndp_device_s *ndp,
    ndp250_dsp_image_annotation_t *image_ann, uint8_t *jpeg_data)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t size = image_ann->image_size;
    uint32_t addr = image_ann->image_frame_addr;

    if (!size || !addr) {
        s = SYNTIANT_NDP_ERROR_CONFIG;
        goto error;
    }
    size = (uint32_t)((size + 3) / sizeof(uint32_t) * sizeof(uint32_t));

    s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU, addr, jpeg_data,
        size);
    if (s) {
        goto error;
    }

error:
    return s;
}

static int syntiant_ndp250_config_clk_xtal_no_sync(struct syntiant_ndp_device_s *ndp,
                                  syntiant_ndp120_config_clk_xtal_t *config) {
    int s = SYNTIANT_NDP_ERROR_NONE;

    (void) ndp;
    (void) config;
    return s;
}

static int syntiant_ndp250_config_clk_fll_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp120_config_clk_fll_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    (void) ndp;
    (void) config;
    return s;
}

static int syntiant_ndp250_config_dvp_no_sync(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_dvp_t *config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t adx_w = NDP120_DSP_OPEN_RAM_START;
    uint32_t adx_r = NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY);

    if (!config) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }
    if (!config->set && !config->get) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }

    if (!config->q_factor) {
        DEBUG_PRINTF("Quality factor %d is out of range. setting it to"
                     "default q_factor = %d value\n", config->q_factor,
                      SYNTIANT_DEF_QUALITY_FACTOR);
        config->q_factor = SYNTIANT_DEF_QUALITY_FACTOR;
    } else if (config->q_factor > SYNTIANT_MAX_QUALITY_FACTOR) {
        DEBUG_PRINTF("Quality factor %d is out of max range. setting it to"
                     "maximum q_factor = %d value\n", config->q_factor,
                     SYNTIANT_MAX_QUALITY_FACTOR);
        config->q_factor = SYNTIANT_MAX_QUALITY_FACTOR;
    }

    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU, adx_w,
        config, sizeof(*config));
    if (s) {
        goto out;
    }

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP250_DSP_MB_H2D_EXT_CONFIG_DVP, NULL);
    if (s) {
        DEBUG_PRINTF("Error in mailbox no sync while config dvp\n");
        goto out;
    }

    if (config->get) {
        s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU, adx_r,
            &config->vert_size, sizeof(*config) -
            offsetof(syntiant_ndp250_config_dvp_t, vert_size));
    }

out:
    return s;
}

int syntiant_ndp250_config_dvp(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_dvp_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = syntiant_ndp250_config_dvp_no_sync(ndp, config);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp250_config_clk_pll(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_clk_pll_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = ndp_internal_state.config_clk_pll(ndp, (void*) config);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int syntiant_ndp250_config_clk_misc(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_clk_misc_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;

    s = syntiant_ndp250_config_clk_misc_no_sync(ndp, config);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp250_config_clk_src(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_clk_src_t *config)
{
    int s0, s = SYNTIANT_NDP_ERROR_NONE;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) return s;
    s = ndp_internal_state.config_clk_src(ndp, (void*) config);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;

    return s;
}

#ifdef NDP250A0_RC_TRIM_ENABLED
/*
    Note: This code is not intended for use in production environments, as
    parameters like RC_trim are not required to be computed in such scenarios.
*/
static int
syntiant_ndp250_config_rctrim_ovrd(struct syntiant_ndp_device_s *ndp,
    uint32_t rctrim_ovrd_val)
{
    int s;
    uint32_t u32;

    /* config_rcosc */
    /* write chip_config.oscctl=rctrim_ovrd_en=1,rctrim_ovrd_val=40 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_OSCCTL, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_OSCCTL_RCTRIM_OVRD_EN_MASK_INSERT(u32, 1);
    u32 = NDP_CHIP_CONFIG_OSCCTL_RCTRIM_OVRD_VAL_MASK_INSERT(u32, rctrim_ovrd_val);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_OSCCTL, &u32, sizeof(u32));
    if (s) goto error;

error:
    return s;
}

static int
syntiant_ndp250_select_rc_as_pllrefclk(struct syntiant_ndp_device_s *ndp)
{
    int s;
    uint32_t u32;

    /* select_pllrefclk */
    /* write chip_config.clkctl1=pll_refsel=xtal_rc_in,pll_rc_xtal_sel=rc */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_CLKCTL1, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_MASK_INSERT(u32,
        NDP_CHIP_CONFIG_CLKCTL1_PLL_REFSEL_XTAL_RC_IN);
    u32 = NDP_CHIP_CONFIG_CLKCTL1_PLL_RC_XTAL_SEL_MASK_INSERT(u32,
        NDP_CHIP_CONFIG_CLKCTL1_PLL_RC_XTAL_SEL_RC);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_CLKCTL1, &u32, sizeof(u32));
    if (s) goto error;

error:
    return s;
}

static int
syntiant_ndp250_program_pll_frequency(struct syntiant_ndp_device_s *ndp,
    uint32_t input_ref_freq, uint32_t output_freq)
{
    int s, count = 500;
    uint32_t u32;

    uint32_t freq_mult_factor = output_freq / input_ref_freq;
    uint32_t loop_div_ratio, loop_bw;
    uint32_t frac_inc_value, frac_max_value = 256;

    if (freq_mult_factor < (2 << 13)) {
        loop_div_ratio = freq_mult_factor;
    } else {
        loop_div_ratio = ((2 << 13) - 1);
    }
    loop_bw = loop_div_ratio / 2;
    frac_inc_value = ((output_freq / input_ref_freq) - freq_mult_factor) *
        frac_max_value;

    /* power_down_pll */
    /* write chip_config.pllctl1=pwrdn=1 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_PLLCTL1_PWRDN_MASK_INSERT(u32, 1);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* disable_bypass_pll */
    /* write chip_config.pllctl1=bypass=0 */
    u32 = NDP_CHIP_CONFIG_PLLCTL1_BYPASS_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* disable_test_pll */
    /* write chip_config.pllctl1=test=0 */
    u32 = NDP_CHIP_CONFIG_PLLCTL1_TEST_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* disable_fast_lock_pll */
    /* write chip_config.pllctl1=fasten=0 */
    u32 = NDP_CHIP_CONFIG_PLLCTL1_FASTEN_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* disable_saturation_pll */
    /* write chip_config.pllctl1=ensat=0 */
    u32 = NDP_CHIP_CONFIG_PLLCTL1_ENSAT_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* config_pll */
    /* write chip_config.pllctl0=clkr=0 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_PLLCTL0, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_PLLCTL0_CLKR_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL0, &u32, sizeof(u32));
    if (s) goto error;

    /* write chip_config.pllctl0=clkf=loop_div_ratio-1 */
    u32 = NDP_CHIP_CONFIG_PLLCTL0_CLKF_MASK_INSERT(u32, loop_div_ratio - 1);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL0, &u32, sizeof(u32));
    if (s) goto error;

    /* write chip_config.pllctl0=clkod=0 */
    u32 = NDP_CHIP_CONFIG_PLLCTL0_CLKOD_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL0, &u32, sizeof(u32));
    if (s) goto error;

    /* write chip_config.pllctl1=bwadj=loop_bw-1 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_PLLCTL1_BWADJ_MASK_INSERT(u32, loop_bw - 1);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* write chip_config.pllctl2=frac_max=256,frac_inc=180 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_PLLCTL2, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_PLLCTL2_FRAC_MAX_MASK_INSERT(u32, frac_max_value);
    u32 = NDP_CHIP_CONFIG_PLLCTL2_FRAC_INC_MASK_INSERT(u32, frac_inc_value);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL2, &u32, sizeof(u32));
    if (s) goto error;

    /* write chip_config.pllctl1=frac_mode_en=1 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_PLLCTL1_FRAC_MODE_EN_MASK_INSERT(u32, 1);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* power_up_pll */
    /* write chip_config.pllctl1=pwrdn=0 */
    u32 = NDP_CHIP_CONFIG_PLLCTL1_PWRDN_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    /* reset_pll */
    /* write chip_config.clkctl0=pllrstb=0 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_CLKCTL0, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_CLKCTL0_PLLRSTB_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    if (ndp->iif.udelay) {
        ndp->iif.udelay(1000);
    }

    u32 = NDP_CHIP_CONFIG_CLKCTL0_PLLRSTB_MASK_INSERT(u32, 1);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_PLLCTL1, &u32, sizeof(u32));
    if (s) goto error;

    while (count) {
        s = ndp_mcu_read_block(NDP_CHIP_CONFIG_PLLSTS0, &u32, sizeof(u32));
        if (s) goto error;

        if (NDP_CHIP_CONFIG_PLLSTS0_PLL_LOCK_EXTRACT(u32)) {
            DEBUG_PRINTF("SUCCESS! PLL is locked\n");
            break;
        }

        if (ndp->iif.udelay) {
            /* 5 us delay */
            ndp->iif.udelay(5);
        }
        count--;
    }

    if (!count) {
        DEBUG_PRINTF("FAILURE!!! PLL is out of lock/luck \n");
        s = SYNTIANT_NDP_ERROR_FAIL;
        goto error;
    }

error:
    return s;
}

static int
syntiant_ndp250_set_pll_clk(struct syntiant_ndp_device_s *ndp)
{
    int s;
    uint32_t u32;

    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_CLKCTL1, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_MASK_INSERT(u32, NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_PLL);
    u32 = NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_MASK_INSERT(u32, NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_INT);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_CLKCTL1, &u32, sizeof(u32));
    if (s) goto error;

error:
    return s;
}

static int
syntiant_ndp250_measure_freq_with_mcu_timer(struct syntiant_ndp_device_s *ndp,
    uint32_t *freq_configured)
{
    int s;
    uint32_t u32;

    /* turn on clock */
    /* write fllctl0=enable_osc=1,enable=0,enabletracking=0 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_CLKCTL2, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_CLKCTL2_TIMERCLKENABLE_MASK_INSERT(u32, 1);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_CLKCTL2, &u32, sizeof(u32));
    if (s) goto error;

    /* set control register */
    u32 = 0x80;
    /* turn on 32-bit counter */
    u32 += 0x2;
    s = ndp_mcu_write_block(NDP_DUALTIMER0 + 0x8, &u32, sizeof(u32));
    if (s) goto error;

    /* start_timer */
    u32 = 0xffffffff;
    s = ndp_mcu_write_block(NDP_DUALTIMER0, &u32, sizeof(u32));
    if (s) goto error;

    if (ndp->iif.udelay) {
         /* sleep for 1 sec */
        ndp->iif.udelay(1000000);
    }

    s = ndp_mcu_read_block(NDP_DUALTIMER0 + 0x4, &u32, sizeof(u32));
    if (s) goto error;

    *freq_configured = 0xffffffff - u32;

error:
    return s;
}

static int
syntiant_ndp250_set_internal_clk(struct syntiant_ndp_device_s *ndp)
{
    int s;
    uint32_t u32;

    /* set_internal_clk */
    /* write fllctl0=enable_osc=1,enable=0,enabletracking=0 */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_FLLCTL0, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_FLLCTL0_ENABLE_OSC_MASK_INSERT(u32, 1);
    u32 = NDP_CHIP_CONFIG_FLLCTL0_ENABLE_MASK_INSERT(u32, 0);
    u32 = NDP_CHIP_CONFIG_FLLCTL0_ENABLETRACKING_MASK_INSERT(u32, 0);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_FLLCTL0, &u32, sizeof(u32));
    if (s) goto error;

    /* write clkctl1=clksel=fll,extsel=int */
    s = ndp_mcu_read_block(NDP_CHIP_CONFIG_CLKCTL1, &u32, sizeof(u32));
    if (s) goto error;

    u32 = NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_MASK_INSERT(u32, NDP_CHIP_CONFIG_CLKCTL1_CLKSEL_FLL);
    u32 = NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_MASK_INSERT(u32, NDP_CHIP_CONFIG_CLKCTL1_EXTSEL_INT);
    s = ndp_mcu_write_block(NDP_CHIP_CONFIG_CLKCTL1, &u32, sizeof(u32));
    if (s) goto error;

error:
    return s;
}

int
syntiant_ndp250_trim_rc_clock(struct syntiant_ndp_device_s *ndp)
{
    int s;
    uint32_t input_freq = NDP250_WATCHDOG_CLK_FREQUENCY;
    uint32_t output_freq = 40000000;

    uint32_t rctrim_ovrd_val = 32, ovrd_val_configured;
    uint32_t measured_freq;
    uint32_t prev_freq_low = 0, prev_ovrd_val_low = 0;
    uint32_t prev_freq_high = 0, prev_ovrd_val_high = 0;
    uint32_t exp_freq_cross = 0;

    DEBUG_PRINTF("->> syntiant_ndp250_trim_rc_clock...\n");

    s = syntiant_ndp250_select_rc_as_pllrefclk(ndp);
    if (s) goto error;

    /* config 40 MHz clock using rc as pllrefclk */
    s = syntiant_ndp250_program_pll_frequency(ndp, input_freq, output_freq);
    if (s) goto error;

    s = syntiant_ndp250_set_pll_clk(ndp);
    if (s) goto error;

    while (1) {
        DEBUG_PRINTF("configuring rctrim_ovrd_val = %d\n", rctrim_ovrd_val);
        ovrd_val_configured = rctrim_ovrd_val;

        s = syntiant_ndp250_config_rctrim_ovrd(ndp, rctrim_ovrd_val);
        if (s) goto error;

        s = syntiant_ndp250_measure_freq_with_mcu_timer(ndp, &measured_freq);
        if (s) goto error;

        DEBUG_PRINTF("measured_freq = %d\n", measured_freq);

        if (exp_freq_cross) {
            break;
        }

        if (measured_freq < output_freq) {
            prev_freq_low = measured_freq;
            prev_ovrd_val_low = rctrim_ovrd_val;
            rctrim_ovrd_val++;
        } else {
            prev_freq_high = measured_freq;
            prev_ovrd_val_high = rctrim_ovrd_val;
            rctrim_ovrd_val--;
        }

        /* got both low and high frequencies */
        if (prev_freq_low && prev_freq_high) {
            if ((output_freq - prev_freq_low) < (prev_freq_high - output_freq)) {
                rctrim_ovrd_val = prev_ovrd_val_low;
            } else {
                rctrim_ovrd_val = prev_ovrd_val_high;
            }
            if (ovrd_val_configured == rctrim_ovrd_val) {
                /* expected value already configured */
                break;
            }
            exp_freq_cross = 1;
        }
    }

    s = syntiant_ndp250_set_internal_clk(ndp);
    if (s) goto error;

error:
    return s;
}
#endif /* NDP250A0_RC_TRIM_ENABLED */


static int syntiant_ndp250_init(struct syntiant_ndp_device_s *ndp,
                     enum syntiant_ndp_init_mode_e init_mode) {
    uint32_t data;
    int s = syntiant_ndp120_dev_init(ndp, init_mode);
    if (s) {
        DEBUG_PRINTF("->> syntiant_ndp250_init failed:%d\n", s);
        goto out;
    }
    ndp_internal_state.get_main_clk_freq =
        syntiant_ndp250_get_main_clk_freq_no_sync;
    ndp_internal_state.config_i2s_no_sync = syntiant_ndp250_config_i2s_no_sync;
    ndp_internal_state.config_i2c = syntiant_ndp250_config_i2c_no_sync;
    ndp_internal_state.config_clk_xtal = syntiant_ndp250_config_clk_xtal_no_sync;
    ndp_internal_state.config_clk_fll = syntiant_ndp250_config_clk_fll_no_sync;
    ndp_internal_state.config_clk_pll = syntiant_ndp250_config_clk_pll_no_sync;
    ndp_internal_state.config_clk_src = syntiant_ndp250_config_clk_src_all_no_sync;

    if (init_mode == SYNTIANT_NDP_INIT_MODE_RESET ||
        init_mode == SYNTIANT_NDP_INIT_MODE_RESET_ENFORCE_COMPATIBILITY) {

        s = ndp_mcu_read(SCRATCH_VALID_ADX, &data);
        if (s) {
            DEBUG_PRINTF("syntiant_ndp250_init failed:%d\n", s);
            goto out;
        }

        if (data != 0) {
            DEBUG_PRINTF("syntiant_ndp250_init: valid=0x%x\n", data);

            /* Try to clear valid bits in Scratch again */
            s = syntiant_ndp120_scratch_set_valid(ndp, 0);
            if (s) {
                DEBUG_PRINTF("syntiant_ndp250_init: failed "
                             "to clear scratch valid bits:%d\n", s);
                goto out;
            }
            s = ndp_mcu_read(SCRATCH_VALID_ADX, &data);
            if (s) {
                DEBUG_PRINTF("syntiant_ndp250_init failed:%d\n", s);
                goto out;
            }

            if (data != 0) {
                DEBUG_PRINTF("syntiant_ndp250_init: failed again to clear valid="
                             "0x%x\n\n", data);
                goto out;
            }
        }
    }

out:
    return s;
}

static int syntiant_ndp250_config_setup(struct syntiant_ndp_device_s *ndp,
                syntiant_ndp250_config_dvp_t *vid_config,
                syntiant_ndp120_config_sensor_t *sensor_config, int input_type) {

    int s = SYNTIANT_NDP_ERROR_NONE;

    /* configure image params first */
    s = syntiant_ndp250_config_dvp(ndp, vid_config);
    if (s) {
        goto out;
    }

    if (input_type == 0) {
        s = syntiant_ndp_config_sensor(ndp, sensor_config);
        if (s) {
            goto out;
        }
    }

    /* DSPrestart */
    s = syntiant_ndp120_do_mailbox_req(ndp, NDP120_DSP_MB_H2D_RESTART, NULL);
    if (s) {
        ERROR_PRINTF("error in sending DSPrestart: %d\n", s);
        goto out;
    }

    if (input_type == 0) {
        /* Enabling continous mode */
        s = syntiant_ndp120_enable_disable_sensor(ndp, sensor_config->sensor_id[0], 1);
        if (s) {
            ERROR_PRINTF("error in syntiant_ndp120_enable_disable_sensor: %d\n", s);
        }
    }

out:
    return s;
}

int
syntiant_ndp250_config_watch_setup(struct syntiant_ndp_device_s *ndp, int input_type,
                syntiant_ndp250_config_dvp_t *vid_config,
                syntiant_ndp120_config_sensor_t *sensor_config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    s = syntiant_ndp250_config_setup(ndp, vid_config, sensor_config, input_type);

    if (s) {
        ERROR_PRINTF("error in syntiant_ndp250_config_setup: %d\n", s);
    }

    return s;
}

int
syntiant_ndp250_config_record_setup(struct syntiant_ndp_device_s *ndp,
                syntiant_ndp250_config_dvp_t *vid_config,
                syntiant_ndp120_config_sensor_t *sensor_config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    s = syntiant_ndp250_config_setup(ndp, vid_config, sensor_config, 0);

    if (s) {
        ERROR_PRINTF("error in syntiant_ndp250_config_setup: %d\n", s);
    }

    return s;
}

int
syntiant_ndp250_config_watch_record_setup(struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_dvp_t *vid_config,
    syntiant_ndp120_config_sensor_t *sensor_config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp120_config_misc_t ndp250_config;

    s = syntiant_ndp250_config_setup(ndp, vid_config, sensor_config, 0);

    if (s) {
        ERROR_PRINTF("error in syntiant_ndp250_config_setup: %d\n", s);
        goto out;
    }
    /* enabling match-per-frame */
    memset(&ndp250_config, 0, sizeof(ndp250_config));
    ndp250_config.set = SYNTIANT_NDP120_CONFIG_SET_MISC_MATCH_PER_FRAME_ON;
    ndp250_config.match_per_frame_on = 1;
    s = syntiant_ndp120_config_misc(ndp, &ndp250_config);
    if (s) {
        ERROR_PRINTF("error in syntiant_ndp120_config_misc: %d\n", s);
    }

out:
    return s;
}

static int syntiant_ndp250_edit_isa_interrupt(
    struct syntiant_ndp_device_s *ndp, uint32_t isa_base, uint8_t interrupt_value)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t isa_data[SYNTIANT_NDP250_DNN_ISA_WIDTH / sizeof(uint32_t)] = {0};
    uint8_t prev_interrupt;

    DEBUG_PRINTF("=+> isa_base=%#x\n", isa_base);
    s = ndp_mcu_read_block(isa_base, isa_data, SYNTIANT_NDP250_DNN_ISA_WIDTH);
    if (s) goto out;

    prev_interrupt =
        (isa_data[0] & SYNTIANT_NDP250_DNN_ISA_INTERUPT_MASK) >>
        SYNTIANT_NDP250_DNN_ISA_INTERUPT_SHIFT;
    if (prev_interrupt == interrupt_value) goto out;

    isa_data[0] =
        (isa_data[0] & (uint32_t)~SYNTIANT_NDP250_DNN_ISA_INTERUPT_MASK) |
        ((uint32_t)interrupt_value << SYNTIANT_NDP250_DNN_ISA_INTERUPT_SHIFT);
    s = ndp_mcu_write_block(isa_base, isa_data, SYNTIANT_NDP250_DNN_ISA_WIDTH);
    if (s) goto out;
out:
    return s;
}

int
syntiant_ndp250_config_isa_interrupt(struct syntiant_ndp_device_s *ndp,
    uint8_t network, uint8_t subgraph, uint8_t layer, uint8_t interrupt_value)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t isa_base = SYNTIANT_NDP250_DNN_ISA_BASE;
    unsigned n, i, j;
    struct ndp120_dsp_dnn_metadata_s metaslab[NDP250_DNN_MAX_NUM_NETWORKS] = {0};
    uint32_t addr = syntiant_ndp120_get_dsp_fw_pointer(ndp);

    addr += (uint32_t)offsetof(ndp120_dsp_fw_base_t, metaslab);
    s = ndp_mcu_read_block(addr, &metaslab, sizeof(metaslab));
    if (s) goto out;

    DEBUG_PRINTF("=+> network=%u subgraph=%u layer=%u\n", network, subgraph, layer);
    for (n = 0; n < ARRAY_LEN(metaslab); n++) {
        ndp120_dnn_metadata_t header = {0};

        addr = metaslab[n].addr;
        s = ndp_mcu_read_block(addr, &header,
            offsetof(ndp120_dnn_metadata_t, nn_metadata));
        if (s) goto out;

        addr += (uint32_t)offsetof(ndp120_dnn_metadata_t, nn_metadata);
        for (i = 0; i < header.subgraph_cnt; i++) {
            ndp120_dnn_network_metadata_t metadata = {0};

            /* read subgraph i */
            s = ndp_mcu_read_block(addr, &metadata, sizeof(metadata));
            if (s) goto out;

            addr += (uint32_t) (sizeof(metadata) + metadata.num_layers +
                metadata.num_inputs + metadata.num_outputs);
            addr = (addr + 3U) & ~3U;
            if (metadata.is_cached) {
                addr += (uint32_t)sizeof(ndp120_dnn_layer_cache_inst_t);
            }
            for (j = 0; j < metadata.num_layers; j++) {
                if (network == header.nn_id && subgraph == i && layer == j) {
                    syntiant_ndp250_edit_isa_interrupt(ndp, isa_base, interrupt_value);
                    goto out;
                }
                isa_base += SYNTIANT_NDP250_DNN_ISA_WIDTH;
            }
        }
    }
    DEBUG_PRINTF("=+> does not exist\n");
out:
    return s;
}

uint8_t
syntiant_ndp250_get_cv_posterior_status(struct syntiant_ndp_device_s *ndp)
{
    return ndp->d.ndp250.dsp_posterior_enabled;
}

int
syntiant_ndp250_posterior_info_extract(struct syntiant_ndp_device_s *ndp,
    void *posterior_info, uint32_t buffer_size)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    struct syntiant_ndp250_device_s *ndp250 = &ndp->d.ndp250;
    uint32_t network_id = ndp250->base.last_network_id;
    uint32_t addr = ndp250->dsp_posterior_info_addr[network_id];
    ndp250_dsp_cv_posterior_data_t *posterior_data =
        (ndp250_dsp_cv_posterior_data_t *)posterior_info;
    uint32_t total_read_size = 0, read_size;

    if (buffer_size < sizeof(*posterior_data)) {
        s = SYNTIANT_NDP_ERROR_NOMEM;
        goto error;
    }

    s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU, addr,
        posterior_data, sizeof(*posterior_data));
    if (s) {
        goto error;
    }

    total_read_size += sizeof(*posterior_data);
    read_size = (uint32_t) posterior_data->num_objects *
        posterior_data->object_size;
    if (buffer_size < read_size + total_read_size) {
        s = SYNTIANT_NDP_ERROR_NOMEM;
        goto error;
    }

    addr += total_read_size;
    posterior_info = (uint8_t *) posterior_info + total_read_size;
    s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU, addr,
        posterior_info, read_size);
    if (s) {
        goto error;
    }

error:
    return s;
}

int syntiant_ndp250_clock_cfg_flashboot(struct syntiant_ndp_device_s *ndp,
    const struct syntiant_ndp120_secure_clk_config_data *cfg)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int s0 = 0;
    uint32_t addr = NDP_MCU_OPEN_RAM_BGN;
    uint32_t cmd[] = {SYNTIANT_NDP120_MAIN_CLK_CONFIG, sizeof(*cfg)};

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in sync of syntiant_ndp250_clock_cfg_flashboot\n");
        return s;
    }

    /* save core clk */
    ndp->d.ndp120.core_clock_freq = cfg->core_freq;

    /* write cmd */
    s = ndp_mcu_write_block(addr, cmd, sizeof(cmd));
    if (s) goto error;
    addr += (uint32_t) sizeof(cmd);
    /* write payload */
    s = ndp_mcu_write_block(addr, cfg, sizeof(*cfg));
    if (s) goto error;

    /* alerts DSP to start/stop execution */
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            SYNTIANT_NDP120_MB_MCU_FLASHBOOOT_CMD, NULL);
    if (s) goto error;

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

static int
syntiant_ndp250_config_watchdog_no_sync(struct syntiant_ndp_device_s *ndp,
    uint32_t duration_msec, char *file_name)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t addr = ndp_get_mcu_open_ram_address(ndp) + (uint32_t) sizeof(uint32_t);

    DEBUG_PRINTF("->> syntiant_ndp250_config_watchdog_no_sync...\n");

    if (file_name) {
        /* save memory dump file name */
        memcpy(&ndp->d.ndp120.mcu_memory_dump_file_name, file_name,
            sizeof(ndp->d.ndp120.mcu_memory_dump_file_name));
    }

    /* write size */
    s = ndp_mcu_write_block(addr, &duration_msec, sizeof(uint32_t));
    if (s) goto out;

    /* send command */
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP_MBIN_REQUEST_CONFIG_WATCHDOG, NULL);

out:
    return s;
}

int
syntiant_ndp250_config_watchdog(struct syntiant_ndp_device_s *ndp,
    uint32_t duration_msec, char *file_name)
{
    int s, s0;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) goto error;

    s = syntiant_ndp250_config_watchdog_no_sync(ndp, duration_msec, file_name);

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

static int
syntiant_ndp250_uart_init_no_sync(struct syntiant_ndp_device_s *ndp,
    uint32_t baudrate)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t gpiosel, gpioie, altset, clkctl2, bauddiv, ctrl,
	     clkdiv, clk_freq = 0;

    /* gpiosel */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_GPIOSEL, &gpiosel);
    if (s) goto out;

    gpiosel = NDP_CHIP_CONFIG_GPIOSEL_SEL_MASK_INSERT(gpiosel, 6);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_GPIOSEL, gpiosel);
    if (s) goto out;

    /* gpioie */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_GPIOIE, &gpioie);
    if (s) goto out;

    gpioie = NDP_CHIP_CONFIG_GPIOIE_IE_MASK_INSERT(gpioie, 2);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_GPIOIE, gpioie);
    if (s) goto out;

    /* altset */
    s = ndp_mcu_read(NDP_GPIO_ALTSET, &altset);
    if (s) goto out;

    altset = NDP_GPIO_ALTSET_VAL_MASK_INSERT(altset, 4);
    s = ndp_mcu_write(NDP_GPIO_ALTSET, altset);
    if (s) goto out;

    /* clkctl2 */
    s = ndp_mcu_read(NDP_CHIP_CONFIG_CLKCTL2, &clkctl2);
    if (s) goto out;

    clkctl2 = NDP_CHIP_CONFIG_CLKCTL2_UARTCLKENABLE_MASK_INSERT(clkctl2, 1);
    clkctl2 = NDP_CHIP_CONFIG_CLKCTL2_RX_UART_SEL_MASK_INSERT(clkctl2, 1);
    s = ndp_mcu_write(NDP_CHIP_CONFIG_CLKCTL2, clkctl2);
    if (s) goto out;

    s = syntiant_ndp120_get_put_ext_clk_freq_no_sync(ndp, &clk_freq);
    if (s) goto out;

    /* bauddiv */
    clkdiv = (uint32_t)((clk_freq / baudrate) + 0.5);

    s = ndp_mcu_read(NDP_UART0_BAUDDIV, &bauddiv);
    if (s) goto out;

    bauddiv = NDP_UART0_BAUDDIV_DIVIDER_MASK_INSERT(bauddiv, clkdiv);
    s = ndp_mcu_write(NDP_UART0_BAUDDIV, bauddiv);
    if (s) goto out;

    /* ctrl */
    s = ndp_mcu_read(NDP_UART0_CTRL, &ctrl);
    if (s) goto out;

    ctrl = NDP_UART0_CTRL_TX_ENABLE_MASK_INSERT(ctrl, 1);
    ctrl = NDP_UART0_CTRL_RX_ENABLE_MASK_INSERT(ctrl, 1);
    ctrl = NDP_UART0_CTRL_TX_INT_ENABLE_MASK_INSERT(ctrl, 0);
    ctrl = NDP_UART0_CTRL_RX_INT_ENABLE_MASK_INSERT(ctrl, 1);
    ctrl = NDP_UART0_CTRL_TEST_MODE_MASK_INSERT(ctrl, 0);

    s = ndp_mcu_write(NDP_UART0_CTRL, ctrl);
    if (s) goto out;

out:
    return s;
}

int
syntiant_ndp250_uart_init(struct syntiant_ndp_device_s *ndp,
    uint32_t baudrate)
{
    int s, s0;

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) goto error;

    s = syntiant_ndp250_uart_init_no_sync(ndp, baudrate);

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp250_initiate_mcu_memory_dump(struct syntiant_ndp_device_s *ndp,
    char *buffer_ptr, size_t buffer_size)
{
    int s;
    uint32_t read_addr = NDP250_MCU_MEMORY_DUMP_START_ADDRESS;
    uint32_t total_read_bytes = NDP250_MCU_MEMORY_DUMP_SIZE;

    if (buffer_size < total_read_bytes) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto error;
    }

    s = ndp_mcu_read_block(read_addr, buffer_ptr, total_read_bytes);
    if (s) goto error;

error:
    return s;
}

int syntiant_ndp250_secure_clock_cfg(struct syntiant_ndp_device_s *ndp,
    const struct syntiant_ndp120_secure_clk_config_data *cfg)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    int s0 = 0;

    uint32_t addr = NDP_MCU_OPEN_RAM_BGN;
    uint32_t cmd[] = {SYNTIANT_NDP120_SEC_MAIN_CLK_CONFIG, sizeof(*cfg)};

    struct syntiant_ndp120_device_s *ndp120 = &ndp->d.ndp120;
    int secure_boot = ndp120->secure_boot_required || ndp120->chip_is_locked;

    if (!secure_boot) {
        return SYNTIANT_NDP_ERROR_UNSUP;
    }

    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in sync of syntiant_ndp250_secure_clock_cfg\n");
        return s;
    }

    /* save core clk */
    ndp->d.ndp120.core_clock_freq = cfg->core_freq;

    /* write secure cmd */
    s = ndp_mcu_write_block(addr, cmd, sizeof(cmd));
    if (s) goto error;
    addr += (uint32_t) sizeof(cmd);
    /* write payload */
    s = ndp_mcu_write_block(addr, cfg, sizeof(*cfg));
    if (s) goto error;

    /* alerts DSP to start/stop execution */
    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            SYNTIANT_NDP120_MB_MCU_SECURE_CMD, NULL);
    if (s) {
        goto error;
    }

error:
    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
    return s;
}

int
syntiant_ndp250_pkg_parse_dnn_pwr_config(syntiant_pkg_parser_state_t *pstate)
{
    unsigned int byte_read = 0;

    if (pstate->mode == PACKAGE_MODE_VALUE_START) {
        /* sanity checks on the TLV */
    }

    memset(&pstate->data.core3_dnn_params_cfg, 0,
            sizeof(pstate->data.core3_dnn_params_cfg));

    byte_read = syntiant_pkg_read_chunk_data(pstate,(uint8_t*)
         &pstate->data.core3_dnn_params_cfg, *(uint32_t *) pstate->length, 0, 1, 1);

    pstate->partially_read_length += byte_read;

    return syntiant_ndp120_pkg_boiler_plate(pstate);
}

int
syntiant_ndp250_pkg_parse_read_dsp_fe_config_v1(
    syntiant_pkg_parser_state_t *pstate) {
    int s = SYNTIANT_PACKAGE_ERROR_NONE;
    syntiant_dsp_fe_config_v1_data_t *config = &pstate->data.dsp_fe_config_v1;
    unsigned bytes_wanted;

    config->parser.parsed = config->parser.parsing;

    if (pstate->mode == PACKAGE_MODE_VALUE_START) {
        memset(config, 0, sizeof(*config));
        config->parser.parsing = ALGO_PARSE_HEADER;
        config->parser.parsed = 0;

    } else if (config->parser.parsing == ALGO_PARSE_HEADER) {
        bytes_wanted = offsetof(syntiant_dsp_fe_config_v1_data_t, parser);
        if (pstate->expected_bytes == 0) {
            pstate->expected_bytes = bytes_wanted;
        }
        pstate->partially_read_length += syntiant_pkg_read_chunk_data(pstate,
            (uint8_t *)&config->signature, bytes_wanted, 0, 1, 1);
        if (pstate->expected_bytes == 0) {
            if (config->num_filter_banks >= NUM_FILTER_BANKS_COUNT_MAX) {
                DEBUG_PKG_PARSE_PRINTF("ERROR (EXCEEDS max filter banks)\n");
                s = SYNTIANT_PACKAGE_INCREMENTALLY_PARSING_ERROR;
                goto error;
            }
        }
    } else {
        DEBUG_PKG_PARSE_PRINTF("ERROR (unknown parsing %u)\n",
            config->parser.parsing);
        s =  SYNTIANT_PACKAGE_INCREMENTALLY_PARSING_ERROR;
        goto error;
    }

    pstate->value_mode = (pstate->expected_bytes == 0)
        ? PACKAGE_MODE_VALID_PARTIAL_VALUE : PACKAGE_MODE_NO_PARTIAL_VALUE;
    pstate->mode
        = (pstate->partially_read_length < *(uint32_t *)pstate->length)
            ? PACKAGE_MODE_VALUE_CONT : PACKAGE_MODE_TAG_START;

error:
    return s;
}

int
syntiant_ndp250_pkg_parse_dnn_power_config_v1(struct syntiant_ndp_device_s *ndp)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_pkg_parser_state_t *pstate = &ndp->pstate;

    if (pstate->mode == PACKAGE_MODE_VALUE_START) {
        /* nothing */
    } else if (pstate->value_mode == PACKAGE_MODE_VALID_PARTIAL_VALUE) {
        s = syntiant_ndp250_read_write_dnn_power_cfg_no_sync(ndp,
            (uint32_t *) &pstate->data.core3_dnn_params_cfg,
                sizeof(pstate->data.core3_dnn_params_cfg), 1);
        if (s) goto error;
    }

    /* post-read actions */
    if (pstate->partially_read_length == *(uint32_t *)pstate->length) {
    }

error:
    return s;
}

int
syntiant_ndp250_pkg_parse_read_obj_decoder_ph_params_v2(
    syntiant_pkg_parser_state_t *pstate)
{
    unsigned int byte_read;

    if (pstate->mode == PACKAGE_MODE_VALUE_START) {
        /* sanity checks on the TLV */
    }

    memset(&pstate->data.obj_decoder_params_v2, 0,
        sizeof(pstate->data.obj_decoder_params_v2));
    byte_read = syntiant_pkg_read_chunk_data(pstate,
        (uint8_t*) &pstate->data.obj_decoder_params_v2,
        *(uint32_t *) pstate->length, 0, 1, 1);
    pstate->partially_read_length += byte_read;

    return syntiant_ndp120_pkg_boiler_plate(pstate);
}

int
syntiant_ndp250_pkg_parse_obj_decoder_ph_params_v2(
    struct syntiant_ndp_device_s *ndp)
{
    int s = NDP_MB_ERROR_NONE;
    syntiant_pkg_parser_state_t *pstate = &ndp->pstate;
    ndp250_dsp_cv_decoder_params_t converted;

    if (pstate->mode == PACKAGE_MODE_VALUE_START) {
        /* pre-read actions */
        if (sizeof(converted) !=
            sizeof(syntiant_object_decoder_ph_params_v2_t)) {
            s = NDP_MB_ERROR_PACKAGE_FORMAT;
            goto error;
        }
    } else if (pstate->value_mode == PACKAGE_MODE_VALID_PARTIAL_VALUE) {
        converted = *(ndp250_dsp_cv_decoder_params_t*)
            &pstate->data.obj_decoder_params_v2;
        s = syntiant_ndp120_write_block(ndp, 1, NDP120_DSP_OPEN_RAM_START,
            &converted, sizeof(converted));
        if (s) goto error;

        s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
            NDP250_DSP_MB_H2D_EXT_SET_DSP_CV_POSTERIOR, NULL);
        if (s) {
            DEBUG_PRINTF("Error %d while setting dsp posterior\n", s);
            goto error;
        }
        ndp->d.ndp250.dsp_posterior_enabled = 1;
    }

error:
    return s;
}

int
syntiant_ndp250_pkg_parse_dsp_fe_config_v1(struct syntiant_ndp_device_s *ndp) {
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_pkg_parser_state_t *pstate = &ndp->pstate;
    syntiant_dsp_fe_config_v1_data_t *ptr = &pstate->data.dsp_fe_config_v1;
    static syntiant_ndp250_pkg_algo_config_t area;

    if (pstate->mode == PACKAGE_MODE_VALUE_START) {
        memset(&area, 0, sizeof(area));
        goto done;
    } else if (pstate->expected_bytes != 0) {
        goto done;
    }

    switch (ptr->parser.parsed) {
        case ALGO_PARSE_HEADER:
            area.param.signature = ptr->signature;
            area.param.frame_step_samples = ptr->frame_step_samples;
            area.param.power_offset = ptr->power_offset;
            area.param.preemphasis_expoonent = ptr->preemphasis_expoonent;
            area.param.num_filter_banks = ptr->num_filter_banks;
            area.param.algo_config_index = (int8_t) ptr->index;
            area.param.secondary_validation =
                (uint8_t) ptr->secondary_validation;
            area.param.sampling_rate = (uint8_t) ptr->sampling_rate;
            area.param.pcm_width = (uint8_t) ptr->pcm_width;
            s = syntiant_ndp120_alloc_algo_config_area_no_sync(ndp,
                (uint8_t)ptr->index, NDP120_DSP_ALGO_CONFIG_DEFAULT_SIZE);
            if (s) {
                if (s == SYNTIANT_NDP_WARN_CONFIG_EXISTS) {
                    DEBUG_PKG_PARSE_PRINTF("Attempted to \
                        create an algo config area that exists\n");
                }
                goto done;
            }
            s = syntiant_ndp120_read_write_algo_config_no_sync(
                ndp,
                ptr->index,
                offsetof(syntiant_ndp250_pkg_algo_config_t, param),
                &area.param,
                sizeof(area.param),
                0);
            if (s) goto done;
            break;
    }

    if (pstate->partially_read_length == *(uint32_t *)pstate->length) {
    }

done:
    return s;
}

int syntiant_sc3_dsp_flow_setup_add_rule(ndp250_dsp_data_flow_setup_t *setup,
    const ndp250_dsp_data_flow_rule_t *rule, int src)
{
    return syntiant_ndp_dsp_flow_setup_add_rule(setup, rule, src);
}

int syntiant_sc3_dsp_flow_setup_reset(ndp250_dsp_data_flow_setup_t *setup)
{
    return syntiant_ndp_dsp_flow_setup_reset(setup);
}

int syntiant_sc3_dsp_flow_setup_del_rule(ndp250_dsp_data_flow_setup_t *setup,
    const ndp250_dsp_data_flow_rule_t *rule, int src)
{
    return syntiant_ndp_dsp_flow_setup_del_rule(setup, rule, src);
}

int syntiant_sc3_dsp_flow_setup_get_rules(struct syntiant_ndp_device_s *ndp,
    unsigned int flowset_id, ndp250_dsp_data_flow_setup_t *filtered_flow_setup)
{
    return syntiant_ndp_dsp_flow_setup_get_rules(ndp, flowset_id,
        filtered_flow_setup);
}

int syntiant_sc3_dsp_flow_setup_apply(struct syntiant_ndp_device_s *ndp,
    ndp250_dsp_data_flow_setup_t *setup)
{
    return syntiant_ndp_dsp_flow_setup_apply(ndp, setup);
}

 int syntiant_sc3_dsp_flow_setup_get(struct syntiant_ndp_device_s *ndp,
     ndp250_dsp_data_flow_setup_t *setup)
{
    return syntiant_ndp_dsp_flow_setup_get(ndp, setup);
}

void syntiant_sc3_dsp_flow_setup_dump(ndp250_dsp_data_flow_setup_t *setup)
{
    syntiant_ndp_dsp_flow_setup_dump(setup);
}

int syntiant_sc3_secure_get_dsp_flow(struct syntiant_ndp_device_s *ndp,
    ndp250_dsp_data_flow_setup_t *flow_setup)
{
    return syntiant_ndp_secure_get_dsp_flow(ndp, flow_setup);
}

int syntiant_sc3_set_get_input_size(struct syntiant_ndp_device_s *ndp,
    const ndp250_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *input_size, uint32_t set)
{
    return syntiant_ndp_set_get_input_size(ndp, rule, src_type, input_size,
        set);
}

int syntiant_sc3_set_get_dnn_run_delay(struct syntiant_ndp_device_s *ndp,
    const ndp250_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *delay, uint32_t set)
{
    return syntiant_ndp_set_get_dnn_run_delay(ndp, rule, src_type, delay, set);
}

int syntiant_sc3_add_flow_input(struct syntiant_ndp_device_s *ndp,
    const ndp250_dsp_data_flow_rule_t *rule,
    ndp120_dsp_algo_mimo_params_t *input_data, uint8_t input_count)
{
    return syntiant_ndp_add_flow_input(ndp, rule, input_data, input_count);
}

static int
syntiant_sc3_send_algo_data_no_sync(struct syntiant_ndp_device_s *ndp,
    uint32_t address, uint8_t function_id, int8_t algo_config_id,
    const uint8_t *send_buffer, uint16_t send_data_size,
    uint8_t *response_data, uint16_t *response_data_size)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    ndp_dsp_algo_function_message_t req_msg = {0};
    ndp_dsp_algo_function_response_t resp_msg = {0};

    if (!send_buffer || !address || !response_data || !send_data_size ||
        !response_data_size || !*response_data_size ||
        algo_config_id >= NDP120_DSP_ALGO_CONFIG_MAX_COUNT) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }

    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
        address, send_buffer, send_data_size);
    if (s) {
        DEBUG_PRINTF("Error in write block while sending algo data\n");
        goto out;
    }

    req_msg.function_id = function_id;
    req_msg.algo_config_id = algo_config_id;
    req_msg.size = send_data_size;
    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
        NDP120_DSP_OPEN_RAM_START, &req_msg, sizeof(req_msg));
    if (s) {
        DEBUG_PRINTF("Error in write block while sending algo data\n");
        goto out;
    }

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP250_DSP_MB_H2D_EXT_MESSAGE_ALGO, NULL);
    if (s) {
        DEBUG_PRINTF("Error in mailbox no sync while sending algo data\n");
        goto out;
    }

    s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU,
        NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY), &resp_msg, sizeof(resp_msg));
    if (s) {
        DEBUG_PRINTF("Error in read block while sending algo data\n");
    }

    if (resp_msg.error_code) {
        DEBUG_PRINTF("Error from DSP algo: %d\n", resp_msg.error_code);
        s = SYNTIANT_NDP_ERROR_DSP_ALGO;
        *response_data = resp_msg.error_code;
        goto out;
    }

    if (*response_data_size < resp_msg.size) {
        DEBUG_PRINTF("Insufficient response buffer size, existing : %d,"
            "required %d\n", *response_data_size, resp_msg.size);
        s = SYNTIANT_NDP_ERROR_NOMEM;
        goto out;
    }

    if (!resp_msg.buffer_address) {
        s = SYNTIANT_NDP_ERROR_UNSUP;
        goto out;
    }

    s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU,
        resp_msg.buffer_address, response_data, resp_msg.size);
    if (s) {
        DEBUG_PRINTF("Error in read block while sending algo data\n");
    }
    *response_data_size = resp_msg.size;

out:
    return s;
}

int
syntiant_sc3_send_algo_data(struct syntiant_ndp_device_s *ndp,
    uint32_t address, uint8_t function_id, int8_t algo_config_id,
    const uint8_t *send_buffer, uint16_t send_data_size,
    uint8_t *response_data, uint16_t *response_data_size)
{
    int s0, s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in while sending algo data\n");
        goto out;
    }

    s = syntiant_sc3_send_algo_data_no_sync(ndp, address, function_id,
        algo_config_id, send_buffer, send_data_size, response_data,
        response_data_size);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
out:
    return s;
}

static int
syntiant_sc3_get_algo_buffer_address_no_sync(
    struct syntiant_ndp_device_s *ndp, uint8_t function_id,
    int8_t algo_config_id, uint32_t *send_buffer_address,
    uint16_t *send_buffer_size)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    ndp_dsp_algo_function_message_t req_msg = {0};
    ndp_dsp_algo_function_response_t resp_msg = {0};

    if (!send_buffer_address || !send_buffer_size ||
        algo_config_id >= NDP120_DSP_ALGO_CONFIG_MAX_COUNT) {
        s = SYNTIANT_NDP_ERROR_ARG;
        goto out;
    }

    req_msg.function_id = function_id;
    req_msg.algo_config_id = algo_config_id;
    req_msg.size = 0; /* size as 0 gets the buffer starting addresses */
    s = syntiant_ndp120_write_block(ndp, SYNTIANT_NDP120_MCU,
        NDP120_DSP_OPEN_RAM_START, &req_msg, sizeof(req_msg));
    if (s) {
        DEBUG_PRINTF("Error in write block while getting algo buffer addr\n");
        goto out;
    }

    s = syntiant_ndp120_do_mailbox_req_no_sync(ndp,
        NDP250_DSP_MB_H2D_EXT_MESSAGE_ALGO, NULL);
    if (s) {
        DEBUG_PRINTF("Error in mailbox while getting algo buffer addr\n");
        goto out;
    }

    s = syntiant_ndp120_read_block(ndp, SYNTIANT_NDP120_MCU,
        NDP_OPEN_RAM_RESULTS(NDP_DSP_MEMORY), &resp_msg, sizeof(resp_msg));
    if (s) {
        DEBUG_PRINTF("Error read block while getting algo buffer addr\n");
    }

    if (resp_msg.error_code) {
        DEBUG_PRINTF("Error from DSP algo: %d\n", resp_msg.error_code);
        s = SYNTIANT_NDP_ERROR_DSP_ALGO;
        *send_buffer_address = 0;
        *send_buffer_size = 0;
        goto out;
    }
    *send_buffer_address = resp_msg.buffer_address;
    *send_buffer_size = resp_msg.size;
out:
    return s;
}

int
syntiant_sc3_get_algo_buffer_address(
    struct syntiant_ndp_device_s *ndp, uint8_t function_id,
    int8_t algo_config_id, uint32_t *send_buffer_address,
    uint16_t *send_buffer_size)
{
    int s0, s;
    s = (ndp->iif.sync)(ndp->iif.d);
    if (s) {
        DEBUG_PRINTF("Error in sync while getting algo buffer addr\n");
        goto out;
    }

    s = syntiant_sc3_get_algo_buffer_address_no_sync(ndp, function_id,
        algo_config_id, send_buffer_address, send_buffer_size);

    s0 = (ndp->iif.unsync)(ndp->iif.d);
    s = s ? s : s0;
out:
    return s;
}

/* ========================= */
/* EXPORTED DRIVER FUNCTIONS */
/* ========================= */

struct syntiant_ndp_driver_s syntiant_ndp250_driver = {
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_MAJOR_VERSION,    /* major version */
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_MINOR_VERSION,    /* minor version */
    SYNTIANT_NDP_ILIB_SYNTIANT_CORE_2_PATCH_VERSION,    /* patch number */
    syntiant_ndp250_device_types,
    SYNTIANT_NDP_FAMILY_CORE_3,
    syntiant_ndp250_init,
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

