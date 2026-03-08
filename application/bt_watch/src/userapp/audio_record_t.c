/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file key tone
 */

#include <app_defines.h>
#include "audio_record_t.h"
#include "sys_wakelock.h"
#include "system_app.h"

#include <drivers/rtc.h>
#include "stdio.h"
#include <bt_manager.h>
#include <alarm_manager.h>
#include <sys_event_type.h>
#include "noise_cancel.h"
#include "mic_recorder.h"
#include "userapp.h"
#define RECORD_TIMER_PERIOD 2


static char cache_buffer[1024 * 4];
static char player_buffer[1024 * 4];
static char record_pcm_buffer[1024 * 8];
extern char record_file[124+13];

/* Record timer handle function. */
static void record_t_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	t_media_processor *processor = get_processor_struct();

	t_audio_record *p_audio_record = &processor->p_audio_record;

	io_stream_t audio_stream;
	int ret;

	if (!p_audio_record ) {
		return;
	}

	audio_stream = p_audio_record->mic_recoder->audio_stream;
//	stream_attach(p_audio_app->mic_recoder->audio_stream,p_audio_app->mic_recoder->player_stream,MODE_IN);
	/* Read data from audio stream,and write to file. */
	if (stream_get_length(audio_stream) >= p_audio_record->cache_buffer_size) {
		
		ret = stream_read(audio_stream, p_audio_record->cache_buffer, p_audio_record->cache_buffer_size);
		if (ret > 0) {
			ret = fs_write(&p_audio_record->pcm_file, (void *)p_audio_record->cache_buffer, ret);
		}
	}

	/* stop record if timeout. */
	if (os_uptime_get_32() - processor->start_record_time > processor->max_record_time) {
		SYS_LOG_INF("The recording time has exceeded the maximum value,stop record...");
//		record_close();
		nc_stop();

	}
}

void audio_record_t_init(t_audio_record *handle)
{
	handle->cache_buffer = cache_buffer;
	handle->cache_buffer_size = sizeof(cache_buffer);
	handle->player_buffer = player_buffer;
	handle->player_buffer_size = sizeof(player_buffer);
	thread_timer_init(&handle->record_timer, record_t_timer_handle, NULL);

}

void audio_record_t_exit(t_audio_record *handle)
{
	if(thread_timer_is_running(&handle->record_timer))
		thread_timer_stop(&handle->record_timer);
}

uint8_t audio_record_t_start(t_audio_record *p_audio_record, const char *url)
{
	int ret;
	t_media_processor *processor = get_processor_struct();
	
//	_bt_call_sco_create_inputstream();

	if (!p_audio_record ) {
		return 0;
	}

	ret = fs_open(&p_audio_record->pcm_file, url, FS_O_CREATE | FS_O_RDWR);
	if (ret) {
		SYS_LOG_ERR("file open failed %s !!", url);
		return 0;
	}
	
	p_audio_record->mic_recoder = mic_recorder_open(record_pcm_buffer, sizeof(record_pcm_buffer));
	if (!p_audio_record->mic_recoder) {
		goto err_exit;
	}
	
	ret = open_audio_ble_stream();

	if (!ret) {
		SYS_LOG_ERR("open_audio_ble_stream failed:%d\n",ret);
		goto err_exit;
	}

	stream_attach(p_audio_record->mic_recoder->audio_record->audio_stream,processor->record_stream,MODE_IN);

	mic_recorder_start(p_audio_record->mic_recoder);
	
	thread_timer_start(&p_audio_record->record_timer, RECORD_TIMER_PERIOD, RECORD_TIMER_PERIOD);
//	thread_timer_start(&p_audio_app->mic_bypass_timer, MICBYPASS_TIMER_PERIOD, MICBYPASS_TIMER_PERIOD);
	processor->start_record_time = os_uptime_get_32();
	
	return 1;
err_exit:
	fs_close(&p_audio_record->pcm_file);
	
	if(p_audio_record->mic_recoder)
	mic_recorder_close(p_audio_record->mic_recoder);

	return 0;
}

uint8_t audio_record_t_stop(t_audio_record *p_audio_record)
{
	int ret;

	thread_timer_stop(&p_audio_record->record_timer);

	ret=mic_recorder_stop(p_audio_record->mic_recoder);
	if (ret) {
		goto err_exit;
	}
	return 1;
err_exit:
	fs_close(&p_audio_record->pcm_file);

	return 0;
}

uint8_t audio_record_t_pause(t_audio_record *p_audio_record)
{
	int ret;

	// thread_timer_stop(&p_audio_record->record_timer);

	ret=mic_recorder_pause(p_audio_record->mic_recoder);
	if (ret) {
		goto err_exit;
	}
	return 1;
err_exit:
	fs_close(&p_audio_record->pcm_file);

	return 0;
}

uint8_t audio_record_t_resume(t_audio_record *p_audio_record)
{
	int ret;
	// thread_timer_restart(&p_audio_record->record_timer);
//	thread_timer_restart(&p_audio_app->mic_bypass_timer);

	ret=mic_recorder_resume(p_audio_record->mic_recoder);

	if (ret) {
		goto err_exit;
	}
	return 1;
err_exit:
	fs_close(&p_audio_record->pcm_file);
	return 0;
}

/* Record stop function. */
uint8_t audio_record_t_close(t_audio_record *p_audio_record)
{
	int file_offset;
	int file_size;

//	thread_timer_stop(&p_audio_app->mic_bypass_timer);
//	thread_timer_stop(&p_audio_record->record_timer);
//
//	mic_recorder_stop(p_audio_record->mic_recoder);
	mic_recorder_close(p_audio_record->mic_recoder);
	
	/* Save file's data.Truncate the file if it is smaller than before. */
	file_offset =  fs_tell(&p_audio_record->pcm_file);
	SYS_LOG_INF("file offset:%d", file_offset);
	fs_seek(&p_audio_record->pcm_file, 0, FS_SEEK_END);
	file_size =  fs_tell(&p_audio_record->pcm_file);
	SYS_LOG_INF("file size:%d", file_size);
	if (file_offset < file_size)
		fs_truncate(&p_audio_record->pcm_file, file_offset);
	fs_close(&p_audio_record->pcm_file);

	SYS_LOG_INF("record finished ----------\n");
	//sys_wake_unlock(PARTIAL_WAKE_LOCK);//不锁住允许休�?

	return 1;
}
