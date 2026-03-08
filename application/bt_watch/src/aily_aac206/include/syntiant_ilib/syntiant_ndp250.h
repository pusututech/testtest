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
#ifndef SYNTIANT_NDP250_H
#define SYNTIANT_NDP250_H

#ifdef __cplusplus
extern "C" {
#endif

#include <syntiant-dsp-firmware/ndp120_dsp_sample.h>

/**
 * @brief NDP250 configuration data
 */

/* NDP250 supported clock frequencies */
enum syntiant_ndp250_clock_frequency_type {
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P8V_32768_10P752MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P8V_32768_15P360MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P8V_32768_21P504MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P8V_32768_36P864MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P8V_32768_49P152MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P8V_32768_76P800MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P9V_32768_98P304MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_PLL_0P9V_32768_119P808MHZ,

    SYNTIANT_NDP250_CLOCK_MODE_PLL_CUSTOM_HZ,

    SYNTIANT_NDP250_CLOCK_MODE_EXT_15P36MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_EXT_21P504MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_EXT_36P864MHZ,
    SYNTIANT_NDP250_CLOCK_MODE_EXT_49P152MHZ
};

enum syntiant_config_set_clk_src_constants_e {
    /* clk.src */
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_REFSEL            = 0x1,
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_CLKSEL            = 0x2,
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_EXTSEL            = 0x4,
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_EXT         = 0x8,
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_INT         = 0x10,
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_DNN_CLK     = 0x20,
    SYNTIANT_NDP250_CONFIG_SET_CLK_SRC_FORCE_AESOTP_CLK  = 0x40
};

enum syntiant_config_set_clk_misc_constants_e {
    SYNTIANT_NDP250_CONFIG_SET_CLK_MISC_PLL_FRAC_MODE    = 0x1,
    SYNTIANT_NDP250_CONFIG_SET_CLK_MISC_XTAL_SEL         = 0x2
};

enum syntiant_config_set_clk_pll_constants_e {
    SYNTIANT_NDP250_CONFIG_SET_CLK_PLL_PRESET            = 1,
    SYNTIANT_NDP250_CONFIG_SET_CLK_PLL_INPUT_FREQ        = 2,
    SYNTIANT_NDP250_CONFIG_SET_CLK_PLL_OUTPUT_FREQ       = 4
};

enum syntiant_ndp250_pll_freq_constants_e {
    SYNTIANT_NDP250_PLL_0P9V_ENTRY_FREQ            = 80000000,
    SYNTIANT_NDP250_PLL_INPUT_FREQ_32P768KHZ       = 32768,
    SYNTIANT_NDP250_PLL_MIN_CUSTOM_OUTPUT_FREQ     = 6000000,
    SYNTIANT_NDP250_PLL_MAX_CUSTOM_OUTPUT_FREQ     = 120000000
};

enum syntiant_ndp250_clock_refsel_constants_e {
    SYNTIANT_NDP250_REFSEL_SRC_RCIN   = 0U,
    SYNTIANT_NDP250_REFSEL_SRC_XTALIN = 1U,
    SYNTIANT_NDP250_REFSEL_SRC_CLKIN  = 2U
};

enum syntiant_ndp250_internal_constants_e {
    /* TODO merge these elsewhere */
    SYNTIANT_NDP250_RC_OSC_MODE_SHUTDOWN = 0U,
    SYNTIANT_NDP250_RC_OSC_MODE_STANDBY  = 2U,
    SYNTIANT_NDP250_RC_OSC_MODE_NORMAL   = 3U
};

enum syntiant_ndp250_voltage_options_e {
    PLL_NDP250_PRESET_OP_VOLTAGE_0p8,
    PLL_NDP250_PRESET_OP_VOLTAGE_0p9
};

enum syntiant_ndp250_video_core_constants_e {
    SYNTIANT_NDP250_VIDEO_OUTPUT_FORMAT_BAYER = 1,
    SYNTIANT_NDP250_VIDEO_OUTPUT_FORMAT_RGB = 2,
    SYNTIANT_NDP250_VIDEO_MAX_BURST_BURST_1 = 0,
    SYNTIANT_NDP250_VIDEO_MAX_BURST_BURST_4 = 1,
    SYNTIANT_NDP250_VIDEO_MAX_BURST_BURST_8 = 2,
    SYNTIANT_NDP250_VIDEO_INT_ACITVE_LOW = 1,
    SYNTIANT_NDP250_VIDEO_INT_ACITVE_HIGH = 0
};

enum syntiant_ndp250_video_interface_e {
    SYNTIANT_NDP250_VIDEO_INTERFACE_0 = 0,
    SYNTIANT_NDP250_VIDEO_INTERFACE_1 = 1
};

enum syntinat_ndp250_dnn_isa_constants_e {
    SYNTIANT_NDP250_DNN_ISA_BASE = 0x60000000U,
    SYNTIANT_NDP250_DNN_ISA_WIDTH = 0x24,
    SYNTIANT_NDP250_DNN_ISA_INTERUPT_MASK = 0x007F8000U,
    SYNTIANT_NDP250_DNN_ISA_INTERUPT_SHIFT = 15
};

enum syntiant_ndp250_spi_speed_constants_e {
    SYNTIANT_NDP250_DEFAULT_SPI_SPEED = 1000000U,
    SYNTIANT_NDP250_MAXIMUM_SPI_SPEED = 20000000U
};

/* I2S config values */
enum {
    /* out mode */
    SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_OUT_MODE_MASTER = 0,
    SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_OUT_MODE_SLAVE  = 1,

    /* out data source type */
    SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_SRC_TYPE_PCM_AUDIO =
        NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO,
    SYNTIANT_NDP250_CONFIG_VALUE_I2S_ABE_SRC_TYPE_FUNCTION =
        NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION,

    /* I2S ABE related */
    SYNTIANT_NDP250_CONFIG_SET_I2S_ABECLKOUTNEEDED  = 0x0800,
    SYNTIANT_NDP250_CONFIG_SET_I2S_ABE_OUT_MODE     = 0x1000,
    SYNTIANT_NDP250_CONFIG_SET_I2S_ABE_SRC_TYPE     = 0x2000,
    SYNTIANT_NDP250_CONFIG_SET_I2S_ABE_SRC_PARAM    = 0x4000
};

/**
 * @sruct syntiant_ndp250_config_i2s_s
 * @brief I2s interface
 */
typedef struct syntiant_ndp250_config_i2s_s {
    uint32_t get;
    uint32_t set;
    uint32_t interface;
    uint32_t freq; /* sample rate */

    uint32_t mode;
    uint32_t framesize;
    uint32_t samplesize;
    uint32_t msb_index;
    uint32_t packed;
    uint32_t edge;
    uint32_t delayed_flop_sensitivity;
    uint32_t audio_out_fs_ext_enable;
    uint32_t dual_channel_tdm;
    uint32_t leftchenable;
    uint32_t rightchenable;
    uint32_t abeclkoutneeded;
    uint32_t abe_out_mode;
    uint32_t abe_src_type;
    uint32_t abe_src_param;
    uint32_t aud_in_mode;
} syntiant_ndp250_config_i2s_t;

/* PMUCTL_DCDC_VSEL field constants */
#define NDP250_DCDC_VSEL_VOLTAGE_0P80V      0x14U
#define NDP250_DCDC_VSEL_VOLTAGE_0P84V      0x18U
#define NDP250_DCDC_VSEL_VOLTAGE_0P90V      0x1EU
#define NDP250_DCDC_VSEL_VOLTAGE_MV_OFFSET  60U
#define NDP250_DCDC_VSEL_VOLTAGE(vsel)      \
    ((vsel) + NDP250_DCDC_VSEL_VOLTAGE_MV_OFFSET)
/* note: actual voltage = vsel + 60 mV */

/**
 * @struct syntiant_ndp250_config_clk_misc_s
 * @brief Miscallenous clock parameters
 */
typedef struct syntiant_ndp250_config_clk_misc_s {
    uint32_t get;
    uint32_t set;
    uint32_t pll_frac_mode;
    uint32_t xtal_sel; /* select capacitance */
} syntiant_ndp250_config_clk_misc_t;

/**
 * @struct syntiant_ndp250_config_clk_src_s
 * @brief Clock sources
 */
typedef struct syntiant_ndp250_config_clk_src_s {
    uint32_t get;
    uint32_t set;

    uint32_t refsel;    /* chip_config.clkctl1.refsel */
    uint32_t clksel;    /* chip_config.clkctl1.clksel */
    uint32_t extsel;    /* chip_config.clkctl1.extsel */
    uint32_t force_ext; /* spi.ctl.extsel */
    uint32_t force_int; /* spi.ctl.intsel */

    /* "clock gate for dnn" */
    uint32_t force_dnn_clk; /* chip_config.clkctl0.force_dnn_clk */
    /* "clock gate for aesotp" */

    uint32_t force_aesotp_clk; /* chip_config.clkctl0.force_aesotp_clk */
} syntiant_ndp250_config_clk_src_t;

/**
 * @struct syntiant_ndp250_config_dvp_s
 * @brief DVP Interface struct
 */
typedef struct syntiant_ndp250_config_dvp_s {
    uint32_t get;
    uint32_t set;
    uint32_t interface;
    uint16_t vert_size;
    uint16_t horz_size;
    uint16_t crop_vert;
    uint16_t crop_horz;
    uint16_t crop_center_vert;
    uint16_t crop_center_horz;
    uint16_t scaled_vert;
    uint16_t scaled_horz;
    uint8_t output_format;
    uint8_t maxburst;
    uint8_t interrupt_type;
    uint8_t sensor_type;
    uint8_t use_jpeg_encoder;
    uint8_t q_factor;
    uint8_t padding[2];
} syntiant_ndp250_config_dvp_t;

/**
 * @struct syntiant_ndp250_config_clk_pll_s
 * @brief NDP250 clock pll struct
 */
typedef struct syntiant_ndp250_config_clk_pll_s {
    uint32_t get;
    uint32_t set;
    uint32_t preset;
    uint32_t locked;
    uint32_t no_switch;
    uint32_t input_freq; /* only for custom freq */
    uint32_t output_freq; /* for only custom freq */
} syntiant_ndp250_config_clk_pll_t;

/**
 * @struct syntiant_ndp250_config_i2c_s
 * @brief I2c interface struct
 */
typedef struct syntiant_ndp250_config_i2c_s {
    uint32_t get;
    uint32_t set;
    uint32_t interface;
    uint32_t enable;
    uint32_t clk_rate;
} syntiant_ndp250_config_i2c_t;

/**
 * @struct syntiant_sc3_flow_setup_s
 * @brief Flow setup data structure
 */
typedef struct syntiant_sc3_flow_setup_s {
    enum syntiant_ndp120_flow_setup_e action;
    uint32_t src_type;
    ndp250_dsp_data_flow_rule_t rule;
    ndp250_dsp_data_flow_setup_t flow_setup;
} syntiant_sc3_flow_setup_t;

extern struct syntiant_ndp_driver_s syntiant_ndp250_driver;

/**
 * @brief NDP250 configure the external clock frequency
 *
 * Reads and then writes the external clock frequency of the device
 *
 * @param ndp NDP state object
 * @param freq indicates the frequency of the external clock in Hz
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_get_put_ext_clk_freq(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq);
int syntiant_ndp250_get_put_ext_clk_freq_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq);

/**
 * @brief NDP250 configure clock misc
 *
 * Set the miscellaneous clock configurations of the device
 *
 * @param ndp NDP state object
 * @param config contains configuration for setting pll frac mode, xtal sel
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_clk_misc(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_clk_misc_t *config);

/**
 * @brief NDP250 configure clock source
 *
 * Configures the clock source of the device
 *
 * @param ndp NDP state object
 * @param config contains configuration for setting src clk params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_clk_src(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_clk_src_t *config);

/**
 * @brief NDP250 configure pll clock params
 *
 * Configures the pll clock parameters of the device
 *
 * @param ndp NDP state object
 * @param config contains configuration for setting pll clk params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_clk_pll(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_clk_pll_t *config);

/**
 * @brief NDP250 configure DVP interface
 *
 * set the DVP configurations like horz size, vert size, output format etc
 *
 * @param ndp NDP state object
 * @param config contains configuration for setting DVP parameters
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_dvp(
    struct syntiant_ndp_device_s *ndp, syntiant_ndp250_config_dvp_t *config);

/**
 * @brief NDP250 configure I2S
 *
 * Configure I2S mode, freq, framesize e.t.c
 *
 * @param ndp NDP state object
 * @param config contains configuration for setting I2S params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_i2s(struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_i2s_t *config);

/**
 * @brief NDP250 configure i2c.
 *
 * Get the i2c configurations by reading the registers
 *     NDP_CHIP_CONFIG_I2CCFG0,NDP_I2C0_CONFIG_CR,NDP_I2C1_CONFIG_CR.
 * Set the i2c configurations by writing into the registers
 *     NDP_CHIP_CONFIG_I2CCFG0,NDP_I2C0_CONFIG_CR,NDP_I2C1_CONFIG_CR.
 *
 * @param ndp NDP state object
 * @param config structure indicates the i2c configurations operations.
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_i2c(struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_i2c_t *config);

/**
 * @brief NDP250 configure watch setup
 *
 * Do the required configurations for the watch use case
 *
 * @param ndp NDP state object
 * @param input_type indicates whether frames comes through spi or live sensor
 * @param vid_config contains configuration for setting DVP params
 * @param sensor_config contains the sensor config params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_watch_setup(struct syntiant_ndp_device_s *ndp,
    int input_type,
    syntiant_ndp250_config_dvp_t *vid_config,
    syntiant_ndp120_config_sensor_t *sensor_config);

/**
 * @brief NDP250 configure record setup
 *
 * Do the required configurations for the record use case
 *
 * @param ndp NDP state object
 * @param vid_config contains configuration for setting DVP params
 * @param sensor_config contains the sensor config params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_record_setup(struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_dvp_t *vid_config,
    syntiant_ndp120_config_sensor_t *sensor_config);

/**
 * @brief NDP250 configure watch record setup
 *
 * Do the required configurations for the watch record use case, enable MPF int
 *
 * @param ndp NDP state object
 * @param vid_config contains configuration for setting DVP params
 * @param sensor_config contains the sensor config params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_watch_record_setup(struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_dvp_t *vid_config,
    syntiant_ndp120_config_sensor_t *sensor_config);

/**
 * @brief NDP250 image extraction
 *
 * Extracts the image frame from the buffer address specified by image_ann
 *
 * @param ndp NDP state object
 * @param image_ann indicates the address and size of the image frame
 * @param jpeg_data gets filled with actual image frame data
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_img_extract(struct syntiant_ndp_device_s *ndp,
    ndp250_dsp_image_annotation_t *image_ann, uint8_t *jpeg_data);

/**
 * @brief NDP250 config ISA interrupt
 *
 * Used to edit the ISA instructions of a specific layer
 *
 * @param ndp NDP state object
 * @param network indicates the network index
 * @param subgraph indicates the subgraph index
 * @param layer indicates the layer index
 * @param interrupt_value indicates the interrupt type to set
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_isa_interrupt(struct syntiant_ndp_device_s *ndp,
    uint8_t network, uint8_t subgraph, uint8_t layer, uint8_t interrupt_value);

/**
 * @brief NDP250 configure clock flashboot
 *
 * Configures the core clock ext, pll, fll etc.
 *
 * @param ndp NDP state object
 * @param cfg indicates the clock config params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_clock_cfg_flashboot(struct syntiant_ndp_device_s *ndp,
    const struct syntiant_ndp120_secure_clk_config_data *cfg);

/**
 * @brief NDP250 configure clock secure
 *
 * Configures the core clock ext, pll, fll etc.
 *
 * @param ndp NDP state object
 * @param cfg indicates the clock config params
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_secure_clock_cfg(struct syntiant_ndp_device_s *ndp,
    const struct syntiant_ndp120_secure_clk_config_data *cfg);

/**
 * @brief NDP250 configure power
 *
 * Keep the device into sleep state.
 * It has two modes: wake up mode and timer mode
 * If sleep_time not specified, device wakes up after GPIO toggling
 *
 * @param ndp NDP state object
 * @param sleep_time indicates sleep time of the device in seconds
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_config_power(struct syntiant_ndp_device_s *ndp,
    int sleep_time);

/**
 * @brief NDP250 parse dnn power config v1 TLV
 *
 * Configure the DNN power with the parsed data
 *
 * @param ndp NDP state object
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_pkg_parse_dnn_power_config_v1(struct syntiant_ndp_device_s *ndp);

/**
 * @brief NDP250 parse dnn power config
 *
 * Read the DNN power config from the TLV
 *
 * @param pstate indicates the parsed data
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_pkg_parse_dnn_pwr_config(syntiant_pkg_parser_state_t *pstate);
int syntiant_ndp250_pkg_parse_read_dsp_fe_config_v1(
    syntiant_pkg_parser_state_t *pstate);
int syntiant_ndp250_pkg_parse_obj_decoder_ph_params_v2(
    struct syntiant_ndp_device_s *ndp);
int syntiant_ndp250_pkg_parse_dsp_fe_config_v1(
    struct syntiant_ndp_device_s *ndp);
int syntiant_ndp250_pkg_parse_read_obj_decoder_ph_params_v2(
    syntiant_pkg_parser_state_t *pstate);

/**
 * @brief trim rc clock to 32KHz
 * This is a debug/development-only API.
 * It is not intended for use in production environments.
 * @param ndp NDP state object
 */
int syntiant_ndp250_trim_rc_clock(struct syntiant_ndp_device_s *ndp);

/**
 * @brief configuring the watchdog timer in MCU
 * @param ndp NDP state object
 * @param duration_msec duration in milli seconds
 * @param file_name file name for memory dump
 */
int syntiant_ndp250_config_watchdog(struct syntiant_ndp_device_s *ndp,
    uint32_t duration_msec, char *file_name);

/**
 * @brief configuring the uart
 * @param ndp NDP state object
 * @param baudrate baudrate for transfer
 */
int syntiant_ndp250_uart_init(struct syntiant_ndp_device_s *ndp,
    uint32_t baudrate);

/**
 * @brief used to initiate a memory dump sequence when a watchdog interrupt
 *        is triggered
 * @param ndp NDP state object
 * @param buffer_ptr buffer for storing memory dump
 * @param buffer_size size of buffer
 */
int syntiant_ndp250_initiate_mcu_memory_dump(struct syntiant_ndp_device_s *ndp,
    char *buffer_ptr, size_t buffer_size);

/**
 * @brief NDP250 get cv posterior enable status
 *
 * @param ndp NDP state object.
 * @return uint8_t value representing the enable status of cv posterior
 */
uint8_t syntiant_ndp250_get_cv_posterior_status(
    struct syntiant_ndp_device_s *ndp);

/**
 * @brief NDP250 extracts cv posterior info from dsp
 *
 * @param ndp NDP state object
 * @param posterior_info buffer for storing cv posterior info
 * @param buffer_size size of buffer
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_ndp250_posterior_info_extract(struct syntiant_ndp_device_s *ndp,
    void *posterior_info, uint32_t buffer_size);

/**
 * @brief Reset flows
 * @param ndp NDP state object
 * @return  a @c SYNTIANT_NDP_ERROR_* code
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_dsp_flow_setup_reset(ndp250_dsp_data_flow_setup_t *setup);

/**
 * @brief Configure a flow rule for adding to a flowset
 * @param setup, flow setup object
 * @param rule, @cndp250_dsp_data_flow_rule_t object
 * @param src of type @syntiant_ndp120_flow_src_type_t
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_dsp_flow_setup_add_rule(ndp250_dsp_data_flow_setup_t *setup,
    const ndp250_dsp_data_flow_rule_t *rule, int src);

/**
 * @brief Configure a flow rule for deleting from a flowset
 * @param setup, flow setup object
 * @param rule, @cndp250_dsp_data_flow_rule_t object
 * @param src of type @syntiant_ndp120_flow_src_type_t
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_dsp_flow_setup_del_rule(ndp250_dsp_data_flow_setup_t *setup,
    const ndp250_dsp_data_flow_rule_t *rule, int src);

/**
 * @brief Fetch flow rules from a given set
 * @param ndp NDP state object
 * @param flowset_id id of a flowset
 * @param filtered_flow_setup @c ndp250_dsp_data_flow_setup_t object
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_dsp_flow_setup_get_rules(struct syntiant_ndp_device_s *ndp,
    unsigned int flowset_id, ndp250_dsp_data_flow_setup_t *filtered_flow_setup);

/**
 * @brief Save the modified flows on the device
 * @param ndp NDP state object
 * @param setup @c ndp250_dsp_data_flow_setup_t object
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_dsp_flow_setup_apply(struct syntiant_ndp_device_s *ndp,
    ndp250_dsp_data_flow_setup_t *setup);

/**
 * @brief Get a flowset from the device
 * @param setup @c ndp250_dsp_data_flow_setup_t object
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
 int syntiant_sc3_dsp_flow_setup_get(struct syntiant_ndp_device_s *ndp,
     ndp250_dsp_data_flow_setup_t *setup);

/**
 * @brief Debug util for dumping configured flows
 * @param setup, @c ndp250_dsp_data_flow_setup_t object
 * @return void
 */
void syntiant_sc3_dsp_flow_setup_dump(ndp250_dsp_data_flow_setup_t *setup);

/**
 * @brief Get flow objects in secured device
 * @param ndp NDP state object
 * @param flow_setup @c ndp250_dsp_data_flow_setup_t object
 */
int syntiant_sc3_secure_get_dsp_flow(struct syntiant_ndp_device_s *ndp,
    ndp250_dsp_data_flow_setup_t *flow_setup);

/**
 * @bried Read or update input size
 * @param ndp NDP state object
 * @param rule @c ndp250_dsp_data_flow_rule_t object
 * @param src_type @syntiant_ndp120_flow_src_type_t object
 * @param input size, can be modified by the callee
 * @param set setter/getter flag
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_set_get_input_size(struct syntiant_ndp_device_s *ndp,
    const ndp250_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *input_size, uint32_t set);

/**
 * @brief Read or update DNN run delay parameter
 * @param ndp NDP state object
 * @param rule @c ndp250_dsp_data_flow_rule_t object
 * @param src_type @c syntiant_ndp120_flow_src_type_t object
 * @param delay parameter, can be updated by the callee
 * @param set setter/getter flag
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_set_get_dnn_run_delay(struct syntiant_ndp_device_s *ndp,
    const ndp250_dsp_data_flow_rule_t *rule, syntiant_ndp120_flow_src_type_t
    src_type, uint32_t *delay, uint32_t set);

/*
 * @brief Retrieve the DSP algo buffer address for a message on sc3 devices
 *
 * @param ndp Pointer to the @ref syntiant_ndp_device_s
 *        "NDP device state structure"
 * @param function_id dsp algo id
 * @param algo_config_id Index specifying the algo config region.
 *        Set to -1 if no config area is bound.
 * @param send_buffer_address Pointer to the address of the request buffer
 *        in DSP algo
 * @param send_buffer_size Pointer to the size of the request buffer to DSP
 * @return a @ref syntiant_ndp_errors_e "syntiant ndp error code"
 */

int syntiant_sc3_get_algo_buffer_address(
    struct syntiant_ndp_device_s *ndp, uint8_t function_id,
    int8_t algo_config_id, uint32_t *send_buffer_address,
    uint16_t *send_buffer_size);

/**
 * @brief Send data to a DSP algorithm on the sc3 devices
 *
 * @param ndp Pointer to the @ref syntiant_ndp_device_s
 *        "NDP device state structure"
 * @param address Address of the buffer in the DSP algorithm used for message
 *        transmission. Typically obtained via
 *        syntiant_sc3_get_algo_buffer_address.
 * @param function_id dsp algo id
 * @param algo_config_id Index of the algorithm configuration area.
 *        Set to -1 if no configuration is bound.
 * @param send_buffer Pointer to the data to be transmitted to the DSP
 * @param send_data_size Size (in bytes) of the data to send
 * @param response_data Pointer to buffer where response data from DSP will be
 *        stored
 * @param response_data_size Pointer to the size of the received response
 *        data (in bytes)
 * @return a @ref syntiant_ndp_errors_e "syntiant ndp error code"
 */
int syntiant_sc3_send_algo_data(struct syntiant_ndp_device_s *ndp,
    uint32_t address, uint8_t function_id, int8_t algo_config_id,
    const uint8_t *send_buffer, uint16_t send_data_size,
    uint8_t *response_data, uint16_t *response_data_size);

/**
 * @brief Read or update DNN run delay parameter
 * @param ndp NDP state object
 * @param rule @c ndp250_dsp_data_flow_rule_t object
 * @param input_data @c ndp120_dsp_algo_mimo_params_t object
 * @param input_count no of @c ndp120_dsp_algo_mimo_params_t objects
 * @return a @c SYNTIANT_NDP_ERROR_* code
 */
int syntiant_sc3_add_flow_input(struct syntiant_ndp_device_s *ndp,
    const ndp250_dsp_data_flow_rule_t *rule,
    ndp120_dsp_algo_mimo_params_t *input_data, uint8_t input_count);

#ifdef __cplusplus
}
#endif

#endif /* SYNTIANT_NDP250_H  */

