/*
 * Copyright (c) 2022 Syntiant Corp.  All rights reserved.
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
#ifndef NDP120_DSP_SAMPLE_H_
#define NDP120_DSP_SAMPLE_H_

#ifndef __KERNEL__
#include <stdint.h>
#endif

/**
 * @brief Types of samples (data from peripherals) handled in the device
 */
typedef enum {
    NDP120_DSP_SAMPLE_TYPE_PCM_AUDIO,       /**< PCM audio samples */
    NDP120_DSP_SAMPLE_TYPE_FUNCTION,        /**< Function */
#ifdef NDP250
    NDP120_DSP_SAMPLE_TYPE_SENSOR,          /**< Sensor */
    NDP120_DSP_SAMPLE_READY_TYPE_SPI,       /**< SPI */
    NDP250_DSP_SAMPLE_TYPE_IMG_ANNOTATION   /**< Image */
#else
    NDP120_DSP_SAMPLE_TYPE_SENSOR,
    NDP120_DSP_SAMPLE_READY_TYPE_SPI
#endif
} syntiant_ndp120_sample_type_t;

typedef struct {
    uint8_t src_type;
    /**< source type of the sample */
    uint8_t src_param;
    /**< parameter associated with the source type */
    uint8_t monotonic_cnt;
    /**< monotonic counter for tracking sample sequence */
    uint8_t func_id;
    /**< algo ID if src type is function */
} ndp120_dsp_audio_sample_annotation_t;

typedef struct {
    uint8_t src_param;
    /**< src param of func */
    uint8_t output_slot;
    /**< output slot of func */
    uint16_t length;
    /**< length of func output */
} ndp120_dsp_ibuf_data_t;

#ifdef NDP250
typedef struct {
    uint32_t image_size;
    /**< size of the image data in bytes */
    uint32_t image_frame_addr;
    /**< memory address of the image frame */
    uint8_t  intf_num;
    /**< interface number associated with the image source */
    uint8_t  pad[3];
    /**< padding for alignment */
}
ndp250_dsp_image_annotation_t;
#endif

#endif
