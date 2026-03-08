#ifndef _SYNTIANT_NDP250_CONFIG_H_
#define _SYNTIANT_NDP250_CONFIG_H_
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

#include <syntiant_ilib/syntiant_ndp250.h>

#define NDP250_FLASHBOOT_OPEN_RAM_MATCH_RESULTS (0x20016800U - 0x80)

int syntiant_ndp250_get_main_clk_freq_no_sync(
    struct syntiant_ndp_device_s *ndp, uint32_t *freq);

int
syntiant_ndp250_config_clk_misc_no_sync(
    struct syntiant_ndp_device_s *ndp,
    syntiant_ndp250_config_clk_misc_t *config);

int
syntiant_ndp250_config_clk_pll_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg);

int
syntiant_ndp250_config_clk_src_all_no_sync(
    struct syntiant_ndp_device_s *ndp, void *cfg);

int syntiant_ndp250_config_i2s_no_sync(
    struct syntiant_ndp_device_s *ndp, void *config);

#endif
