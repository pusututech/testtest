/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file key tone
 */

#include <app_defines.h>
#include "audio_app.h"
#include "sys_wakelock.h"
#include "system_app.h"

#include <drivers/rtc.h>
#include "stdio.h"
#include <bt_manager.h>
#include <alarm_manager.h>
#include <sys_event_type.h>

#ifdef CONFIG_BT_CALL_APP
#include "btcall.h"
#endif

#ifdef CONFIG_BLUETOOTH
#include <bt_manager.h>
#include "btservice_api.h"
#endif

#define RECORD_TIMER_PERIOD 2
#define PLAY_TIMER_PERIOD 2
#define MICBYPASS_TIMER_PERIOD 2
#define RECORD_MAX_TIME 30*1000 /* 30 s */

t_audio_app audio_app;
static char cache_buffer[1024 * 4];
static char player_buffer[1024 * 4];
static char record_pcm_buffer[1024 * 8];
static char play_pcm_buffer[1024 * 8];
extern char record_file[50];

static void record_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg);
static void play_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg);
static void mic_bypass_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg);


/* Initializes the related variables. */
static void audio_app_init(t_audio_app *handle)
{
	handle->cache_buffer = cache_buffer;
	handle->cache_buffer_size = sizeof(cache_buffer);
	handle->player_buffer = player_buffer;
	handle->player_buffer_size = sizeof(player_buffer);
	handle->cur_vol = 4;
	handle->player_state = PLAYER_IDLE;
	thread_timer_init(&handle->record_timer, record_timer_handle, handle);
	thread_timer_init(&handle->play_timer, play_timer_handle, handle);
	thread_timer_init(&handle->mic_bypass_timer, mic_bypass_timer_handle, handle);
}

static void audio_app_exit(t_audio_app *handle)
{
	if(thread_timer_is_running(&handle->record_timer))
		thread_timer_stop(&handle->record_timer);
	if(thread_timer_is_running(&handle->play_timer))
		thread_timer_stop(&handle->play_timer);
	if(thread_timer_is_running(&handle->mic_bypass_timer))
		thread_timer_stop(&handle->mic_bypass_timer);
}

static uint8_t check_rtc_time_file(void)
{
	memset(record_file, 0, sizeof(record_file));
#ifdef CONFIG_RTC_ACTS
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	struct rtc_time time={0};

	if (!rtc)
		return -ENODEV;

	int ret = rtc_get_time(rtc, &time);

	if (ret) {
		SYS_LOG_ERR("get time error ret=%d\n", ret);
		return -1;
	}
	//sprintf(record_file,"/NOR:/record.mp3");
	//必须要加1900，默认是0-999年，默认100年+十位年份
	sprintf(record_file,"/NOR:/%d_%d_%d_%d_%d_%d.pcm",time.tm_year+1900,time.tm_mon,time.tm_mday,time.tm_hour,time.tm_min,time.tm_sec);
#else
	sprintf(record_file,"/NOR:/record.pcm");
#endif
	return 1;
}

/* Record timer handle function. */
static void record_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	t_audio_app *p_audio_app = (t_audio_app *)expiry_fn_arg;
	io_stream_t audio_stream;
	io_stream_t in_stream;
	io_stream_t out_stream;
	int ret;

	if (!p_audio_app || p_audio_app->player_state != PLAYER_RECORDING) {
		return;
	}

	audio_stream = p_audio_app->mic_recoder->audio_stream;
//	stream_attach(p_audio_app->mic_recoder->audio_stream,p_audio_app->mic_recoder->player_stream,MODE_IN);
	/* Read data from audio stream,and write to file. */
	if (stream_get_length(audio_stream) >= p_audio_app->cache_buffer_size) {
		
		ret = stream_read(audio_stream, p_audio_app->cache_buffer, p_audio_app->cache_buffer_size);
//		printk("record ret:%d\n\n",ret);
		if (ret > 0) {
			ret = fs_write(&p_audio_app->pcm_file, (void *)p_audio_app->cache_buffer, ret);
		}
	}
	
	in_stream = p_audio_app->mic_recoder->player_stream;
	out_stream = p_audio_app->player->audio_stream;
	/* Read data from input audio stream,and write to ouput audio stream. */
#if (record_sco==0)
	if (stream_get_space(out_stream) >= p_audio_app->player_buffer_size) {
		if (stream_get_length(in_stream) >= p_audio_app->player_buffer_size) {
			ret = stream_read(in_stream, p_audio_app->player_buffer, p_audio_app->player_buffer_size);
//			printk("player ret:%d\n\n",ret);
			if (ret > 0) {
				stream_write(out_stream, p_audio_app->player_buffer, ret);
			}
		}
	}
#elif(record_sco==1)

	if(stream_get_space(out_stream) >= p_audio_app->player_buffer_size){
		if(stream_get_length(in_stream) >= p_audio_app->player_buffer_size){
			ret = stream_read(in_stream, p_audio_app->player_buffer, p_audio_app->player_buffer_size);
			printk("player ret:%d\n\n",ret);
			if (ret > 0) {
				stream_write(out_stream, p_audio_app->player_buffer, ret);
			}
		}
	}
#endif
	// 录音最大时间
	//	/* stop record if timeout. */
	//	if (os_uptime_get_32() - p_audio_app->start_record_time > RECORD_MAX_TIME) {
	//		SYS_LOG_INF("The recording time has exceeded the maximum value,stop record...");
	//		record_stop();
	//	}
}

/* Record start function. */
static void app_record_start(t_audio_app *p_audio_app, const char *url)
{
	int ret;

//	_bt_call_sco_create_inputstream();

	if (!p_audio_app || p_audio_app->player_state != PLAYER_IDLE) {
		return;
	}
	sys_wake_lock(PARTIAL_WAKE_LOCK);//閿佷綇涓嶅厑璁镐紤鐪?
	ret = fs_open(&p_audio_app->pcm_file, url, FS_O_CREATE | FS_O_RDWR);
	if (ret) {
		SYS_LOG_ERR("file open failed %s !!", url);
		return;
	}
	
	p_audio_app->mic_recoder = mic_recorder_open(record_pcm_buffer, sizeof(record_pcm_buffer));
	if (!p_audio_app->mic_recoder) {
		goto err_exit;
	}


#if (record_sco==0)

	p_audio_app->player = pcm_player_open(play_pcm_buffer, sizeof(play_pcm_buffer));
	if (!p_audio_app->player) {
		return;
	}
	pcm_player_set_volume(p_audio_app->player,  p_audio_app->cur_vol);
	pcm_player_start(p_audio_app->player);
	
	stream_open(p_audio_app->mic_recoder->player_stream, MODE_IN_OUT);//分流数据流打开
	//分流到数据流p_audio_app->mic_recoder->player_stream
	stream_attach(p_audio_app->mic_recoder->audio_record->audio_stream,p_audio_app->mic_recoder->player_stream,MODE_IN);
#elif(record_sco==1)
	uint8_t codec_id = 0;

	codec_id = bt_manager_sco_get_codecid();

	sco_upload_stream_create(codec_id);
	stream_open(p_audio_app->player->audio_stream, MODE_IN_OUT | MODE_WRITE_BLOCK);
	
	bt_sco_start();
//	sco_upload_stream_open(p_audio_app->player->audio_stream, MODE_IN_OUT | MODE_WRITE_BLOCK);//通过蓝牙发送流

	stream_open(p_audio_app->mic_recoder->player_stream, MODE_IN_OUT);//分流数据流打开
	//分流到数据流p_audio_app->mic_recoder->player_stream
	stream_attach(p_audio_app->mic_recoder->audio_record->audio_stream,p_audio_app->mic_recoder->player_stream,MODE_IN);
#endif
	mic_recorder_start(p_audio_app->mic_recoder);

	thread_timer_start(&p_audio_app->record_timer, RECORD_TIMER_PERIOD, RECORD_TIMER_PERIOD);
//	thread_timer_start(&p_audio_app->mic_bypass_timer, MICBYPASS_TIMER_PERIOD, MICBYPASS_TIMER_PERIOD);
	p_audio_app->player_state = PLAYER_RECORDING;
	p_audio_app->start_record_time = os_uptime_get_32();
	
	return;
err_exit:
	fs_close(&p_audio_app->pcm_file);

}

static void app_record_stop(t_audio_app *p_audio_app)
{
	int ret;

	thread_timer_stop(&p_audio_app->record_timer);
//	thread_timer_stop(&p_audio_app->mic_bypass_timer);

#if (record_sco==0)
	pcm_player_stop(p_audio_app->player);
#elif(record_sco==1)
	bt_sco_stop();
#endif
	ret=mic_recorder_stop(p_audio_app->mic_recoder);
	if (ret) {
		goto err_exit;
	}
	p_audio_app->player_state = PLAYER_RECORDSTOP;
	sys_wake_unlock(PARTIAL_WAKE_LOCK);//涓嶉攣浣忓厑璁镐紤鐪?
	return;
err_exit:
	fs_close(&p_audio_app->pcm_file);

}

static void app_record_resume(t_audio_app *p_audio_app)
{
	int ret;
	thread_timer_restart(&p_audio_app->record_timer);
//	thread_timer_restart(&p_audio_app->mic_bypass_timer);

#if (record_sco==0)
	pcm_player_start(p_audio_app->player);
#elif(record_sco==1)
	bt_sco_start();
#endif

	ret=mic_recorder_start(p_audio_app->mic_recoder);

	if (ret) {
		goto err_exit;
	}
	p_audio_app->player_state = PLAYER_RECORDING;
	sys_wake_lock(PARTIAL_WAKE_LOCK);//閿佷綇涓嶅厑璁镐紤鐪?
	return;
err_exit:
	fs_close(&p_audio_app->pcm_file);

}

/* Record stop function. */
static void app_record_close(t_audio_app *p_audio_app)
{
	int file_offset;
	int file_size;

//	thread_timer_stop(&p_audio_app->mic_bypass_timer);
	thread_timer_stop(&p_audio_app->record_timer);

	mic_recorder_stop(p_audio_app->mic_recoder);
	mic_recorder_close(p_audio_app->mic_recoder);
	
#if (record_sco==0)
	pcm_player_stop(p_audio_app->player);
	pcm_player_close(p_audio_app->player);
#elif(record_sco==1)
//	if (p_audio_app->player->audio_stream) {
//		stream_close(p_audio_app->player->audio_stream);
//		stream_destroy(p_audio_app->player->audio_stream);
//		p_audio_app->player->audio_stream = NULL;
//	}
	bt_sco_stop();
#endif
	/* Save file's data.Truncate the file if it is smaller than before. */
	file_offset =  fs_tell(&p_audio_app->pcm_file);
	SYS_LOG_INF("file offset:%d", file_offset);
	fs_seek(&p_audio_app->pcm_file, 0, FS_SEEK_END);
	file_size =  fs_tell(&p_audio_app->pcm_file);
	SYS_LOG_INF("file size:%d", file_size);
	if (file_offset < file_size)
		fs_truncate(&p_audio_app->pcm_file, file_offset);
	fs_close(&p_audio_app->pcm_file);

	SYS_LOG_INF("record finished ----------\n");
	p_audio_app->player_state = PLAYER_IDLE;
	sys_wake_unlock(PARTIAL_WAKE_LOCK);//涓嶉攣浣忓厑璁镐紤鐪?
}

/* Play timer handle function. */
static void play_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	t_audio_app *p_audio_app = (t_audio_app *)expiry_fn_arg;
	io_stream_t audio_stream;
	int ret;

	if (!p_audio_app || p_audio_app->player_state != PLAYER_PLAYING) {
		return;
	}

	audio_stream = p_audio_app->player->audio_stream;
	/* Read data from file,and write to audio stream.
	 * If read to the end of file or exception occurs,stop playback.
	 */
	if (stream_get_space(audio_stream) >= p_audio_app->cache_buffer_size) {
		ret = fs_read(&p_audio_app->pcm_file, (void *)p_audio_app->cache_buffer, p_audio_app->cache_buffer_size);
		if (ret > 0) {
			stream_write(audio_stream, p_audio_app->cache_buffer, ret);
		} else {
			play_stop();
		}
	}
}
/* Play start function. */
static void app_play_start(t_audio_app *p_audio_app, const char *url)
{
	int ret;

	if (!p_audio_app || p_audio_app->player_state != PLAYER_IDLE) {
		return;
	}

	ret = fs_open(&p_audio_app->pcm_file, url, FS_O_READ);
	if (ret) {
		SYS_LOG_ERR("file open failed %s !!\n", url);
		return;
	}

	p_audio_app->player = pcm_player_open(play_pcm_buffer, sizeof(play_pcm_buffer));
	if (!p_audio_app->player) {
		goto err_exit;
	}

	pcm_player_set_volume(p_audio_app->player,  p_audio_app->cur_vol);
	ret = pcm_player_start(p_audio_app->player);
	if (ret) {
		goto err_exit;
	}

	thread_timer_start(&p_audio_app->play_timer, PLAY_TIMER_PERIOD, PLAY_TIMER_PERIOD);
	p_audio_app->player_state = PLAYER_PLAYING;
	return;

err_exit:
	fs_close(&p_audio_app->pcm_file);
}

/* Play stop function. */
static void app_play_stop(t_audio_app *p_audio_app)
{
	thread_timer_stop(&p_audio_app->play_timer);
	pcm_player_stop(p_audio_app->player);
	pcm_player_close(p_audio_app->player);
	fs_close(&p_audio_app->pcm_file);
	p_audio_app->player_state = PLAYER_IDLE;
}

/* mic_bypass handle function. */
static void mic_bypass_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	t_audio_app *p_audio_app = (t_audio_app *)expiry_fn_arg;
	io_stream_t in_stream;
	io_stream_t out_stream;
	int ret;

	if (!p_audio_app || ((p_audio_app->player_state != PLAYER_MIC_BYPASS)&&(p_audio_app->player_state != PLAYER_RECORDING))) {
		return;
	}

	in_stream = p_audio_app->mic_recoder->audio_stream;
	out_stream = p_audio_app->player->audio_stream;
	/* Read data from input audio stream,and write to ouput audio stream. */
	if (stream_get_space(out_stream) >= p_audio_app->player_buffer_size) {
		if (stream_get_length(in_stream) >= p_audio_app->player_buffer_size) {
			ret = stream_read(in_stream, p_audio_app->player_buffer, p_audio_app->player_buffer_size);
			if (ret > 0) {
				stream_write(out_stream, p_audio_app->player_buffer, ret);
			}
		}
	}
}

/* mic_bypass start function. */
static void app_mic_bypass_start(t_audio_app *p_audio_app)
{
	if (!p_audio_app || p_audio_app->player_state != PLAYER_IDLE) {
		return;
	}

	p_audio_app->mic_recoder = mic_recorder_open(record_pcm_buffer, sizeof(record_pcm_buffer));
	if (!p_audio_app->mic_recoder) {
		return;
	}

	p_audio_app->player = pcm_player_open(play_pcm_buffer, sizeof(play_pcm_buffer));
	if (!p_audio_app->player) {
		return;
	}

	mic_recorder_start(p_audio_app->mic_recoder);
	pcm_player_set_volume(p_audio_app->player,  p_audio_app->cur_vol);
	pcm_player_start(p_audio_app->player);
	thread_timer_start(&p_audio_app->mic_bypass_timer, MICBYPASS_TIMER_PERIOD, MICBYPASS_TIMER_PERIOD);
	p_audio_app->player_state = PLAYER_MIC_BYPASS;
}

/* mic_bypass stop function. */
static void app_mic_bypass_stop(t_audio_app *p_audio_app)
{
	thread_timer_stop(&p_audio_app->mic_bypass_timer);
	pcm_player_stop(p_audio_app->player);
	pcm_player_close(p_audio_app->player);
	mic_recorder_stop(p_audio_app->mic_recoder);
	mic_recorder_close(p_audio_app->mic_recoder);
	p_audio_app->player_state = PLAYER_IDLE;
}
void record_start(void)
{
	struct app_msg msg = {0};
	check_rtc_time_file();
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = RECORD_START;
	msg.ptr = record_file;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void record_stop(void)
{
	struct app_msg msg = {0};
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = RECORD_STOP;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void record_resume(void)
{
	struct app_msg msg = {0};
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = RECORD_RESUME;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void record_close(void)
{
	struct app_msg msg = {0};
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = RECORD_CLOSE;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void play_start(void)
{
	struct app_msg msg = {0};
	check_rtc_time_file();
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = PLAY_START;
	msg.ptr = record_file;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void play_stop(void)
{
	struct app_msg msg = {0};
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = PLAY_STOP;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void mic_bypass_start(void)
{
	struct app_msg msg = {0};
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = MIC_BYPASS_START;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}
void mic_bypass_stop(void)
{
	struct app_msg msg = {0};
	msg.type=MSG_AUDIO_APP_EVENT;
	msg.cmd = MIC_BYPASS_STOP;
	send_async_msg(APP_ID_AUDIO_APP, &msg);
}

static void audio_app_key_event_pro(struct app_msg msg)
{
	t_audio_app *p_audio_app = &audio_app;

	switch (msg.value&KEY_TYPE_ALL) {
	case KEY_TYPE_SHORT_UP://�̰��ͷ�
		switch (msg.value&~KEY_TYPE_ALL)
		{
			case KEY_POWER:


				if(p_audio_app->player_state==PLAYER_RECORDING||p_audio_app->player_state==PLAYER_RECORDSTOP)
				{
					record_close();//关闭录音
				}
				else if(p_audio_app->player_state==PLAYER_IDLE)
				{
					record_start();//开始录音
				}
			break;
			
			case KEY_TBD:
				if(p_audio_app->player_state==PLAYER_RECORDING)
				{
					record_stop();//暂停录音
				}
				else if(p_audio_app->player_state==PLAYER_RECORDSTOP)
				{
					record_resume();//恢复录音
				}
			break;


////测试用，开始hfp
//			case KEY_POWER:
//
//					btcall_accept_call();
//			break;
//			
//			case KEY_TBD:
//				/* start siri process */
//				msg.cmd = MSG_BT_SIRI_START;
//				break;
//
//			break;
		}
		break;
	case KEY_TYPE_LONG6S:
		switch (msg.value&~KEY_TYPE_ALL){
			case KEY_POWER:
				{
					struct app_msg msg_s={0};
					msg_s.type = MSG_POWER_OFF;
					send_async_msg("main", &msg_s);
				}
			break;
		}
		break;
	}
}
static void audio_app_event_pro(struct app_msg msg)
{
	t_audio_app *p_audio_app = &audio_app;

	switch (msg.cmd) {
		case MSG_AUDIO_APP_KEY_EVENT://按键
			audio_app_key_event_pro(msg);
			break;
		
		case RECORD_START://录音功能
			app_record_start(p_audio_app,(const char *)msg.ptr);
			break;
		
		case RECORD_STOP:
			app_record_stop(p_audio_app);
			break;
		
		case RECORD_RESUME:
			app_record_resume(p_audio_app);
			break;
			
		case RECORD_CLOSE:
			app_record_close(p_audio_app);
			break;
		
		case PLAY_START:
			app_play_start(p_audio_app,(const char *)msg.ptr);
			break;
		
		case PLAY_STOP:
			app_play_stop(p_audio_app);
			break;
		
		case MIC_BYPASS_START:
			app_mic_bypass_start(p_audio_app);
			break;
		
		case MIC_BYPASS_STOP:
			app_mic_bypass_stop(p_audio_app);
			break;

		default:
			break;
	}
}

//#define APP_TEST 0
#ifdef APP_TEST
struct k_delayed_work test_work;
static void test_process(struct k_work *work)
{
	t_audio_app *p_audio_app = &audio_app;
	printk("state:%d\n\n\n",p_audio_app->player_state);
	k_delayed_work_submit(&test_work, K_MSEC(500));
}
#endif
static void audio_app_task(void *p1, void *p2, void *p3)
{
	t_audio_app *p_audio_app = &audio_app;
	struct app_msg msg = {0};
	bool terminaltion = false;

	audio_app_init(p_audio_app);
#ifdef CONFIG_BT_CALL_APP
	btcall_proc_start();//btcall_init
#endif

#ifdef APP_TEST
	k_delayed_work_init(&test_work, test_process);
	k_delayed_work_submit(&test_work, K_MSEC(500));
#endif
	while (!terminaltion){
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			SYS_LOG_INF("audio_app type %d, value %d\n",msg.type, msg.value);
			switch (msg.type)
			{
				case MSG_EXIT_APP:
					#ifdef CONFIG_BT_CALL_APP
						btcall_proc_exit();
					#endif
					audio_app_exit(p_audio_app);
					terminaltion = true;
					break;
				case MSG_AUDIO_APP_EVENT:
					audio_app_event_pro(msg);
					break;
				case MSG_BT_EVENT:
				#ifdef CONFIG_BT_CALL_APP
					btcall_bt_event_proc(&msg);
				#endif
					break;
				case MSG_INPUT_EVENT:
				#ifdef CONFIG_BT_CALL_APP
					btcall_input_event_proc(&msg);
				#endif
					break;
				case MSG_TTS_EVENT:
//					btcall_tts_event_proc(&msg);
					break;
				case MSG_BT_MGR_EVENT://设置rct时间
					switch (msg.cmd) {
						case BT_MAP_SET_TIME_EVENT:
//							alarm_manager_set_time((struct rtc_time *)msg.ptr);
							break;
					}
					break;
			}
			if (msg.callback != NULL)
				msg.callback(&msg, 0, NULL);
		}
		thread_timer_handle_expired();
	}
}
APP_DEFINE(audio_app, share_stack_area, sizeof(share_stack_area),
		CONFIG_APP_PRIORITY, DEFAULT_APP | FOREGROUND_APP, NULL, NULL, NULL,
	   audio_app_task, NULL);


