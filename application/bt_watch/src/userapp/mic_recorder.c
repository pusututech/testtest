#include <os_common_api.h>
#include <audio_system.h>
#include <buffer_stream.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <audio_track.h>
#include <audio_record.h>
#include <ringbuff_stream.h>
#include <stream.h>
#include "mic_recorder.h"
#include <soc_dsp.h>
#include "noise_cancel.h"
#define TEST_SAMPLE_RATE 16
extern int board_audio_device_set_digital_mapping(uint8_t ch0, uint8_t ch1);
t_mic_recorder *mic_recorder_open(char *record_buffer, int record_buffer_size)
{
	t_media_processor *processor = get_processor_struct();
	uint8_t rate=16;
	uint8_t bit=AUDIO_FORMAT_PCM_16_BIT;
	/* Start audio record. */
	if(processor->user_mode>=2){
		board_audio_device_set_digital_mapping(0xFF, 0xFF);
	}else if(processor->user_mode==1||processor->user_mode==0){
		printk("mic_recorder_start:(0xFF, 0x00);\n");
		board_audio_device_set_digital_mapping(0xFF, 0x00);
	}
	dsp_powergate_enable();
	t_mic_recorder *handle = mem_malloc(sizeof(t_mic_recorder));
	handle->ringbuf_audio_input = acts_ringbuf_init_ext(record_buffer, record_buffer_size);
	if (!handle->ringbuf_audio_input) {
		goto err_exit;
	}
	switch (processor->user_encode)
	{
	case 1:
		rate=32;
		bit=AUDIO_FORMAT_PCM_16_BIT;
		break;
	case 2:
		rate=32;
		bit=AUDIO_FORMAT_PCM_32_BIT;
		break;
	case 3:
		rate=48;
		bit=AUDIO_FORMAT_PCM_16_BIT;
		break;
	case 4:
		rate=48;
		bit=AUDIO_FORMAT_PCM_32_BIT;
		break;
	default:
		rate=16;
		bit=AUDIO_FORMAT_PCM_16_BIT;
		break;
	}
	/* Create an audio recorder using the setting param. */
	handle->audio_record = audio_record_create(AUDIO_STREAM_MIC_IN, rate, rate,
	bit, AUDIO_MODE_STEREO, (void *)handle->ringbuf_audio_input);
	if (!handle->audio_record) {
		goto err_exit;
	}
	
#if (record_sco==0||record_sco==1)
		handle->player_stream=ringbuff_stream_create((void *)handle->ringbuf_audio_input);//��������
#endif
	/* Get audio stream for data processing. */
	handle->audio_stream = audio_record_get_stream(handle->audio_record);

//	handle->player_stream = audio_record_get_stream(handle->audio_record);
	if (!handle->audio_stream) {
		goto err_exit;
	}

	return handle;

err_exit:
	if (handle->audio_record) {
		audio_record_destory(handle->audio_record);
	}

	if (handle)
		mem_free(handle);

	return NULL;
}

int mic_recorder_close(t_mic_recorder *handle)
{	
	if (!handle || !handle->audio_record) {
		return -1;
	}

	audio_record_destory(handle->audio_record);
	handle->audio_record = NULL;

	if (handle->ringbuf_audio_input)
		acts_ringbuf_destroy_ext(handle->ringbuf_audio_input);

	return 0;
}

int mic_recorder_start(t_mic_recorder *handle)
{
	if (!handle) {
		return -1;
	}
	/* Start audio record. */
	return audio_record_start(handle->audio_record);
}

int mic_recorder_stop(t_mic_recorder *handle)
{
	if (!handle) {
		return -1;
	}
	/* Stop audio record. */
	return audio_record_stop(handle->audio_record);
}
int mic_recorder_pause(t_mic_recorder *handle)
{
	if (!handle) {
		return -1;
	}
	/* Stop audio record. */
	return audio_record_pause(handle->audio_record);
}

int mic_recorder_resume(t_mic_recorder *handle)
{
	if (!handle) {
		return -1;
	}
	/* Stop audio record. */
	return audio_record_resume(handle->audio_record);
}

int mic_recorder_set_gain(t_mic_recorder *handle,int volume){
	if (!handle) {
		return -1;
	}
	return audio_record_set_volume(handle->audio_record,volume);
}