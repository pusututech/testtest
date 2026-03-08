/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DRIVER_PANEL_SH8501A_H__
#define DRIVER_PANEL_SH8501A_H__

/*********************
 *      DEFINES
 *********************/

/* SH8501A command definitions */
#define SH8501A_CMD_NOP             0x00 /* No Operation */
#define SH8501A_CMD_SWRESET         0x01 /* Software Reset */
#define SH8501A_CMD_RDDID           0x04 /* Read Display ID */
#define SH8501A_CMD_RDDST           0x09 /* Read Display Status */
#define SH8501A_CMD_RDPWRMODE       0x0A /* Read Display Power Mode */
#define SH8501A_CMD_RDMADCTL        0x0B /* Read Display MADCTL */
#define SH8501A_CMD_RDCOLMOD        0x0C /* Read Display Pixel Format */
#define SH8501A_CMD_RDDSDR          0x0F /* Read Display Self-Diagnostic Result */
#define SH8501A_CMD_SLPIN           0x10 /* Sleep In */
#define SH8501A_CMD_SLPOUT          0x11 /* Sleep Out */
#define SH8501A_CMD_PTRON           0x12 /* Partial Display Mode On */
#define SH8501A_CMD_NORON           0x13 /* Normal Display Mode On */
#define SH8501A_CMD_INVOFF          0x20 /* Inversion Off */
#define SH8501A_CMD_INVON           0x21 /* Inversion On */
#define SH8501A_CMD_ALLPOFOFF       0x22 /* All pixels off */
#define SH8501A_CMD_ALLPOFON        0x23 /* All pixels on */
#define SH8501A_CMD_DISPOFF         0x28 /* Display off */
#define SH8501A_CMD_DISPON          0x29 /* Display on */
#define SH8501A_CMD_CASET           0x2A /* Column Address Set */
#define SH8501A_CMD_PASET           0x2B /* Page Address Set */
#define SH8501A_CMD_RAMWR           0x2C /* Memory Write Start */
#define SH8501A_CMD_PARTROWSET      0x30 /* Partial Area Row Set */
#define SH8501A_CMD_PARTCOLSET      0x31 /* Partial Area Column Set */
#define SH8501A_CMD_TEOFF           0x34 /* Tearing effect off */
#define SH8501A_CMD_TEON            0x35 /* Tearing effect on */
#define SH8501A_CMD_MADCTL          0x36 /* Memory data access control */
#define SH8501A_CMD_IDMOFF          0x38 /* Idle Mode Off */
#define SH8501A_CMD_IDMON           0x39 /* Idle Mode On */
#define SH8501A_CMD_COLMOD          0x3A /* Write Display Pixel Format */
#define SH8501A_CMD_RAMWC           0x3C /* Memory Write Continue */
#define SH8501A_CMD_STESL           0x44 /* Write Tearing Effect Scan Line */
#define SH8501A_CMD_WRDISBV         0x51 /* Write Display Brightness Value */
#define SH8501A_CMD_WRCTRLDISP1     0x53 /* Write CTRL Display1 */
#define SH8501A_CMD_WRCTRLDISP2     0x55 /* Write CTRL Display2 */
#define SH8501A_CMD_WRHBMDISBV      0x63 /* Write Display Brightness Value in HBM Mode */
#define SH8501A_CMD_WRHBMCTL        0x66 /* Write HBM Control */
#define SH8501A_CMD_SPIMODE         0xC4 /* SPI mode control */

/* Pixel format definitions */
#define SH8501A_PIXEL_FMT_RGB565 0x55
#define SH8501A_PIXEL_FMT_RGB888 0x77

/* Command format definitions */
/* Use standard QSPI command format with 0x32 prefix for compatibility */
#define DDIC_QSPI_CMD_RD(cmd)		((0x03 << 24) | ((uint32_t)(cmd) << 8))
#define DDIC_QSPI_CMD_WR(cmd)		((0x02 << 24) | ((uint32_t)(cmd) << 8))
#define DDIC_QSPI_CMD_RAMWR(cmd)	((0x32 << 24) | ((uint32_t)(cmd) << 8))

#endif /* DRIVER_PANEL_SH8501A_H__ */
