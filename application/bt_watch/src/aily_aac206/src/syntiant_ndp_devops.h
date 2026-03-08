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

#ifndef _SYNTIANT_NDP_DEVOPS_H_
#define _SYNTIANT_NDP_DEVOPS_H_

#ifdef __cplusplus
extern "C" {
#endif

struct syntiant_ndp_device_s;

struct syntiant_ndp_dev_fn_s {
  int (*get_main_clk_freq) (struct syntiant_ndp_device_s *, uint32_t *);
  int (*config_i2s_no_sync) (struct syntiant_ndp_device_s *, void *);
  int (*config_i2c) (struct syntiant_ndp_device_s *,
                              void *);
  int (*config_clk_xtal) (struct syntiant_ndp_device_s *,
                          syntiant_ndp120_config_clk_xtal_t *);
  int (*config_clk_fll) (struct syntiant_ndp_device_s *,
                        syntiant_ndp120_config_clk_fll_t *);
  int (*config_clk_pll) (struct syntiant_ndp_device_s *,
                        void *);
  int (*config_clk_src) (struct syntiant_ndp_device_s *,
                        void *);
};

int syntiant_ndp120_dev_init(struct syntiant_ndp_device_s *ndp,
                     enum syntiant_ndp_init_mode_e init_mode);

#ifdef __cplusplus
}
#endif

#endif /* _SYNTIANT_NDP_DEVOPS_H_ */
