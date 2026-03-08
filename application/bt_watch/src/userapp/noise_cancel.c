#include <os_common_api.h>
#include <stdio.h>
#include <string.h>
#include <file_stream.h>
#include <stream.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_track.h>
#include <audio_record.h>
#include <ringbuff_stream.h>
#include <ringbuff_stream_out.h>
#include <file_stream.h>
#include "noise_cancel.h"
#ifdef CONFIG_BT_MANAGER
#include "bt_manager.h"
#endif
#include <property_manager.h>
#include <sus.h>
#include "sys_wakelock.h"
#include <sys_manager.h>
#include "hotplug_manager.h"
#include "audio_record_t.h"
#include "wkt.h"
#include <kernel.h>
#include "sys_clock.h"
#include <userapp.h>
#include "userapp_view.h"
#include "ff.h"
#include <drivers/rtc.h>
#include "mcu_ta202.h"
#include "app_buttons.h"
#include "record_thread.h"
#include "user_app_led.h"
#include <dvfs.h>
#include "factory_mode.h"
#ifdef CONFIG_USER_AES_256_GCM
#include "aes_256_gcm.h"
static char encrypt_ring_buf[one_pice_pcm_len];
#endif
#define record_from_media	1
extern void stop_202_spi(void);	
extern void wkt_stream_sem_give(u8_t sth);
extern const char *k_thread_state_str(k_tid_t thread_id);
extern char record_file[124+13];
extern bool bat_power_flag;
extern void send_data_to_app(uint8_t *data, uint16_t length);
extern int nvram_config_get(const char *name, void *data, int max_len);
extern int nvram_config_get_factory(const char *name, void *data, int max_len);
extern int nvram_config_set_factory(const char *name, const void *data, int len);
extern io_stream_t ble_stream_create(void *param);
extern int nvram_config_set(const char *name, const void *data, int len);
extern const struct device *g_spi_acts_dev;
static char audio_uploader_ring_buf[UPLOADER_RING_BUF_LEN];
static char record_pcm_buffer[RECORD_PCM_BUF_LEN];
t_media_processor nc_processor;
static char opus_ring_buf[1000 * 129];
static char sign_txt_buf[1024*5],sign_txt_buf2[1024*5];
struct media_processor* get_processor_struct(void)
{
	return &nc_processor;
}

static void delay_set_file_send_callback(struct k_work *work)
{
	t_media_processor *processor = get_processor_struct();
	printk("send file start !\n");
	app_hr_timer_state(USER_HRTIMER_STOP);
	if(processor->record_send_file_state==0){
		dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "audio");
		processor->record_send_file_state=1;
		printk("processor->record_send_file_state =1,resion 2\n");
	}
}
static void rtc_dealy_poweroff(const void *cb_data){
	printk("stavvttttt\n\n\n\n\n\n");
}
int create_open_ta202_spi_record_in_out(void){//SPI数据出口选择，为兼容ATS3089直采录音框架而创建的TA202兼容接口
	t_media_processor *processor = get_processor_struct();
	int ret = 0;	
	// processor->p_audio_record.mic_recoder->audio_stream=NULL;
	// printk("create_open_ta202_spi_record_in_out:%p\n",processor->p_audio_record.mic_recoder->audio_stream);
	// processor->p_audio_record.mic_recoder->audio_stream = ringbuff_stream_create_ext(record_pcm_buffer, RECORD_PCM_BUF_LEN);

	processor->spi_pcm_stream = ringbuff_stream_create_ext(record_pcm_buffer, RECORD_PCM_BUF_LEN);
	if(processor->spi_pcm_stream == NULL){
		printk("ringbuff_stream_create_ext file\n");
		// stream_destroy(processor->spi_pcm_stream);
		return -1;
	}
	else{
		printk("ringbuff_stream_create_ext OK\n");
	}

	ret = stream_open(processor->spi_pcm_stream,MODE_IN_OUT);
	if (ret) 
	{
		printk("err:%d\n\n",ret);
		// stream_destroy(processor->spi_pcm_stream);
		return -1;
	}
	return 0;
}
u8_t open_audio_ble_stream(void)
{
	u8_t ret = 0;
	t_media_processor *processor = get_processor_struct();
	processor->record_stream = ringbuff_stream_create_ext(audio_uploader_ring_buf, UPLOADER_RING_BUF_LEN);
	if(processor->record_stream == NULL)
		printk("ringbuff_stream_create_ext FAIL\n");
	else
		printk("ringbuff_stream_create_ext OK\n");
	ret = stream_open(processor->record_stream,MODE_IN_OUT);
	if (ret) 
	{
		printk("err:%d\n\n",ret);
		stream_destroy(processor->record_stream);
		return ret;
	}
	return 1;
}

#ifdef record_from_media 
	void close_stream(io_stream_t stream)
	{
		if (stream) {
			stream_close(stream);
			stream_destroy(stream);
		}
	}
	io_stream_t open_file_stream(const char *url, int mode)
	{
		// t_media_processor *processor = get_processor_struct();
		// if(processor->uploader_state){
		// 	return NULL;
		// }
		io_stream_t stream = file_stream_create((void *)url);
		if (!stream){
			printk("file_stream_create :%s\n",url);
			return NULL;
		}
		if (stream_open(stream, mode)) {
			printk("file_stream_open :%s\n",url);
			stream_destroy(stream);
			return NULL;
		}
		return stream;
	}
#endif
/*
 * ==============================================================================
 * 录音启动核心函数 - 多源录音系统入口点
 * ==============================================================================
 *
 * 功能描述:
 * - 这是录音卡项目的真正录音启动函数，是多种录音源的统一入口
 * - 根据配置模式选择AAC206芯片录音或ATS3089主控直采录音
 * - 初始化完整的录音数据链路：硬件采集 -> 数据缓冲 -> Opus编码 -> 存储
 *
 * 录音源选择逻辑:
 * - 模式0x01/0x10: AAC206/TA202芯片(低功耗Syntiant芯片)
 * - 模式0x11: ATS3089主控直采(内置ADC)
 *
 * 完整调用链:
 * 蓝牙命令START_RECORD -> ble_cmd_proc() -> nc_start() -> noise_cancel_start() -> 实际的mic_recorder_start()
 *                                                                                      ↑
 *                                                                        真正的录音启动发生在这里
 *
 * 数据流创建:
 * 硬件采集 -> record_stream(PPCM缓冲) -> opus_stream(编码缓冲) -> encrypt_stream(加密缓冲) -> enc_out_stream(文件存储)
 *
 * @param saved_url: 录音文件保存路径和名称
 * @return: 1=启动成功, 0=启动失败
 */
uint8_t noise_cancel_start(const char *saved_url)
{
#ifdef record_from_audio 
	t_media_processor *processor = get_processor_struct();
	if(processor->record_send_file_state) return 0;
	char file[124+13];
	sprintf(file,"/SD:/record%s",saved_url);//录音存储文件路径

	printk("audio in \n\n");
	return audio_record_t_start(&processor->p_audio_record,file);
#endif
#ifdef record_from_media
	t_media_processor *processor = get_processor_struct();
	// struct app_msg msgs={0};
	if(thread_timer_is_running(&processor->power_off)){
		return 0;
	}
	if(processor->ota_state_falg){return 0;}
	if(processor->report_ble_test!=0){return 0;}
	if((!processor->ble_conected)&&(!processor->ble_subscribe_flag)){processor->record_mode_falg=0x01;}
	// if(processor->ble_mac_ctl[0]==0){return 0;}
	if(processor->record_mode_falg!=0x01){//三种模式，01，本地录音休眠，10本地录音，上传不休眠，11实时转写，不休眠
		sys_wake_lock(FULL_WAKE_LOCK);
	}

	/* 
	 * =============================================================================
	 * 录音模式检查和唤醒锁管理
	 * =============================================================================
	 *
	 * 录音模式说明:
	 * - 0x01: AAC206录音 + 休眠省电模式 (蓝牙断开时默认使用此模式)
	 * - 0x10: AAC206录音 + 持续上传模式,不眠不休 
	 * - 0x11: 主控直采录音 + 实时转写模式
	 * 
	 * 唤醒锁策略:
	 * - 模式0x01: 允许休眠,省电优先
	 * - 模式0x10/0x11: 申请唤醒锁,保持活跃状态
	 */
	//DJV15如果是本地录音，但是连接了蓝牙，而且开启了数据上传，也开启设备唤醒锁
	// if(processor->record_mode_falg!=0x11){
	// 	read_write_mcu_register(0);
	// }
	// else{
	// 	read_write_mcu_register(1);
	// }
	// if(processor->usb_safe_state){
	// 	if(hotplug_manager_get_state(HOTPLUG_USB_DEVICE)!=HOTPLUG_OUT){
	// 		msgs.type= MSG_HOTPLUG_EVENT;
	// 		msgs.cmd = HOTPLUG_USB_DEVICE;
	// 		msgs.value=HOTPLUG_OUT;
	// 		send_async_msg("main", &msgs);
	// 	}
	// }
	u8_t ret = 0;
	io_stream_t enc_out_stream = NULL;
	// media_init_param_t init_param;
	// media_player_t *player = NULL;
	// memset(&init_param, 0, sizeof(init_param));
	char file[124+13];

	memset(audio_uploader_ring_buf, 0, UPLOADER_RING_BUF_LEN);
	processor->record_vad_time=0;
	processor->vad_sign_val=0;
	processor->fs_port_falg=0;
	wkt_stream_sem_give(opus_do_encoder_init);
	if(processor->ai_key_state==1){
		//ai存盘
		// sprintf(file,"/SD:/record%s",saved_url);
		// enc_out_stream = open_file_stream(file, MODE_IN_OUT);
		//ai不存盘
		processor->record_stream = ringbuff_stream_out_create_ext(audio_uploader_ring_buf, UPLOADER_RING_BUF_LEN);
		if(processor->record_stream == NULL)
			printk("ringbuff_stream_out_create_ext FAIL\n");
		else
			printk("ringbuff_stream_out_create_ext OK\n");
		ret = stream_open(processor->record_stream,MODE_IN_OUT);
		if (ret) 
		{
			printk("err:%d\n\n",ret);
			stream_destroy(processor->record_stream);
			goto err_exit;
		}
		processor->uploader_state = 1;
		enc_out_stream = processor->record_stream;
		printk("ai key record start\n");
		processor->ai_key_keep_state=1;
	}
	else{
		// if((processor->record_send_state&0xf0)==0x10){
		// 	sprintf(file,"%s%s",processor->record_path,saved_url);
		// 	enc_out_stream = open_file_stream(file, MODE_IN_OUT);
		// 				// fs_open(&processor->p_audio_record.pcm_file, file, FS_O_CREATE | FS_O_RDWR);
		// 				// if (ret) {
		// 				// 	SYS_LOG_ERR("file open failed %s !!", url);
		// 				// 	return 0;
		// 				// }
		// 	printk("22222222222222222222222222222222222222222222222222222222222\n");
		// }
		// else if((processor->record_send_state&0xf0)==0x00){
		// 	processor->record_stream = ringbuff_stream_out_create_ext(audio_uploader_ring_buf, UPLOADER_RING_BUF_LEN);
		// 	if(processor->record_stream == NULL)
		// 		printk("ringbuff_stream_out_create_ext FAIL\n");
		// 	else
		// 		printk("ringbuff_stream_out_create_ext OK\n");
		// 	ret = stream_open(processor->record_stream,MODE_IN_OUT);
		// 	if (ret) 
		// 	{
		// 		printk("err:%d\n\n",ret);
		// 		stream_destroy(processor->record_stream);
		// 		goto err_exit;
		// 	}
		// 	processor->uploader_state = 1;
		// 	enc_out_stream = processor->record_stream;
		// 	printk("333333333333333333333333333333333333333333333333333333333333\n");
		// }
	// *** 文件存储模式决策逻辑 ***
	// 根据录音模式决定是否创建加密文件存储
	// 模式0x10: AAC206本地上传模式 - 不存盘，直接网络传输
	// 其他模式: 本地存储模式 - 创建加密文件
	if(processor->record_mode_falg!=0x10){
		// 创建加密音频文件存储路径
		sprintf(file,"%s%s",processor->record_path,saved_url);
		enc_out_stream = open_file_stream(file, MODE_IN_OUT);

		// 同时为标签信息创建单独的文本存储文件
		processor->record_sign_stream=open_file_stream(processor->record_sign_file, MODE_IN_OUT);
		
		printk("create file stream\n");
	}

	}
	if(processor->record_mode_falg!=0x10){
		if (!enc_out_stream) {
			printk("stream open failed (%s)\n", saved_url);
			goto err_exit;
		}
	}
#ifdef CONFIG_USER_AES_256_GCM
	/* 
	 * ===== AES-256-GCM加密初始化 =====
	 * 这是音频数据安全存储的关键环节
	 */
	ret = encrypt_begin(&aes256gcm, enc_out_stream,processor->reserved_buff);
	if(ret!=0){
		printk("encrypt_begin err:%d\n",ret);
		goto err_exit;
	}
	
	// 创建加密流缓冲区，用于加密过程中的数据缓冲
	processor->encrypt_stream = ringbuff_stream_create_ext(encrypt_ring_buf, one_pice_pcm_len);
	if(processor->encrypt_stream == NULL){
		printk("encrypt_stream ringbuff_stream_create_ext FAIL\n");
		goto err_exit;
	}
	ret = stream_open(processor->encrypt_stream, MODE_IN_OUT);
	if(ret){
		printk("encrypt_stream stream_open FAIL\n");
		goto err_exit;
	}
#endif
	processor->opus_stream = ringbuff_stream_create_ext(opus_ring_buf, sizeof(opus_ring_buf));
	if(processor->opus_stream == NULL){
		printk("opus_stream_create_ext FAIL\n");
		goto err_exit;
	}
	ret = stream_open(processor->opus_stream, MODE_IN_OUT);
	if(ret){
		printk("opus_stream_open_ext FAIL\n");
		goto err_exit;
	}

	processor->sgin_txt_stream = ringbuff_stream_create_ext(sign_txt_buf, sizeof(sign_txt_buf));
	if(processor->sgin_txt_stream == NULL){
		printk("sgin_txt_stream create FAIL\n");
		goto err_exit;
	}
	ret = stream_open(processor->sgin_txt_stream, MODE_IN_OUT);
	if(ret){
		printk("sgin_txt_stream open FAIL\n");
		goto err_exit;
	}
	processor->ver_sign_vad_write=0;
	if(processor->record_mode_falg!=0x11){//AAC206/TA202芯片录音模式
	#ifdef CONFIG_ADC_DMIC
		sys_write32(0x0080, GPION_CTL(78));//配置成高阻
		sys_write32(0x0080, GPION_CTL(79));//配置成高阻
		// sys_write32(0x3011,0x40068088);
		// sys_write32(0x3011,0x4006808c);
	#endif
		processor->ta202_record_spi_ok_to_write_stop=0;
		ret=create_open_ta202_spi_record_in_out();
		if(ret<0){
			printk("create_open_ta202_spi_record_in_out FAIL\n");
			goto err_exit;
		}

		processor->ta202_record_spi_ok_to_wait_stop=1;//改变一下变量，保证即便202没有中断（202异常之类的）也能够停止录音
	}
	else if(processor->record_mode_falg==0x11){//ATS3089主控直采录音模式
	#ifdef CONFIG_ADC_DMIC
		sys_write32(0x3011,GPION_CTL(78));
		sys_write32(0x3011,GPION_CTL(79));
	#endif
		sys_write32((sys_read32(0x4000109c )&0xfffffff0)|(0x06&0x0f),0x4000109c);
		processor->p_audio_record.mic_recoder = mic_recorder_open(record_pcm_buffer, RECORD_PCM_BUF_LEN);
		if (!processor->p_audio_record.mic_recoder) {
			SYS_LOG_ERR("mic_recorder_open failed\n");
			goto err_exit;
		}
		// printk("mic gain:%x\n",sys_read32(0x4005C104 ));
		printk("3085 gain:%u\n",processor->record_gain[0]);
		sys_write32((sys_read32(0x4005C104 )&0xfffffff0)|(processor->record_gain[0]&0x0f),0x4005C104);
		sys_write32((sys_read32(0x4005C108 )&0xfffffff0)|(processor->record_gain[0]&0x0f),0x4005C108);
		// printk("mic gain:%x\n",sys_read32(0x4005C104 ));
	}
		// init_param.type = MEDIA_SRV_TYPE_CAPTURE;
		// init_param.stream_type = AUDIO_STREAM_AI;//AUDIO_STREAM_ASR;//AUDIO_STREAM_MIC_IN;//
		// init_param.capture_format = PCM_TYPE;//OPUS_TYPE;//MP3_TYPE;//
		// init_param.capture_sample_rate_input = 16;
		// init_param.capture_sample_rate_output = 16;
		// init_param.capture_sample_bits = 16;
		// init_param.capture_channels_input = 2;
		// init_param.capture_channels_output = 2;
		// init_param.capture_bit_rate = 32;
		// init_param.capture_input_stream = NULL;
		// init_param.capture_output_stream = enc_out_stream;
	processor->enc_out_stream = enc_out_stream;//文件流或者ble发送流,opus输出流
	if(processor->ai_key_state==1){
		//ai存盘
		// ret = open_audio_ble_stream();
		// if (!ret) {
		// 	SYS_LOG_ERR("open_audio_ble_stream failed:%d\n",ret);
		// 	goto err_exit;
		// }
		// stream_attach(processor->enc_out_stream,processor->record_stream,MODE_OUT);
		// processor->ai_key_keep_state=1;
		// printk("44444444444444444444444444444444444444444444444444444444444444444444\n");
		//ai不存盘,空白
	}
	else {
#ifndef CONFIG_DJ_CUSTOMER
		if(processor->record_mode_falg!=0x01){//不是本地录音,上传
#else

#endif
			ret = open_audio_ble_stream();
			if (!ret) {
				printk("open_audio_ble_stream failed:%d\n",ret);
				goto err_exit;
			}
		#ifdef CONFIG_USER_AES_256_GCM
		/* 
		 * 数据流路由 - 构建加密存储路径
		 * record_stream -> encrypt_stream -> enc_out_stream
		 * 这将确保所有上传的数据都经过加密保护
		 */
		stream_attach(processor->encrypt_stream,processor->record_stream,MODE_OUT);
		printk("record stream attach encrypt stream\n");
		#else
			stream_attach(processor->opus_stream,processor->record_stream,MODE_OUT);
			printk("record stream attach opus stream\n");
		#endif
#ifndef CONFIG_DJ_CUSTOMER
		}
		else processor->uploader_state=0;
#else
	if(processor->record_mode_falg == 0x01&&processor->ble_conected){
		if(processor->dj_record_lock_falg==0){
			sys_wake_lock(PARTIAL_WAKE_LOCK);
			processor->dj_record_lock_falg=1;
		}

		processor->uploader_state = 1;  // 启用上传
	}
#endif
	}
//	ret = open_audio_ble_stream();
//	if (!ret) {
//		SYS_LOG_ERR("open_audio_ble_stream failed:%d\n",ret);
//		goto err_exit;
//	}
//	stream_attach(processor->enc_out_stream,processor->record_stream,MODE_OUT);
	// player = media_player_open(&init_param);
	// if (!player) {
	// 	SYS_LOG_ERR("media_player_open failed\n");
	// 	goto err_exit;
	// }
	// media_player_play(player);
	// processor->player = player;
	// processor->start_record_time=os_uptime_get_32();
	if (processor->enc_out_stream)
		stream_flush(processor->enc_out_stream);//文件
	if (processor->record_sign_stream)
		stream_flush(processor->record_sign_stream);//txt文件	
	if (processor->record_stream)
		stream_flush(processor->record_stream);//上传
	if (processor->opus_stream)
		stream_flush(processor->opus_stream);//opus
	if (processor->sgin_txt_stream)
		stream_flush(processor->sgin_txt_stream);//txt缓存
	if(processor->spi_pcm_stream)
		stream_flush(processor->spi_pcm_stream);//spi
	if(processor->p_audio_record.mic_recoder->audio_stream)
		stream_flush(processor->p_audio_record.mic_recoder->audio_stream);//mic
	if(processor->record_mode_falg!=0x11){
		processor->ta202_record_spi_state=1;
		pro_start_ta202_record_task_start();
		processor->ta202_uart_connect=1;
		uart_send_poweron(&processor->record_gain[1],1,1,50);
		if(processor->user_dwork_flag[RESET_202_RECORD]==0){
			processor->user_dwork_flag[RESET_202_RECORD]=1;
			sys_wake_lock(FULL_WAKE_LOCK);
		}
		k_delayed_work_submit(&processor->user_dwork[RESET_202_RECORD], K_MSEC(2000));
		event_type_code_save(0XA0,0x46);
		// pro_start_spi_data_get_task_start();
		// ta202_record_spi_trans_in_sem_give();
	}
	else if(processor->record_mode_falg==0x11){
		// MCU_SLEEP_MODE;
		mic_recorder_start(processor->p_audio_record.mic_recoder);
	}
	os_sleep(1);
	wkt_stream_sem_give(opus_do_encode);
//  thread_timer_start(&p_audio_record->record_timer, RECORD_TIMER_PERIOD, RECORD_TIMER_PERIOD);
//	thread_timer_start(&p_audio_app->mic_bypass_timer, MICBYPASS_TIMER_PERIOD, MICBYPASS_TIMER_PERIOD);
	processor->start_record_time = get_record_time(0);
#ifndef CONFIG_DJ_CUSTOMER
	if(processor->record_mode_falg!=0x01){//不是本地录音,上传
		processor->uploader_state=1;
	}
	else{
		processor->uploader_state=0;
	}
#endif
	return 1;
err_exit:
	wkt_stream_sem_give(opus_do_encoder_destory);
	if (processor->enc_out_stream)
		close_stream(processor->enc_out_stream);
	if (processor->record_stream)
		close_stream(processor->record_stream);
#ifdef CONFIG_USER_AES_256_GCM
	if (processor->encrypt_stream){
		close_stream(processor->encrypt_stream);
	}
#endif
	if (processor->opus_stream){
		close_stream(processor->opus_stream);
	}
	if(processor->record_sign_stream){
		close_stream(processor->record_sign_stream);
	}
	if(processor->sgin_txt_stream){
		close_stream(processor->sgin_txt_stream);
	}
	if(processor->p_audio_record.mic_recoder)
		mic_recorder_close(processor->p_audio_record.mic_recoder);
	sys_wake_unlock(FULL_WAKE_LOCK);
	return 0;
#endif
	return 0;
}

void noise_cancel_get_vad(void)
{
	t_media_processor *processor = &nc_processor;
	uint8_t param;
	if(processor->player)
	{
		media_player_get_vad_state(processor->player, &param);
		printk("current vad state: %d\n", param);
	}
}
uint8_t noise_cancel_stop(void)
{
#ifdef record_from_audio 
	t_media_processor *processor = get_processor_struct();

	if(processor->record_state!=RECORD_IDLE){//ֹͣ¼��
		thread_timer_stop(&processor->p_audio_record.record_timer);
		mic_recorder_stop(processor->p_audio_record.mic_recoder);
		processor->pro_record_time = get_record_time(processor->start_record_time);
		processor->record_state=RECORD_PRO_IDLE;
		return 1;
	}
	else{return 0;}
#endif
#ifdef record_from_media 
	t_media_processor *processor = get_processor_struct();
	int ret=0;
	sys_wake_lock(PARTIAL_WAKE_LOCK);
	processor->ver_sign_vad_write=1;
	processor->record_sign_tpye=0;
	k_sem_give(&processor->user_sem[RECORD_SIGN_FILE_SEM]);
	event_type_code_save(0xAA,0x01);
	int try_cnt=10;
	uint32_t reg_val=0;
	while((processor->ver_sign_vad_write==1)&&(try_cnt-->0)){os_sleep(10);k_sem_give(&processor->user_sem[RECORD_SIGN_FILE_SEM]);}
	event_type_code_save(0xAA,0x02);
	if(try_cnt<0){
		printk("noise_cancel_stop timeout\n");
		event_type_code_save(0xA0,0x4D);
	}
	if(processor->ai_key_keep_state){
		printk("stop ai key\n");
		// media_player_stop(processor->player);
		if(processor->record_mode_falg!=0x11){
			if(!(processor->ta202_record_spi_ok_to_wait_stop==1)){
				stop_202_spi();
				printk("1\n");
			};
			while(!(processor->ta202_record_spi_ok_to_wait_stop==1)){
				os_sleep(1);
			};
			MCU_SLEEP_MODE;
			processor->ta202_record_spi_state=2;
		}
		else if(processor->record_mode_falg==0x11){
			mic_recorder_stop(processor->p_audio_record.mic_recoder);
		}
		processor->pro_record_time = get_record_time(3);
		processor->record_state=RECORD_PRO_IDLE;
		return 1;
	}
	else{//不是ai录音模式
		if(processor->record_mode_falg!=0x01){//存在上传
			if (processor->record_state!=RECORD_IDLE){
				printk("pre up stop record\n");
				// ta202_record_spi_trans_out_sem_give();
				// media_player_stop(processor->player);
				if(processor->record_mode_falg==0x10){
					SET_MCU_STATE(1,1);
					event_type_code_save(0xAA,0x03);
					try_cnt=12;
					while((!(processor->ta202_record_spi_ok_to_wait_stop==1))&&(try_cnt-->0)){os_sleep(10);};
					if(try_cnt<0){
						event_type_code_save(0xA0,0x4E);
						reg_val=sys_read32(0x40030000);
						event_code_save(0xA0,0x50,(uint8_t *)&reg_val,4);
						printk("noise_cancel_stop timeout spi2 ctl =%d\n",reg_val);
						reg_val=sys_read32(0x40030004);
						event_code_save(0xA0,0x51,(uint8_t *)&reg_val,4);
						printk("noise_cancel_stop timeout spi2 stat =%d\n",reg_val);
						log_write_surplus_data();
						stop_202_spi();
						printk("pro to stop 202 spi\n");
					}
					event_type_code_save(0xAA,0x04);
					processor->ta202_record_spi_state=2;
					ta202_record_spi_trans_out_sem_give();
				}
				else if(processor->record_mode_falg==0x11){
					ret=mic_recorder_stop(processor->p_audio_record.mic_recoder);
					if(ret!=0){printk("mic_recorder_stop failed:%d\n",ret);}
					else {printk("mic_recorder_stop success\n");}
					event_type_code_save(0xAA,0x05);
				}
				processor->pro_record_time = get_record_time(3);
				processor->record_state=RECORD_PRO_IDLE;
				sys_wake_unlock(PARTIAL_WAKE_LOCK);
				return 1;
			}
			else{sys_wake_unlock(PARTIAL_WAKE_LOCK);return 0;}
		}
		else if(processor->record_mode_falg==0x01){//不存在上传，本地录音
			printk("pre stop 202\n");
			if (processor->record_state!=RECORD_IDLE){
				// media_player_stop(processor->player);
				// media_player_close(processor->player);
				// if(processor->ta202_record_falg==0){
					SET_MCU_STATE(1,1);
					event_type_code_save(0xAA,0x06);
					try_cnt=12;
					while((!(processor->ta202_record_spi_ok_to_wait_stop==1))&&(try_cnt-->0)){os_sleep(10);};
					if(try_cnt<0){
						printk("noise_cancel_stop timeout\n");
						event_type_code_save(0xA0,0x4F);
						reg_val=sys_read32(0x40030000);
						event_code_save(0xA0,0x50,(uint8_t *)&reg_val,4);
						printk("noise_cancel_stop timeout spi2 ctl =%d\n",reg_val);
						reg_val=sys_read32(0x40030004);
						event_code_save(0xA0,0x51,(uint8_t *)&reg_val,4);
						printk("noise_cancel_stop timeout spi2 stat =%d\n",reg_val);
						log_write_surplus_data();
						stop_202_spi();
						printk("3\n");
					}
					event_type_code_save(0xAA,0x07);
					processor->ta202_record_spi_state=2;
					ta202_write();
					event_type_code_save(0xAA,0x08);
					// k_sem_give(&processor->user_sem[OPUS_WRITE_SEM]);
					// k_sem_take(&processor->user_sem[TA202_STOP_SEM], K_FOREVER);
					
					// ta202_record_spi_trans_out_sem_give();
					// pro_stop_ta202_record_task_stop();
				// }
				// else if(processor->ta202_record_falg==1){
				// 	mic_recorder_stop(processor->p_audio_record.mic_recoder);
				// 	mic_recorder_close(processor->p_audio_record.mic_recoder);
				// }
				processor->uploader_state=0;
				if(processor->spi_pcm_stream){
					close_stream(processor->spi_pcm_stream);
					processor->spi_pcm_stream = NULL;
				}
			#ifdef CONFIG_USER_AES_256_GCM
				if(processor->encrypt_stream){
					printk("close encrypt stream\n");
					close_stream(processor->encrypt_stream);
					processor->encrypt_stream = NULL;
				}
			#endif
			#ifdef CONFIG_DJ_CUSTOMER
				if(processor->opus_stream){
					printk("dj detach opus stream\n");
					stream_detach(processor->opus_stream,processor->record_stream);
				}
				if(processor->opus_stream){
					printk("dj close opus stream\n");
					close_stream(processor->opus_stream);
					processor->opus_stream = NULL;
				}
				if(processor->record_stream){
					printk("dj close record stream\n");
					close_stream(processor->record_stream);
					processor->record_stream = NULL;
				}
			#else
				if(processor->opus_stream){
					close_stream(processor->opus_stream);
					processor->opus_stream = NULL;
				}
			#endif
				if(processor->sgin_txt_stream){
					close_stream(processor->sgin_txt_stream);
					processor->sgin_txt_stream = NULL;
				}
				event_type_code_save(0xAA,0x09);
				printk("202 stop success\n");
				processor->pro_record_time = get_record_time(3);
				fs_part_stop_to_app(1);
				event_type_code_save(0xAA,0x0a);
				// if(processor->ai_key_stop_pro_reocrd_state==1){//ai按键触发停止后再次开启录音
				// 	processor->ai_key_stop_pro_reocrd_state=0;
				// 	nc_start();
				// }
				// else if(processor->ai_key_stop_pro_reocrd_state==2){//ai按键触发结束停止录音后，再次恢复之前的state
				// 	processor->ai_key_stop_pro_reocrd_state=0;
				// 	if(processor->last_record_state==RECORD_PAUSE||processor->last_record_state==RECORD_ING){
				// 		nc_start();
				// 	}
				// }
				falg_change();
				event_type_code_save(0xAA,0x0b);
				set_202_power_onoff(0);//202断电
				wkt_stream_sem_give(opus_do_encoder_destory);
				SET_MCU_STATE(1,0);
				processor->record_state= RECORD_IDLE;
				// fs_part_stop_to_app(2);
#ifdef CONFIG_DJ_CUSTOMER
				if(processor->dj_record_lock_falg==1){
					sys_wake_unlock(PARTIAL_WAKE_LOCK);
					processor->dj_record_lock_falg=0;
				}
#endif
				processor->uploader_state = 0;
				sys_wake_unlock(PARTIAL_WAKE_LOCK);
				return 1;
			}
			else{sys_wake_unlock(PARTIAL_WAKE_LOCK);return 0;}
		}
		#endif
	}
	return 0;

//	sys_wake_unlock(PARTIAL_WAKE_LOCK);
}

uint8_t noise_cancel_pause(void)//暂停录音
{
#ifdef record_from_audio 
	t_media_processor *processor = get_processor_struct();

	return audio_record_t_stop(&processor->p_audio_record);
#endif
#ifdef record_from_media 
	t_media_processor *processor = get_processor_struct();
	int ret =0;
// 	if (processor->player) {
// 		media_player_pause(processor->player);
// //		sys_wake_unlock(PARTIAL_WAKE_LOCK);
// 		return 1;
// 	}
// 	else return 0;
	// ret = audio_record_t_stop(&processor->p_audio_record);
	// 	return ret;
	if(processor->record_mode_falg==0x01||processor->record_mode_falg==0x10){//AAC206录音
		// k_sem_take(&processor->user_sem[RECORD_PAUSE_202_SEM],K_FOREVER);
		
		while(!(processor->ta202_record_spi_ok_to_wait_stop==1)){os_sleep(1);}
		SET_MCU_STATE(1,1);
		ret=1;
	}
	else if(processor->record_mode_falg==0x11){//3085
		ret = audio_record_t_pause(&processor->p_audio_record);
	}
	return ret;
#endif
	return 0;

}

uint8_t noise_cancel_resume(void)//恢复录音
{

#ifdef record_from_audio
	t_media_processor *processor = get_processor_struct();

	return audio_record_t_resume(&processor->p_audio_record);
#endif
#ifdef record_from_media 
	t_media_processor *processor = get_processor_struct();
	int ret =0;
// 	if (processor->player) {
// //		sys_wake_lock(PARTIAL_WAKE_LOCK);
// 		media_player_resume(processor->player);
// 		return 1;
// 	}
// 	else return 0;

	if(processor->record_mode_falg==0x01||processor->record_mode_falg==0x10){//AAC206录音

		SET_MCU_STATE(0,0);
		ret=1;
	}
	else if(processor->record_mode_falg==0x11){//3085
		ret = audio_record_t_resume(&processor->p_audio_record);
	}
	return ret;
#endif
	return 0;	
}
void user_app_event_pro(struct app_msg msg)
{
	switch (msg.cmd) {
	case BT_CONNECTION_EVENT:
		// userapp_view_send_event(USERAPP_EVENT_BT_CONNECTED);
		break;
		
	case BT_DISCONNECTION_EVENT:
		// userapp_view_send_event(USERAPP_EVENT_BT_DISCONNECTED);
		break;
	default:
		break;
	}
}

#define UPLOADER_STACK_SIZE			4096
#define UPLOADER_PRIORITY 			11

K_THREAD_STACK_DEFINE(audio_upload_task_stack, UPLOADER_STACK_SIZE);
struct k_thread au_upload_thread;
k_tid_t au_upload_k_tid;

#define SEND_FILE_STACK_SIZE		4096
#define SEND_FILE_PRIORITY 			11

K_THREAD_STACK_DEFINE(send_file_task_stack, SEND_FILE_STACK_SIZE);
struct k_thread send_file_thread;
k_tid_t send_file_k_tid;
//可以和发送文件的线程处于同一优先级
#define RECORD_SIGN_FILE_STACK_SIZE		4096
#define RECORD_SIGN_FILE_PRIORITY 		17

K_THREAD_STACK_DEFINE(record_sign_file_task_stack, RECORD_SIGN_FILE_STACK_SIZE);
struct k_thread au_record_sign_file_thread;
k_tid_t record_sign_file_k_tid;

#define USER_LOG_FILE_STACK_SIZE		4096
#define USER_LOG_FILE_PRIORITY 		17

K_THREAD_STACK_DEFINE(user_log_file_task_stack, USER_LOG_FILE_STACK_SIZE);
struct k_thread au_user_log_file_thread;
k_tid_t user_log_file_k_tid;
static void audio_upload_thread(void *p1, void *p2, void *p3)
{
	int ret = 0;
	t_media_processor *processor = get_processor_struct();
	u8_t record_data[512];
	static uint8_t empty_num=0;
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	SYS_LOG_INF("audio_upload started");
	while (1) {
		if (processor->uploader_state){
			ret = stream_read(processor->record_stream, record_data, 480);//需要为80的倍数，不然实时转写解码会失败。
			if(ret > 0){
				printk("ble len : %d\n", ret);
				sus_trans_notify(record_data, ret);
				empty_num=0;
			}
			else{
				if(empty_num>=0x2f&&processor->record_state== RECORD_PRO_IDLE){
					processor->uploader_state=0;
					empty_num=0;
				#ifdef record_from_audio
					audio_record_t_close(&processor->p_audio_record);
				#endif
				#ifdef record_from_media 
					// media_player_close(processor->player);
					// mic_recorder_stop(processor->p_audio_record.mic_recoder);
#ifdef CONFIG_DJ_CUSTOMER
					if (processor->record_mode_falg == 0x10 || processor->record_mode_falg == 0x01){			
#else
					if(processor->record_mode_falg==0x10){
#endif
						// pro_stop_ta202_record_task_stop();
						if(processor->spi_pcm_stream){
							close_stream(processor->spi_pcm_stream);
							processor->spi_pcm_stream = NULL;
						}
						event_type_code_save(0xAA,0x0c);
					}
					else if(processor->record_mode_falg==0x11){
						ret=mic_recorder_close(processor->p_audio_record.mic_recoder);
						if(ret!=0){printk("mic_recorder_close failed:%d\n",ret);}
						else printk("mic_recorder_close success\n");
						event_type_code_save(0xAA,0x0d);
					}
					stop_to_write();
					event_type_code_save(0xAA,0x0e);
					ret = stream_get_length(processor->record_stream);
					printk("strem len : %d\n", ret);
					if(ret>0){
						ret = stream_read(processor->record_stream, record_data, ret);
						if(ret > 0){
							printk("ble len : %d\n", ret);
							sus_trans_notify(record_data, ret);
						}
						event_type_code_save(0xAA,0x0f);
					}
					// record_stop_give_sem();
					printk("upload stop\n");
				#ifdef CONFIG_USER_AES_256_GCM
					stream_attach(processor->encrypt_stream,processor->record_stream,MODE_OUT);
					if(processor->encrypt_stream){
						printk("up detach encrypt stream\n");
						stream_detach(processor->encrypt_stream,processor->record_stream);
					}
					if(processor->encrypt_stream){
						printk("up close encrypt stream\n");
						close_stream(processor->encrypt_stream);
						processor->encrypt_stream = NULL;
					}
				#else
					if(processor->opus_stream){
						printk("up detach opus stream\n");
						stream_detach(processor->opus_stream,processor->record_stream);
					}
				#endif
					if(processor->opus_stream){
						printk("up close opus stream\n");
						close_stream(processor->opus_stream);
						processor->opus_stream = NULL;
					}
					if(processor->record_stream){
						printk("up close record stream\n");
						close_stream(processor->record_stream);
						processor->record_stream = NULL;
					}
					if(processor->sgin_txt_stream){
						printk("up close sgin stream\n");
						close_stream(processor->sgin_txt_stream);
						processor->sgin_txt_stream = NULL;
					}
					event_type_code_save(0xAA,0x10);
					printk("up close all stream\n");
				#endif
					if(processor->ai_key_keep_state){
						processor->ai_key_keep_state=0;
						// printk("33333333333333333333333333333333333333333333333\n");//ai按键不存盘
					// 	ret=check_and_delete_file(record_file);
					// 	if(!ret){//��Ƶ�ļ���Ϊ��
					// 		ret=check_my_file_null(processor->record_file_toil);
					// 		if(ret<0){
					// 			printk("file number is full\r\n");
					// 			//return -1;
					// 		}
					// 		processor->record_file_toil[ret].index=processor->num_file;
					// 		processor->record_file_toil[ret].time=processor->pro_record_time;
					// 		strcpy(processor->record_file_toil[ret].name, record_file);
					// //			processor->record_file_toil[ret].name=record_file;
					// 		processor->record_file_toil[ret].have_data=true;
					// 		processor->num_file++;
					// 		printk("ret:%d,index:%d,name:%s,time:%dms,num:%d\r\n",ret,
					// 			processor->record_file_toil[ret].index,
					// 			processor->record_file_toil[ret].name,
					// 			processor->record_file_toil[ret].time,
					// 			processor->num_file);
					// 		processor->record_state= RECORD_IDLE;
					// 		sus_send_data[0]=2;
					// 		sus_send_data[1]=RECORD_IDLE;
					// 		sus_send_data[2]=1;
					// 		sus_send_data[3]=processor->record_file_toil[ret].index;
					// 		strncpy(&sus_send_data[4],&processor->record_file_toil[ret].name[1],strlen(&processor->record_file_toil[ret].name[1]));
					// 		sus_notify(sus_send_data,strlen(&processor->record_file_toil[ret].name[1])+4);
					// 		processor->pro_record_time=0;
						processor->record_state= RECORD_IDLE;
						// if(processor->ai_key_stop_pro_reocrd_state==1){//ai按键触发停止后再次开启录音
						// 	processor->ai_key_stop_pro_reocrd_state=0;
						// 	nc_start();
						// }
						// else if(processor->ai_key_stop_pro_reocrd_state==2){//ai按键触发结束停止录音后，再次恢复之前的state
						// 	processor->ai_key_stop_pro_reocrd_state=0;
						// 	if(processor->last_record_state==RECORD_PAUSE||processor->last_record_state==RECORD_ING){
						// 		nc_start();
						// 	}
						// }
					}
					else{
						printk("not ai_key upload stop\n");
						fs_part_stop_to_app(1);
						event_type_code_save(0xAA,0x11);
						processor->record_state= RECORD_IDLE;
						// if(processor->ai_key_stop_pro_reocrd_state==1){//ai按键触发停止后再次开启录音
						// 	processor->ai_key_stop_pro_reocrd_state=0;
						// 	nc_start();
						// }
					}
#ifdef CONFIG_DJ_CUSTOMER
					if (processor->record_mode_falg == 0x10 || processor->record_mode_falg == 0x01){			
#else
					if(processor->record_mode_falg==0x10){
#endif
						set_202_power_onoff(0);//202断电
						SET_MCU_STATE(1,0);
					}
					wkt_stream_sem_give(opus_do_encoder_destory);
					event_type_code_save(0xAA,0x12);
					falg_change();
					// fs_part_stop_to_app(2);
					sys_wake_unlock(FULL_WAKE_LOCK);
				}
				empty_num++;
			}
			os_sleep(1);
		}
		else{
			os_sleep(10);
		}
	}
}
void falg_change(void){
	t_media_processor *processor = get_processor_struct();
	if(processor->pro_record_send_state!=processor->record_send_state){
		printk("processor->send_change_is_record_falg=%d\n\n",processor->send_change_is_record_falg);
		if(processor->send_change_is_record_falg==1){
			processor->record_send_state=processor->pro_record_send_state;
			processor->send_change_is_record_falg=0;
		}
		else if(processor->send_change_is_record_falg==2){
			processor->pro_record_send_state=processor->record_send_state;
			processor->send_change_is_record_falg=0;
		}
	}

	if(processor->pro_ta202_record_falg!=processor->ta202_record_falg){
		printk("processor->ta202_record_falg_is_change=%d\n\n",processor->ta202_record_falg_is_change);
		if(processor->ta202_record_falg_is_change==1){
			processor->ta202_record_falg=processor->pro_ta202_record_falg;
			processor->ta202_record_falg_is_change=0;
		}
		else if(processor->ta202_record_falg_is_change==2){
			processor->pro_ta202_record_falg=processor->ta202_record_falg;
			processor->ta202_record_falg_is_change=0;
		}
	}

	if(processor->pro_record_mode_falg!=processor->record_mode_falg){
		printk("processor->record_mode_falg_is_change=%d\n\n",processor->record_mode_falg_is_change);
		if(processor->record_mode_falg_is_change==1){
			processor->record_mode_falg=processor->pro_record_mode_falg;
			processor->record_mode_falg_is_change=0;
		}
		else if(processor->record_mode_falg_is_change==2){
			processor->pro_record_mode_falg=processor->record_mode_falg;
			processor->record_mode_falg_is_change=0;
		}
	}
}

static k_tid_t start_audio_upload_task(void)
{
	return k_thread_create(&au_upload_thread, audio_upload_task_stack, UPLOADER_STACK_SIZE, 
		(void(*) (void *, void *, void *)) audio_upload_thread, NULL, NULL, NULL, 
		UPLOADER_PRIORITY, 0, K_NO_WAIT);
}
uint8_t file_bufs[1024];
extern u8_t factory_send_notify_flag;
static void audio_send_file_thread(void *p1, void *p2, void *p3)
{
	int ret = 0;
	t_media_processor *processor = get_processor_struct();
	// u8_t record_data[512];
	int cnt=0;
	uint8_t send_data[3]={0x04,0x02};
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	SYS_LOG_INF("file_upload started");
	while (1) {
			if(processor->record_send_file_state==1){
				if(processor->record_send_file_way==0){
					ret = fs_read(&processor->fs_send_file, file_bufs, 1024);
					printk("read buff to ble %d\n",ret);
					if(ret > 0){
						printk("send buff to ble len : %d\n", ret);
						if(factory_send_notify_flag){
							sus_send_factory_file_notify(file_bufs, ret);
						}else{
							sus_trans2_notify(file_bufs, ret);
						}
						cnt=0;
					}
					else if(ret==0){
						cnt++;
					}
					if(cnt>=0xf){
						ret=fs_close(&processor->fs_send_file);
						if (ret) {
							SYS_LOG_ERR("close failed %d\n", ret);
						}
						else{
							if(processor->record_send_file_state==1){
								dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "audio"); 
								processor->record_send_file_state=0;
								printk("processor->record_send_file_state =0,resion 1\n");
							}

							if(processor->record_state!=RECORD_ING){
								app_hr_timer_state(USER_HRTIMER_RE_START);
							}
							extern void set_submit(void);
							set_submit();
							k_delayed_work_submit(&processor->user_dwork[STOP_TRANSMISSION], K_MSEC(RECORD_FILE_SEND_SLEEP));
							if(processor->user_dwork_flag[STOP_TRANSMISSION]==0){
								sys_wake_lock(FULL_WAKE_LOCK);
								processor->user_dwork_flag[STOP_TRANSMISSION]=1;
							}
							send_data[0]=0x04;send_data[1]=0x02;
							sus_notify(send_data,2);
							event_type_code_save('U','8');//上传结束
							sys_wake_unlock(FULL_WAKE_LOCK);
						}
					}
					if(!processor->ble_conected){
						ret=fs_close(&processor->fs_send_file);
						if (ret) {
							SYS_LOG_ERR("close failed %d\n", ret);
						}
						else{
							if(processor->record_send_file_state==1){
								dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "audio"); 
								processor->record_send_file_state=0;
								printk("processor->record_send_file_state =0,resion 2\n");
							}

							if(processor->record_state!=RECORD_ING){
								app_hr_timer_state(USER_HRTIMER_RE_START);
							}
							// send_data[0]=0x04;send_data[1]=0x02;
							// sus_notify(send_data,2);
							event_type_code_save('E','8');//上传异常，蓝牙断联
							sys_wake_unlock(FULL_WAKE_LOCK);
						}
					}
				}
				else if(processor->record_send_file_way==1){

					// processor->stop_wifi=0;
					// event_type_code_save(0xAA,0x14);
					// while((!((tw_spimaster_thread_get_state()==SEND_VOICE_INF_START_S)||(tw_spimaster_thread_get_state()==SEND_VOICE_INF_END_S)))&&(processor->stop_wifi==0)){os_sleep(1);}
					// if(tw_spimaster_thread_get_state()==SEND_VOICE_INF_START_S){
					// 	send_data[0]=0x0a;send_data[1]=0x01;send_data[2]=0x01;
					// 	sus_notify(send_data,3);
					// 	os_sleep(50);
					// }
					// if(processor->stop_wifi==0){
					// 	processor->fs_send_file_tell_size=fs_tell(&processor->fs_send_file);
					// 	event_type_code_save('U','I');//WiFi快传调用库
					// 	wifi_transfer_file(&processor->fs_send_file,processor->fs_send_file_size,processor->fs_send_file_tell_size);
					// }
					// // k_sem_give(&processor->user_sem[WIFI_FILE_SEND_SEM]);
					// // k_sem_take(&processor->user_sem[WIFI_FILE_OK_SEM], K_FOREVER);
					// while((!(tw_spimaster_thread_get_state()==SEND_VOICE_INF_END_S))&&(processor->stop_wifi==0)){os_sleep(1);}
					// ret=fs_close(&processor->fs_send_file);
					// if (ret) {
					// 	printk("close failed %d\n", ret);
					// }
					// else{
					// 	if(processor->record_send_file_state==1){
					// 		dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "audio"); 
					// 		processor->record_send_file_state=0;
					// 	}
					// 	if(processor->record_state!=RECORD_ING){
					// 		app_hr_timer_state(USER_HRTIMER_RE_START);
					// 	}
					// 	if(processor->stop_wifi==0){
					// 		send_data[0]=0x04;send_data[1]=0x02;
					// 		sus_notify(send_data,2);
					// 		event_type_code_save('U','8');//上传结束
					// 	}else{
					// 		event_type_code_save('E','6');//上传文件异常，由于APP主动关闭WIFI导致
					// 	}
					// 	sys_wake_unlock(FULL_WAKE_LOCK);
					// }



					// spi_wifi_transfer_file(processor->fs_send_file_path_name);

					// ret = fs_read(&processor->fs_send_file, wifi_send_buffer, WIFI_SPI_BUF_LEN);
					// printk("send file to wifi: %d\n",ret);
					// if(ret > 0){
					//     ret = recv_202_data(ta202_record_spi_buffer,TA202_RECORD_SPI_BUF_LEN);
					//     if(ret==0) 	printk("send wifi succeed\n");
					// 	else 		printk("send wifi error\n");
					// 	empty_num=0;
					// }
					// else if(empty_num>0x3f){
					// 	ret=fs_close(&processor->fs_send_file);
					// 	if (ret) {
					// 		SYS_LOG_ERR("close failed %d\n", ret);
					// 	}
					// 	else{
					// 		processor->record_send_file_state=0;
					// 		empty_num=0;
					// 		uint8_t send_data[2]={0x04,0x02};
					// 		sus_notify(send_data,2);
					// 		sys_wake_unlock(FULL_WAKE_LOCK);
					// 	}
					// }
					// empty_num++;
					os_sleep(50);
				}
				os_sleep(1);
			}
			else{
				os_sleep(10);
			}	
		}
	
}

static k_tid_t start_send_file_task(void)
{
	return k_thread_create(&send_file_thread, send_file_task_stack, SEND_FILE_STACK_SIZE, 
		(void(*) (void *, void *, void *)) audio_send_file_thread, NULL, NULL, NULL, 
		SEND_FILE_PRIORITY, 0, K_NO_WAIT);
}
uint8_t log_send_data[500];
static void user_log_file_task(void *p1, void *p2, void *p3)
{
	t_media_processor *processor = get_processor_struct();
	int ret = 0;

	uint8_t log_send[3];
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	while (1) {
		if(processor->report_ble_test==1){
			memset(log_send_data,0X55AA,sizeof(log_send_data));
			sus_send_log_notify(log_send_data, 480);
			os_sleep(5);
		}
		else if(processor->report_ble_test==2){  // 模式2：系统日志上传
			printk("report log start\n");
			// 从NVRAM读取最多480字节的事件日志数据
			ret=event_all_log_read(log_send_data,480);
			printk("log ret : %d\n",ret);
			if(ret>0){
				if(processor->log_to_disk_file_flag==1){ // 保存到U盘模式
					printk("send log to udisk\n");
					stream_write(processor->log_to_disk_file_stream, log_send_data, ret);
				}
				else{  // 通过BLE上传到APP模式
					printk("send log to ble\n");
					sus_send_log_notify(log_send_data,ret);
				}

				printk("send log ret : %d\n",ret);
				if(ret<=0){
					os_sleep(50);
				}else if(ret<480){
					processor->report_ble_test=0;
					event_logger_reset();
					if(processor->log_to_disk_file_flag==1){
						log_send[0]=0xfd;log_send[1]=0x00;
						send_data_to_app(log_send,2);
					}
					else{
						log_send[0]=0xf8;log_send[1]=0x02;
						sus_notify(log_send,2);
					}
					extern void set_submit(void);
					set_submit();
					k_delayed_work_submit(&processor->user_dwork[STOP_TRANSMISSION], K_MSEC(RECORD_FILE_SEND_SLEEP));
					if(processor->user_dwork_flag[STOP_TRANSMISSION]==0){
						sys_wake_lock(FULL_WAKE_LOCK);
						processor->user_dwork_flag[STOP_TRANSMISSION]=1;
					}
					os_sleep(10);
				}
			}
			else os_sleep(50);

			os_sleep(1);
		}
		else if(processor->report_ble_test==3){
			printk("coredump start\n");
			ret = stream_get_length(processor->coredump_stream);
			printk("coredump strem len : %d\n", ret);
			if(ret>480){
				ret=480;
			}
			ret = stream_read(processor->coredump_stream, log_send_data, ret);
			printk("coredump ret : %d\n",ret);
			if(ret>=0){
				if(processor->log_to_disk_file_flag==1){
					printk("send coredump to udisk\n");
					stream_write(processor->log_to_disk_file_stream, log_send_data, ret);
				}
				else{
					printk("send coredump to ble\n");
					sus_send_log_notify(log_send_data,ret);
				}
				printk("send coredump ret : %d\n",ret);
				if(ret<=0){
					os_sleep(50);
				}else if(ret<500){
					if(stream_get_length(processor->coredump_stream)==0){
						coredump_log_stream_close();
						processor->report_ble_test=0;
						if(processor->log_to_disk_file_flag==1){
							log_send[0]=0xfd;log_send[1]=0x00;
							send_data_to_app(log_send,2);
						}
						else{
							log_send[0]=0xf8;log_send[1]=0x04;
							sus_notify(log_send,2);
						}
					}
				}
			}
			os_sleep(3);
		}
		else os_sleep(50);
	}
}

static k_tid_t start_user_log_file_task(void)
{
	return k_thread_create(&au_user_log_file_thread, user_log_file_task_stack, USER_LOG_FILE_STACK_SIZE, 
		(void(*) (void *, void *, void *)) user_log_file_task, NULL, NULL, NULL, 
		USER_LOG_FILE_PRIORITY, 0, K_NO_WAIT);
}
uint8_t label_info[260];
void data_label_send(uint8_t *data, uint16_t len){
	if(len>260-4){
		printk("data_label_send len error : %d\n",len);
		event_type_code_save(0xA0,0X4C);
		return;
	}
	if(len==0){
		return;
	}
	label_info[0]=0xFF;
	label_info[1]=0xAA;
	label_info[2]=len&0xff;
	label_info[3]=(len>>8)&0xff;
	memcpy(&label_info[4],data,len);
	sus_notify(label_info, len+4);
}
static void record_sign_file_thread(void *p1, void *p2, void *p3)
{
	int ret = 0;
	t_media_processor *processor = get_processor_struct();
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	SYS_LOG_INF("record_sign_file_task started");
	uint8_t sign_info[255]={0};
	// uint8_t uart_cmd[50];
	int space=0;
	while (1) {
		if(processor->record_state==RECORD_ING||processor->record_state==RECORD_PAUSE){
			// out:
			k_sem_take(&processor->user_sem[RECORD_SIGN_FILE_SEM],K_FOREVER);
			memset(sign_info,0,sizeof(sign_info));
			rtc_get_time(rtc, &processor->rtc_tm);
			printk("sign_info:");
			print_rtc_time(&processor->rtc_tm);
			rtc_tm_to_time(&processor->rtc_tm,&processor->record_tm);
			processor->record_tm-=28800;
			if(((processor->record_vad_time)/(processor->user_mode==2?64000:32000))>2){
				if(processor->record_sign_tpye==1){
					sprintf(sign_info,"%u,%s,%u,%u\r\n",(processor->record_tm - processor->start_record_time),"BUTTON",processor->record_tm,((processor->record_vad_time)/(processor->user_mode==2?64000:32000)));
					if(processor->user_dwork_flag[BUTTON_PRESS]==0){
						sys_wake_lock(PARTIAL_WAKE_LOCK);
						processor->led_test=1;
						LED_OFF
						processor->user_dwork_flag[BUTTON_PRESS]=1;
						k_delayed_work_submit(&processor->user_dwork[BUTTON_PRESS], K_MSEC(800));
					}
				}
				else if(processor->record_sign_tpye==2){
					sprintf(sign_info,"%u,%s,%u,%u\r\n",(processor->record_tm - processor->start_record_time),"VAD",processor->record_tm,((processor->record_vad_time)/(processor->user_mode==2?64000:32000)));
				}
			}
			processor->record_sign_tpye=0;
		#ifdef CONFIG_DJ_CUSTOMER
			printk("%s",sign_info);
			data_label_send(sign_info,strlen(sign_info));
		#endif
			ret = stream_write(processor->sgin_txt_stream,sign_info,strlen(sign_info));
			if((ret>0)||(processor->ver_sign_vad_write==1)){
				space=stream_get_length(processor->sgin_txt_stream);
				if((space>=1000*5)||(processor->ver_sign_vad_write==1)){
					ret = stream_read(processor->sgin_txt_stream,sign_txt_buf2,space);
					if(ret>0){
						ret = stream_write(processor->record_sign_stream,sign_txt_buf2,ret);
						if(ret>0){printk("record_sign_file_task write sign_info succeed:%d\n",ret);}
						else{printk("record_sign_file_task write sign_info error:%d\n",ret);}
					}
					processor->ver_sign_vad_write=0;
				}
			}
		}
		else {os_sleep(10);}
	}
}

static k_tid_t start_record_sign_file_task(void)
{
	return k_thread_create(&au_record_sign_file_thread, record_sign_file_task_stack, RECORD_SIGN_FILE_STACK_SIZE, 
		(void(*) (void *, void *, void *)) record_sign_file_thread, NULL, NULL, NULL, 
		RECORD_SIGN_FILE_PRIORITY, 0, K_NO_WAIT);
}

void user_nvram_read(void){
	int ret=-1;
	t_media_processor *processor = get_processor_struct();
	processor->record_send_state=0x10;
	processor->ta202_record_falg=0x00;
	processor->record_mode_falg=0x01;
	processor->ble_conected=0;
	processor->bt_speed=2;
	#ifdef CONFIG_DJ_CUSTOMER
		char bt_name[33]={0};
		char bt_mac[13]={0};
		nvram_config_get_factory("BT_LE_NAME", bt_name, 32);

		if(!strstr(bt_name,"Leadeep")){//找到是非0的数据
			nvram_config_get_factory("BT_MAC",bt_mac,12);
			sprintf(bt_name, "Leadeep-%s",&bt_mac[8]);
			nvram_config_set_factory("BT_LE_NAME", bt_name, 32);
		}
	#endif
	//读取工厂区配置
	ret=nvram_config_get_factory("ad_manufacturer_data",&processor->manufacturer_data,24);
	if(ret<0){
		printk("ad_manufacturer_data get false !\r\n");
		memset(&processor->manufacturer_data,48,24);
	}
	printk("ad_manufacturer_data:%s\r\n",processor->manufacturer_data);
	ret=nvram_config_get_factory("dev_type",&processor->dev_type,16);
	if(ret<0){
		printk("dev_type get false !\r\n");
		memset(&processor->dev_type,70,16);
	}
	ret=nvram_config_get_factory("reserved_buff",&processor->reserved_buff,50);
	if(ret<0){
		printk("reserved_buff get false !\r\n");
		memset(&processor->reserved_buff,0,50);
	}
	ret=nvram_config_get_factory("factory_mode",&processor->factory_mode,1);
	if(ret<0){
		printk("factory_mode get false !\r\n");
		processor->factory_mode='0';
	}
	ret=nvram_config_get("user_mode",&processor->user_mode,1);
	if(ret<0){
		printk("get_user_mode false !\r\n");
		processor->user_mode=2;
	}
	ret=nvram_config_get_factory("hw_dev",&processor->hw_dev,1);
	if(ret<0){
		printk("get_hw_dev false !\r\n");
		processor->hw_dev='0';
		nvram_config_set_factory("hw_dev",&processor->hw_dev,1);
	}
	//读取应用区配置
	ret=nvram_config_get("usb_safe_state",&processor->usb_safe_state,1);
	if(ret<0){
		printk("get_usb_safe false !\r\n");
		processor->usb_safe_state=0;
	}
	ret=nvram_config_get("log_onoff",&processor->log_onoff,1);
	if(ret<0){
		printk("log_onoff false !\r\n");
		processor->log_onoff=1;
	}
	ret=nvram_config_get("ble_mac_ctl",&processor->ble_mac_ctl,7);
	if(ret<0){
		printk("ble_mac_ctl false !\r\n");
		memset(&processor->ble_mac_ctl,0,7);
	}
	// ret=nvram_config_get("record_send_file_way",&processor->record_send_file_way,1);
	// if(ret<0){
	// 	printk("record_send_file_way false !\r\n");
	// 	processor->record_send_file_way=0x0;
	// }
	ret=nvram_config_get("record_send_state",&processor->record_send_state,1);
	if(ret<0){
		printk("record_send_state false !\r\n");
		processor->record_send_state=0x10;
	}
	processor->pro_record_send_state=processor->record_send_state;
	ret=nvram_config_get("ta202_record_falg",&processor->ta202_record_falg,1);
	if(ret<0){
		printk("ta202_record_falg false !\r\n");
		processor->ta202_record_falg=0x00;
	}
	processor->pro_ta202_record_falg=processor->ta202_record_falg;
	// ret=nvram_config_get("record_mode_falg",&processor->record_mode_falg,1);
	// if(ret<0){
	// 	printk("record_mode_falg false !\r\n");
	// 	processor->record_mode_falg=0x01;
	// }
	processor->pro_record_mode_falg=processor->record_mode_falg;

	ret=nvram_config_get("MCU_202_Ver",&processor->MCU_202_Ver,4);
	if(ret<0){
		printk("MCU_202_Ver false !\r\n");
		memset(&processor->MCU_202_Ver,0,4);
		processor->MCU_202_Ver_state=1;
	}
	ret=nvram_config_get("TL8711_Ver",&processor->TL8711_Ver,4);
	if(ret<0){
		printk("TL8711_Ver false !\r\n");
		memset(&processor->TL8711_Ver,0,4);
		processor->TL8711_Ver_state=1;
	}
	ret=nvram_config_get("FW3085_Ver",&processor->FW3085_Ver,4);
	if(ret<0){
		printk("FW3085_Ver false !\r\n");
		memset(&processor->FW3085_Ver,0,4);
	}
	ret=nvram_config_get("dev_ota_state_falg",&processor->dev_ota_state_falg,1);
	if(ret<0){
		printk("dev_ota_state_falg false !\r\n");
		processor->dev_ota_state_falg=0;
	}
	ret=nvram_config_get("record_gain",&processor->record_gain,2);
	if(ret<0){
		printk("record_gain false !\r\n");
		processor->record_gain[0]=2;//7db
		processor->record_gain[1]=4;//24db
	}
	ret=nvram_config_get("batt_level",&processor->batt_level,1);
	if(ret<0){
		printk("batt_level false !\r\n");
		processor->batt_level=50;
	}
}
void userapp_init(void)
{
	t_media_processor *processor = get_processor_struct();
	int ret = 0;
	processor->record_path="/SD:/record";//"/NOR:/record";//
	// processor->num_file=0;
	// processor->p_audio_record.mic_recoder->audio_stream=NULL;
	processor->charge_state=get_state_power();
	create_folder(processor->record_path);
	create_folder("/SD:/ta202_ota");
	processor->max_record_time=RECORD_MAX_TIME;//300;//默认5小时
	for(int i=0;i<SEM_NUMBER;i++){
		k_sem_init(&processor->user_sem[i],0,1);
	}
	au_upload_k_tid = start_audio_upload_task();
	k_thread_name_set(au_upload_k_tid, "audio_upload_thread");
	send_file_k_tid = start_send_file_task();
	k_thread_name_set(send_file_k_tid, "send_file_upload_thread");
	record_sign_file_k_tid = start_record_sign_file_task();
	k_thread_name_set(record_sign_file_k_tid, "record_sign_file_thread");
	user_log_file_k_tid = start_user_log_file_task();
	k_thread_name_set(user_log_file_k_tid, "user_log_file_thread");
	ret = log_write_srv_init();
	if(ret < 0){
		printk("log_write_srv_init failed %d\n", ret);
	}
	else{
		printk("log_write_srv_init success\n");
	}
	system_request_fast_standby();
	ble_conected_hr_timer_init();
	wkt_voice_with_ble_task_start();
	pro_init_ta202_record_task_init();//spi数据处理的线程初始化
	// k_delayed_work_init(&processor->delay_202_record_set, delay_202_record_set_callback);
	k_delayed_work_init(&processor->delay_set_file_send, delay_set_file_send_callback);
	// g_spi_acts_dev=device_get_binding(CONFIG_SPI_3_NAME);
	// set_202_power_onoff(0);//202断电
	// SET_GPIO_LOW(16);
#ifdef record_from_audio 
	audio_record_t_init(&processor->p_audio_record);
#endif
	processor->rtc_power_off_config.cb_fn=rtc_dealy_poweroff;
	processor->rtc_power_off_config.cb_data=NULL;
	hrtimer_poweroff_init();
	user_dwork_init();
	extern void user_art_init(void);
    user_art_init();
	// ota_file_start();
	// k_mutex_init(&processor->record_mutex);
	uint8_t ver_state[5]="V1.6";//"V694";
	printk("fw ver %s\n",ver_state);
	event_type_code_save(0XE9,(processor->FW3085_Ver[1]-30)*10+(processor->FW3085_Ver[3]-30));
	if(processor->dev_ota_state_falg==1){
		if(strncmp(&processor->FW3085_Ver[0], ver_state, 4)!=0){//ota成功了
			// snprintf(&processor->FW3085_Ver[0], 5, "%s", ver_state);
			printk("oled ver %s ,new ver %s",&processor->FW3085_Ver[0],ver_state);
			ret=nvram_config_set("FW3085_Ver",&processor->FW3085_Ver[0],4);
			if(ret<0){
				printk("FW3085_Ver false !\r\n");
				// memset(&processor->FW3085_Ver,0,4);
			}
			printk("ota success\r\n");
			event_type_code_save(0XA0,0X3D);
			processor->MCU_202_Ver_state=1;
			processor->TL8711_Ver_state=1;
			extern void ver_send(void);
			ver_send();//获取更新版本号，如果连接上的话自动上传版本
		}
	}
	snprintf(&processor->FW3085_Ver[0], 5, "%s", ver_state);
	if(processor->dev_ota_state_falg==1){
		processor->dev_ota_state_falg=0;
		if(nvram_config_set("dev_ota_state_falg",&processor->dev_ota_state_falg,1)<0){
			printk("dev_ota_state_falg set false !\r\n");
		}
	}
	event_type_code_save(0XEC,(processor->FW3085_Ver[1]-30)*10+(processor->FW3085_Ver[3]-30));
	printk("check later fw ver %s\n",ver_state);
	model_write_file();
//	k_delayed_work_init(&processor->ble_wake_lock_work,ble_wake_lock_pro);
	
	// Initialize userapp view module
	// sys_wake_lock(DISPLAY_WAKE_LOCK_USER);
	// ret = userapp_view_init();
	// if (ret < 0) {
	// 	printk("userapp_view_init failed %d\n", ret);
	// }
	// else {
	// 	printk("userapp_view_init success\n");
	// }
}
K_SEM_DEFINE(record_stop_sem,0,1);
void record_stop_give_sem(void){
	k_sem_give(&record_stop_sem);
}
void record_stop_take_sem(void){
	k_sem_take(&record_stop_sem,K_FOREVER);
}

