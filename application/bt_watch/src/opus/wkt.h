/*
 * Copyright (c) 2020 Jiaxing Smartcores Co., Ltd.
 *
 * SPDX-License-Identifier: all rights reserved
 */

/**
 * @file
 * @brief walkie talkie function.
*/
#ifndef _WKT_APP_H
#define _WKT_APP_H
#include "zephyr/types.h"

#define one_pice_pcm_len 1280//640//1280//2560//3840//6400//1920
#define one_pice_enc_len one_pice_pcm_len/16
enum{
	opus_status_idle=0,
	opus_status_encoder_ready=1,
	opus_status_encoding=2,
	opus_status_decoder_ready=3,
	opus_status_decoding=4,
};
	
enum{
	opus_do_nothing=0,
	opus_do_encoder_init=1,
	opus_do_encode=2,
	opus_do_encoder_destory=3,	
	opus_do_decoder_init=4,
	opus_do_decode=5,
	opus_do_decoder_destory=6,
};


void wkt_voice_with_ble_task_start(void);
void ta202_write(void);
void stop_to_write(void);
void fs_part_write(void);
#endif  // _USOUND_APP_H

