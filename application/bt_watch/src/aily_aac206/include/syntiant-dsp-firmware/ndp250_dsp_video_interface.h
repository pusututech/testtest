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

#ifndef NDP250_DSP_VIDEO_INTERFACE_H_
#define NDP250_DSP_VIDEO_INTERFACE_H_

#define VIDEO_INTERFACE_COUNT         2
#define VIDEO_PORT_COUNT              2
typedef struct {
    uint16_t vert_size;
    uint16_t horz_size;
    uint16_t crop_vert_size;
    uint16_t crop_horz_size;
    uint16_t crop_center_vert;
    uint16_t crop_center_horz;
    uint16_t scaled_vert_size;
    uint16_t scaled_horz_size;
    uint8_t output_format;
    uint8_t max_burst;
    uint8_t interrupt_type;
    uint8_t sensor_id;
    uint8_t use_jpeg_encoder;
    uint8_t q_factor;
    uint8_t padding[2];
} ndp250_dsp_fw_video_config_t;

#endif
