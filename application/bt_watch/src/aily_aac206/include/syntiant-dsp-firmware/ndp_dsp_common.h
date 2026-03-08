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


#include <syntiant-dsp-firmware/ndp120_dsp_flow.h>

#ifdef NDP250
#include <syntiant-dsp-firmware/ndp250_dsp_video_interface.h>
#include <syntiant-dsp-firmware/ndp250_dsp_algo_interface.h>
#include <syntiant-dsp-firmware/ndp250_dsp_dnn.h>
#include <syntiant-dsp-firmware/ndp250_dsp_flow.h>
#endif

#include <syntiant-dsp-firmware/ndp120_dsp_fifo.h>
#include <syntiant-dsp-firmware/ndp120_dsp_memory.h>
#include <syntiant-dsp-firmware/ndp120_dsp_algo_interface.h>
#include <syntiant-dsp-firmware/ndp120_dsp_audio_sync.h>
#include <syntiant-dsp-firmware/ndp_serial.h>
#include <syntiant-dsp-firmware/ndp120_serial.h>

#ifdef NDP250
#define ndp_dsp_flow_setup_t  ndp250_dsp_flow_setup_t
#define ndp_dsp_data_flow_setup_t ndp250_dsp_data_flow_setup_t
#define ndp_dsp_data_flow_rule_t  ndp250_dsp_data_flow_rule_t
#define ndp_dsp_algo_config_t ndp250_dsp_algo_config_t
#else
#define ndp_dsp_flow_setup_t  ndp120_dsp_flow_setup_t
#define ndp_dsp_data_flow_setup_t ndp120_dsp_data_flow_setup_t
#define ndp_dsp_data_flow_rule_t  ndp120_dsp_data_flow_rule_t
#define ndp_dsp_algo_config_t ndp120_dsp_algo_config_t
#endif

