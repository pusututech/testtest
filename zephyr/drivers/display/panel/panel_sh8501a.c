/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <sys/byteorder.h>
#include "panel_sh8501a.h"
#include "panel_device.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void _panel_transmit(const struct device *dev, uint32_t cmd,
		const uint8_t *tx_data, size_t tx_count);
static inline void _panel_transmit_cmd(const struct device *dev, uint32_t cmd);
static inline void _panel_transmit_p1(const struct device *dev, uint32_t cmd, uint8_t tx_data);
static void _panel_exit_sleep(const struct device *dev);
static int _panel_init(const struct device *dev);
static int _panel_set_brightness(const struct device *dev, uint8_t brightness);
static int _panel_set_mem_area(const struct device *dev, uint16_t x,
		 uint16_t y, uint16_t w, uint16_t h);
static int _panel_blanking_on(const struct device *dev);
static int _panel_blanking_off(const struct device *dev);
static int _panel_lowpower_enter(const struct device *dev);
static int _panel_lowpower_exit(const struct device *dev);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *  FUNCTIONS
 **********************/
static void _panel_transmit(const struct device *dev, uint32_t cmd,
		const uint8_t *tx_data, size_t tx_count)
{
	struct lcd_panel_data *data = dev->data;

	assert(data->transfering == 0);

	display_controller_write_config(data->lcdc_dev, DDIC_QSPI_CMD_WR(cmd), tx_data, tx_count);
}

static inline void _panel_transmit_cmd(const struct device *dev, uint32_t cmd)
{
	_panel_transmit(dev, cmd, NULL, 0);
}

static inline void _panel_transmit_p1(const struct device *dev, uint32_t cmd, uint8_t tx_data)
{
	_panel_transmit(dev, cmd, &tx_data, 1);
}

static void _panel_exit_sleep(const struct device *dev)
{
	struct lcd_panel_data *data = dev->data;

	_panel_transmit_cmd(dev, SH8501A_CMD_SLPOUT);
	k_msleep(5);

	data->in_sleep = 0;
}

static int _panel_init(const struct device *dev)
{
	_panel_transmit_cmd(dev, SH8501A_CMD_SLPOUT);
	
	/* Delay 5ms */
	k_msleep(5);
	
	/* Set column address: 0x0000 to 0x0077 (120) */
	//const uint8_t caset_data[] = { 0x00, 0x00, 0x00, 0x77 };
	//_panel_transmit(dev, SH8501A_CMD_CASET, caset_data, sizeof(caset_data));
	
	/* Set page address: 0x0000 to 0x00EF (240) */
	//const uint8_t paset_data[] = { 0x00, 0x00, 0x00, 0xEF };
	//_panel_transmit(dev, SH8501A_CMD_PASET, paset_data, sizeof(paset_data));
	
	/* Set TE scan line */
	const uint8_t tescan_data[] = { 0x00, 0xEF };
	_panel_transmit(dev, SH8501A_CMD_STESL, tescan_data, sizeof(tescan_data));
	
	/* Enable tearing effect */
	_panel_transmit_p1(dev, SH8501A_CMD_TEON, 0x00);
	
	/* Set pixel format - RGB565 */
	_panel_transmit_p1(dev, SH8501A_CMD_COLMOD, SH8501A_PIXEL_FMT_RGB565);
	
	/* Set display control */
	_panel_transmit_p1(dev, SH8501A_CMD_WRCTRLDISP1, 0x20);
	
	/* Delay 80ms */
	k_msleep(80);
	/* Display on */
	_panel_transmit_cmd(dev, SH8501A_CMD_DISPON);
	k_msleep(80);
	_panel_transmit_cmd(dev, SH8501A_CMD_IDMON);
	return 0;
}

static int _panel_set_brightness(const struct device *dev, uint8_t brightness)
{
	_panel_transmit_p1(dev, SH8501A_CMD_WRDISBV, brightness);
	return 0;
}

static int _panel_set_mem_area(const struct device *dev, uint16_t x,
		 uint16_t y, uint16_t w, uint16_t h)
{
	uint16_t cmd_data[2];

	x += CONFIG_PANEL_MEM_OFFSET_X;
	y += CONFIG_PANEL_MEM_OFFSET_Y;

	cmd_data[0] = sys_cpu_to_be16(x);
	cmd_data[1] = sys_cpu_to_be16(x + w - 1);
	_panel_transmit(dev, SH8501A_CMD_CASET, (uint8_t *)&cmd_data[0], 4);

	cmd_data[0] = sys_cpu_to_be16(y);
	cmd_data[1] = sys_cpu_to_be16(y + h - 1);
	_panel_transmit(dev, SH8501A_CMD_PASET, (uint8_t *)&cmd_data[0], 4);

	return 0;
}

static int _panel_blanking_on(const struct device *dev)
{
	_panel_transmit_cmd(dev, SH8501A_CMD_DISPOFF);
	_panel_transmit_cmd(dev, SH8501A_CMD_SLPIN);
	_panel_transmit_cmd(dev, SH8501A_CMD_IDMON);
	k_msleep(80);
	return 0;
}

static int _panel_blanking_off(const struct device *dev)
{
	struct lcd_panel_data *data = dev->data;

	if (data->in_sleep)
		_panel_exit_sleep(dev);

	_panel_transmit_cmd(dev, SH8501A_CMD_DISPON);
	return 0;
}

static int _panel_lowpower_enter(const struct device *dev)
{
	_panel_transmit_cmd(dev, SH8501A_CMD_IDMON);
	return 0;
}

static int _panel_lowpower_exit(const struct device *dev)
{
	_panel_transmit_cmd(dev, SH8501A_CMD_IDMON);
	return 0;
}

static const struct lcd_panel_ops lcd_panel_ops = {
	.init = _panel_init,
	.blanking_on = _panel_blanking_on,
	.blanking_off = _panel_blanking_off,
	.lowpower_enter = _panel_lowpower_enter,
	.lowpower_exit = _panel_lowpower_exit,
	.set_brightness = _panel_set_brightness,
	.write_prepare = _panel_set_mem_area,
};

const struct lcd_panel_config lcd_panel_sh8501a_config = {
	.videoport = PANEL_VIDEO_PORT_INITIALIZER,
	.videomode = PANEL_VIDEO_MODE_INITIALIZER,
	.ops = &lcd_panel_ops,
	.cmd_ramwr = DDIC_QSPI_CMD_RAMWR(SH8501A_CMD_RAMWR),
	.cmd_ramwc = DDIC_QSPI_CMD_RAMWR(SH8501A_CMD_RAMWC),
	.tw_reset = 10,
	.ts_reset = 120,
	.td_slpin = 83,
};
