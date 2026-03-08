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
#include <syntiant_ilib/syntiant_ndp200.h>
#include <syntiant_ilib/syntiant_ndp_error.h>
#include <syntiant-dsp-firmware/ndp120_dsp_flow.h>
#include <syntiant_ilib/syntiant_ndp_ilib_version.h>
#include <syntiant_ilib/syntiant_ndp_config.h>
#include "syntiant_ndp120_config.h"
#include "syntiant_ndp_common_config.h"

int
syntiant_ndp200_flow_setup(struct syntiant_ndp_device_s *ndp,
                     syntiant_ndp120_flow_setup_t *flow_setup)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    switch (flow_setup->action) {
        case SYNTIANT_NDP120_FLOW_SETUP_RESET:
            s = syntiant_ndp120_dsp_flow_setup_reset(&flow_setup->flow_setup);
            break;
        case SYNTIANT_NDP120_FLOW_SETUP_ADD_RULE:
            s = syntiant_ndp120_dsp_flow_setup_add_rule(&flow_setup->flow_setup,
                &flow_setup->rule,(int)flow_setup->src_type);
            break;
        case SYNTIANT_NDP120_FLOW_SETUP_DEL_RULE:
            s = syntiant_ndp120_dsp_flow_setup_del_rule(&flow_setup->flow_setup,
                &flow_setup->rule,(int)flow_setup->src_type);
            break;
        case SYNTIANT_NDP120_FLOW_SETUP_APPLY:
            s = syntiant_ndp120_dsp_flow_setup_apply(ndp,
                &flow_setup->flow_setup);
            break;
        case SYNTIANT_NDP120_FLOW_RULE_GET:
            s = syntiant_ndp120_dsp_flow_setup_get(ndp,
                &flow_setup->flow_setup);
            break;
    }

    if (s) {
      ERROR_PRINTF("Error in syntiant_ndp200_flow_setup : %d\n",s);
    }

    return s;
}

int
syntiant_ndp200_do_flow_src_host(struct syntiant_ndp_device_s *ndp,
                 syntiant_ndp120_flow_setup_t *flow_setup,
                 uint8_t src_type, uint8_t src_param,
                 int8_t algo_index, uint8_t dst_param)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    flow_setup->src_type = src_type;
    flow_setup->rule.set_id    = 0;
    flow_setup->rule.src_param = src_param;
    flow_setup->rule.dst_param = dst_param;
    flow_setup->rule.dst_type  = NDP120_DSP_DATA_FLOW_DST_TYPE_HOST_EXTRACT;
    flow_setup->rule.algo_config_index = algo_index;

    flow_setup->action = SYNTIANT_NDP120_FLOW_SETUP_ADD_RULE;
    s = syntiant_ndp200_flow_setup(ndp, flow_setup);
    if (s) {
        ERROR_PRINTF("%s: %d: ret %d\n", "syntiant_ndp200_do_flow_src_host", __LINE__, s);
        goto out;
    }
out:
    return s;
}

int
syntiant_ndp200_do_flow_nn_mcu(struct syntiant_ndp_device_s *ndp,
    syntiant_ndp120_flow_setup_t *flow_setup, uint8_t nn_num)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    flow_setup->src_type = NDP120_DSP_DATA_FLOW_SRC_TYPE_NN;
    flow_setup->rule.set_id    = 0;
    flow_setup->rule.src_param = nn_num; /* nn 0 */
    flow_setup->rule.dst_param = 0;
    flow_setup->rule.dst_type  = NDP120_DSP_DATA_FLOW_DST_TYPE_MCU;
    flow_setup->rule.algo_config_index = -1;

    flow_setup->action = SYNTIANT_NDP120_FLOW_SETUP_ADD_RULE;
    s = syntiant_ndp200_flow_setup(ndp, flow_setup);
    if (s) {
        ERROR_PRINTF("%s: %d: nn %d -> mcu, ret %d\n",
               "syntiant_ndp200_do_flow_nn_mcu", __LINE__, nn_num, s);
        goto out;
    }
out:
    return s;
}

int
syntiant_ndp200_do_flow_image_nn(struct syntiant_ndp_device_s *ndp,
               syntiant_ndp120_flow_setup_t *flow_setup,
               uint8_t src_param)
{
    int s = SYNTIANT_NDP_ERROR_NONE;

    /* add rule: PCM16/sensor<param>:nn0 */
    if (src_param == SYNTIANT_NDP_INPUT_SOURCE_CONFIG_SPI) {
        flow_setup->src_type = NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO;
    } else {
        flow_setup->src_type = NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR;
    }
    flow_setup->rule.set_id    = 0;
    flow_setup->rule.src_param = src_param;
    flow_setup->rule.dst_param = 0;
    flow_setup->rule.dst_type  = NDP120_DSP_DATA_FLOW_DST_TYPE_NN;
    flow_setup->rule.algo_config_index = -1;

    flow_setup->action = SYNTIANT_NDP120_FLOW_SETUP_ADD_RULE;
    s = syntiant_ndp200_flow_setup(ndp, flow_setup);
    if (s) {
        goto out;
    }
out:
    return s;
}

#ifndef NDP250
int
syntiant_ndp200_config_watch_setup(struct syntiant_ndp_device_s *ndp, int input_type,
    uint8_t intf_addr, ndp200_dsp_fw_image_sensor_config_t *img_sensor_config,
    syntiant_ndp120_config_sensor_t *sensor_config)
{
    int s;
    syntiant_ndp120_flow_setup_t driver_flow_setup;
    /************************************************/
    /* configure the input mechanism and flow rules */
    /************************************************/
    driver_flow_setup.action = SYNTIANT_NDP120_FLOW_SETUP_RESET;
    s = syntiant_ndp200_flow_setup(ndp, &driver_flow_setup);
    if (s) {
        goto out;
    }
    if (input_type == 0) { /* Image sensor sends the data */
        /* add rule: image_sensor:nn0 */
        s = syntiant_ndp200_do_flow_image_nn(ndp, &driver_flow_setup,
            NDP_FW_SENSOR_ID_PAG7920_1);
        if (s) {
            goto out;
        }

        /* add rule: nn0:mcu */
        s = syntiant_ndp200_do_flow_nn_mcu(ndp, &driver_flow_setup, 0);
        if (s) {
            goto out;
        }
    }
    else if (input_type == 1) { /* Data comes through SPI from a PNG file */
        /* add rule: spi:nn0 */
        s = syntiant_ndp200_do_flow_image_nn(ndp, &driver_flow_setup,
                SYNTIANT_NDP_INPUT_SOURCE_CONFIG_SPI);
        if (s) {
            goto out;
        }

        /* add rule: nn0:mcu */
        s = syntiant_ndp200_do_flow_nn_mcu(ndp, &driver_flow_setup, 0);
        if (s) {
            goto out;
        }
    }

    /* configure image params first */
    s = syntiant_ndp_dsp_get_put_capture_args(ndp, img_sensor_config, 1);
    if (s != SYNTIANT_NDP_ERROR_NONE) {
        goto out;
    }

    /* save rules in DSP memory */
    driver_flow_setup.action = SYNTIANT_NDP120_FLOW_SETUP_APPLY;
    s = syntiant_ndp200_flow_setup(ndp, &driver_flow_setup);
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
        s = syntiant_ndp200_enable_continous_mode(ndp, intf_addr);
        if (s) {
            ERROR_PRINTF("error in enable_continuous_mode: %d\n", s);
        }
    }
    out:
      return s;
}

int
syntiant_ndp200_config_record_setup(struct syntiant_ndp_device_s *ndp,
    uint8_t intf_addr, ndp200_dsp_fw_image_sensor_config_t *img_sensor_config,
    syntiant_ndp120_config_sensor_t *sensor_config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    /* config dsp flow by clearing existing flow and setting up new flow */
    /* clear existing flow rules */
    uint32_t src_type;
    ndp120_dsp_data_flow_rule_t rule = {0};
    ndp120_dsp_data_flow_setup_t flow_setup;
    s = syntiant_ndp120_dsp_flow_setup_reset(&flow_setup);
    if (s) {
        goto out;
    }
    /* add rule: sensor11:host_ext_sensor */
    src_type = NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR;
    rule.set_id    = 0;
    rule.algo_config_index = -1;
    rule.src_param = NDP_FW_SENSOR_ID_PAG7920_1;
    rule.dst_param = NDP120_DSP_DATA_FLOW_DST_SUBTYPE_SENSOR;
    rule.dst_type  = NDP120_DSP_DATA_FLOW_DST_TYPE_HOST_EXTRACT;
    s = syntiant_ndp120_dsp_flow_setup_add_rule(&flow_setup, &rule,(int)src_type);
    if (s) {
        goto out;
    }

    s = syntiant_ndp_dsp_get_put_capture_args(ndp, img_sensor_config, 1);
    if (s) {
        goto out;
    }

    /* save rules in DSP memory */
    s = syntiant_ndp120_dsp_flow_setup_apply(ndp, &flow_setup);
    if (s) {
        goto out;
    }

    s = syntiant_ndp_config_sensor(ndp, sensor_config);
    if (s) {
        goto out;
    }

    /* restart DSP to reset buffers */
    s = syntiant_ndp120_do_mailbox_req(ndp, NDP120_DSP_MB_H2D_RESTART, NULL);
    if (s) {
        goto out;
    }

    s = syntiant_ndp200_enable_continous_mode(ndp, intf_addr);
    if (s) {
        ERROR_PRINTF("error in enable_continuous_mode: %d\n", s);
    }

out:
    return s;
}

int
syntiant_ndp200_config_watch_record_setup(struct syntiant_ndp_device_s *ndp,
    uint8_t intf_addr,  ndp200_dsp_fw_image_sensor_config_t *img_sensor_config,
    syntiant_ndp120_config_sensor_t *sensor_config)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    syntiant_ndp120_flow_setup_t driver_flow_setup;

    /************************************************/
    /* configure the input mechanism and flow rules */
    /************************************************/
    driver_flow_setup.action = SYNTIANT_NDP120_FLOW_SETUP_RESET;
    s = syntiant_ndp200_flow_setup(ndp, &driver_flow_setup);
    if (s) {
        goto out;
    }
    /* add rule: image_sensor:nn0 */
    s = syntiant_ndp200_do_flow_image_nn(ndp, &driver_flow_setup,
            NDP_FW_SENSOR_ID_PAG7920_1);
    if (s) {
        goto out;
    }
    /* add rule: nn0:mcu */
    s = syntiant_ndp200_do_flow_nn_mcu(ndp, &driver_flow_setup, 0);
    if (s) {
        goto out;
    }
    /* add rule: image_sensor:host_ext_image */
    s = syntiant_ndp200_do_flow_src_host(ndp, &driver_flow_setup,
        NDP120_DSP_DATA_FLOW_SRC_TYPE_SENSOR,
        NDP_FW_SENSOR_ID_PAG7920_1, -1,
        NDP120_DSP_DATA_FLOW_DST_SUBTYPE_SENSOR);
    if (s) {
        goto out;
    }

    s = syntiant_ndp_dsp_get_put_capture_args(ndp, img_sensor_config, 1);
    if (s) {
        goto out;
    }

    /* save rules in DSP memory */
    driver_flow_setup.action = SYNTIANT_NDP120_FLOW_SETUP_APPLY;
    s = syntiant_ndp200_flow_setup(ndp, &driver_flow_setup);
    if (s) {
        goto out;
    }

    s = syntiant_ndp_config_sensor(ndp, sensor_config);
    if (s) {
        goto out;
    }

    /* DSPrestart */
    s = syntiant_ndp120_do_mailbox_req(ndp, NDP120_DSP_MB_H2D_RESTART, NULL);
    if (s) {
        ERROR_PRINTF("error in sending DSPrestart: %d\n", s);
        goto out;
    }

    s = syntiant_ndp200_enable_continous_mode(ndp, intf_addr);
    if (s) {
        ERROR_PRINTF("error in enable_continuous_mode: %d\n", s);
        goto out;
    }

    /* enable DSP to send watermark interrupt to Host for data extraction
       ready notification */
    s = syntiant_ndp120_config_notify_on_sample_ready(ndp, 1);
    if (s) {
        goto out;
    }
out:
    return s;
}

int
syntiant_ndp200_enable_continous_mode(struct syntiant_ndp_device_s *ndp, uint8_t dev_addr)
{
    int s;
    /* Enable continuos mode in image senor */
    uint8_t out[2];
    out[0] = 0xEF;
    out[1] = 0x00;

    s = syntiant_serial_transfer(ndp, SYNTIANT_NDP_SERIAL_INTERFACE_I2C,
        dev_addr, out, 2, NULL, 0, 0);
    if (s) {
        DEBUG_PRINTF("serial transfer failed\n");
        goto out;
    }
    out[0] = 0x31;
    out[1] = 0x00;
    s = syntiant_serial_transfer(ndp, SYNTIANT_NDP_SERIAL_INTERFACE_I2C,
        dev_addr, out, 2, NULL, 0, 0);
    if (s) {
        DEBUG_PRINTF("serial transfer failed\n");
        goto out;
    }
    out[0] = 0x30;
    out[1] = 0x01;
    s = syntiant_serial_transfer(ndp, SYNTIANT_NDP_SERIAL_INTERFACE_I2C,
        dev_addr, out, 2, NULL, 0, 0);
    if (s) {
        DEBUG_PRINTF("serial transfer failed\n");
        goto out;
    }
out:
    return s;
}

int
syntiant_ndp200_disable_continous_mode(struct syntiant_ndp_device_s *ndp,
    uint8_t intf_addr)
{
    int s;
    /* Disable continuos mode in image senor */
    uint8_t out[2];
    out[0] = 0xEF;
    out[1] = 0x00;
    s = syntiant_serial_transfer(ndp, SYNTIANT_NDP_SERIAL_INTERFACE_I2C,
        intf_addr, out, 2, NULL, 0, 0);
    if (s) {
        DEBUG_PRINTF("serial transfer failed\n");
        goto out;
    }
    out[0] = 0x30;
    out[1] = 0x00;
    s = syntiant_serial_transfer(ndp, SYNTIANT_NDP_SERIAL_INTERFACE_I2C,
        intf_addr, out, 2, NULL, 0, 0);
    if (s) {
        DEBUG_PRINTF("serial transfer failed\n");
        goto out;
    }
out:
    return s;
}
#endif

int syntiant_ndp200_config_clk(struct syntiant_ndp_device_s *ndp,
                                enum syntiant_ndp_init_mode_e init_mode,  uint8_t clock_option,  int use_xtal,
                                  uint32_t clock_option_issued, uint32_t i2c_clk_rate)
{
  int s = 0;
  syntiant_ndp120_config_i2c_t i2c_cfg = {0};
  if ((init_mode == SYNTIANT_NDP_INIT_MODE_RESET) ||
      (init_mode == SYNTIANT_NDP_INIT_MODE_RESTART &&
       clock_option_issued)) {
        syntiant_ndp120_config_clk_src_t config_clk_src;
        syntiant_ndp120_config_clk_fll_t config_clk_fll;
        syntiant_ndp120_config_clk_xtal_t config_clk_xtal;
        syntiant_ndp120_config_clk_pll_t config_clk_pll;
        enum syntiant_ndp200_clock_frequency_type fll_idx =
            SYNTIANT_NDP200_CLOCK_MODE_FLL_0P9V_32768_24P000MHZ;

        if (clock_option > fll_idx ) { /* use PLL */
            if (use_xtal) {
                /* enable xtal */
                memset(&config_clk_xtal, 0,
                    sizeof(syntiant_ndp120_config_clk_xtal_t));
                config_clk_xtal.set = SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OUT
                    | SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OSC;
                config_clk_xtal.out = 1;
                config_clk_xtal.osc = 1;
                s = syntiant_ndp120_config_clk_xtal(ndp, &config_clk_xtal);
                if (s) goto error;

                ndp->driver->sleep(100000);

                /* configure refsel to switch to XTAL pad before attempting
                   to lock PLL */
                memset(&config_clk_src, 0,
                        sizeof(syntiant_ndp120_config_clk_src_t));
                config_clk_src.set = SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_REFSEL;
                config_clk_src.refsel = 1;

                s = syntiant_ndp120_config_clk_src(ndp, &config_clk_src);
                if (s) goto error;

                memset(&config_clk_pll,0,sizeof(syntiant_ndp120_config_clk_pll_t));
                config_clk_pll.set = 1;
                config_clk_pll.preset = (uint32_t)(clock_option - fll_idx);

                /* lock then switch to pll without touching refclk field */
                s = syntiant_ndp120_config_clk_pll(ndp, &config_clk_pll);
                if (s) goto error;
            } else {
                memset(&config_clk_pll, 0,sizeof(syntiant_ndp120_config_clk_pll_t));
                    config_clk_fll.set = 1;
                    config_clk_fll.preset = (uint32_t)(clock_option - fll_idx);

                s = syntiant_ndp120_config_clk_pll(ndp, &config_clk_pll);
                if (s) goto error;

                memset(&config_clk_src, 0,
                        sizeof(syntiant_ndp120_config_clk_src_t));
                    config_clk_src.set = SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_CLKSEL |\
                                       SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_EXTSEL;
                s = syntiant_ndp120_config_clk_src(ndp, &config_clk_src);
                if (s) goto error;
            }

            ndp->driver->sleep(500000);

            memset(&config_clk_pll, 0, sizeof(syntiant_ndp120_config_clk_pll_t));
            config_clk_fll.get = 1;
            s = syntiant_ndp120_config_clk_pll(ndp, &config_clk_pll);
            if (s) goto error;
        } else { /* use FLL */
            if (use_xtal) {
                /* enable xtal */
                memset(&config_clk_xtal, 0,
                    sizeof(syntiant_ndp120_config_clk_xtal_t));
                config_clk_xtal.set = SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OUT
                    | SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OSC;
                config_clk_xtal.out = 1;
                config_clk_xtal.osc = 1;
                s = syntiant_ndp120_config_clk_xtal(ndp, &config_clk_xtal);
                if (s) goto error;

                ndp->driver->sleep(100000);

                /* configure refsel to switch to XTAL pad before attempting
                   to lock FLL */
                memset(&config_clk_src, 0,
                    sizeof(syntiant_ndp120_config_clk_src_t));
                config_clk_src.set = SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_REFSEL;
                config_clk_src.refsel = 1;

                s = syntiant_ndp120_config_clk_src(ndp, &config_clk_src);
                if (s) goto error;

                memset(&config_clk_fll, 0,
                    sizeof(syntiant_ndp120_config_clk_fll_t));
                config_clk_fll.set = 1;
                config_clk_fll.preset = (uint32_t)(clock_option - fll_idx);

                /* lock then switch to fll without touching refclk field */
                s = syntiant_ndp120_config_clk_fll(ndp, &config_clk_fll);
                if (s) goto error;

            } else {
                memset(&config_clk_fll, 0,
                    sizeof(syntiant_ndp120_config_clk_fll_t));
                config_clk_fll.set = 1;
                config_clk_fll.preset = (uint32_t)(clock_option - fll_idx);

                s = syntiant_ndp120_config_clk_fll(ndp, &config_clk_fll);
                if (s) goto error;
                memset(&config_clk_src, 0,
                    sizeof(syntiant_ndp120_config_clk_src_t));
                config_clk_src.set = SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_CLKSEL |\
                                   SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_EXTSEL;

                s = syntiant_ndp120_config_clk_src(ndp, &config_clk_src);
                if (s) goto error;
            }

            ndp->driver->sleep(500000);
            memset(&config_clk_fll, 0, sizeof(syntiant_ndp120_config_clk_fll_t));
            config_clk_fll.get = 1;

            s = syntiant_ndp120_config_clk_fll(ndp, &config_clk_fll);
            if (s) goto error;
        }
    }

    i2c_cfg.set = SYNTIANT_NDP120_CONFIG_SET_I2C_ENABLE |
                  SYNTIANT_NDP120_CONFIG_SET_I2C_CLK_RATE;
    i2c_cfg.enable = 1;
    i2c_cfg.clk_rate = i2c_clk_rate;
    s = syntiant_ndp120_config_i2c(ndp, &i2c_cfg);
    if (s) {
        DEBUG_PRINTF("Error in configuring i2c clock: 0x%x\n", s);
    }

error:
    return s;
}

