#ifndef __AUDIO_RECORD_T_H__
#define __AUDIO_RECORD_T_H__

#include <os_common_api.h>
#include <audio_system.h>
#include <media_player.h>
#include <buffer_stream.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <tts_manager.h>
#include <audio_track.h>
#include <fs/fs.h>
#include <stream.h>
#include <srv_manager.h>
#include <mic_recorder.h>


#define record_sco -1

enum AUDIO_APP_STATE {
	PLAYER_IDLE,
	PLAYER_RECORDING,
	PLAYER_RECORDSTOP,
	PLAYER_PLAYING,
	PLAYER_MIC_BYPASS,
};

typedef struct {
	/* common */
	struct fs_file_t pcm_file;
	char *cache_buffer;
	int cache_buffer_size;
	char *player_buffer;
	int player_buffer_size;
	/* recorder */
	t_mic_recorder *mic_recoder;
	struct thread_timer record_timer;

} t_audio_record;
void audio_record_t_init(t_audio_record *handle);

void audio_record_t_exit(t_audio_record *handle);

uint8_t audio_record_t_start(t_audio_record *p_audio_record, const char *url);


uint8_t audio_record_t_stop(t_audio_record *p_audio_record);
uint8_t audio_record_t_pause(t_audio_record *p_audio_record);
uint8_t audio_record_t_resume(t_audio_record *p_audio_record);

uint8_t audio_record_t_close(t_audio_record *p_audio_app);


#endif

