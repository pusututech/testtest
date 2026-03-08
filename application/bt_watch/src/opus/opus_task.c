#include "wkt.h"
#include "kernel.h"
#include "sys_clock.h"
#include "acts_ringbuf.h"


#include <os_common_api.h>
#include <sys/sys_heap.h>
#include <ui_mem.h>
#include <assert.h>
#include <ringbuff_stream.h>
#include <stdio.h>

#include "opus.h"
#include "noise_cancel.h"
#include "mcu_ta202.h"
#include <kernel.h>
#include "sys_wakelock.h"
#include "userapp.h"
#ifdef CONFIG_USER_AES_256_GCM
#include "aes_256_gcm.h"
#endif
extern const char *k_thread_state_str(k_tid_t thread_id);
extern k_tid_t ta202_encode_k_tid;
// static const short pcm[320] =
//         {
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,  1792,  1799,  1799,
//               1799,  1799,  1799,  1799,  1799,  1799,  1799,  1799,  1799,
//               1799,  1799,  1799,  1799,  1799,     0, 25600,  1799,  1799,
//               1799,  1799,  1799,  1799,  1799,  1799,  1799,  1799,  1799,
//               1799,  1799,  1799,  1799,     7,     0,   255,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0, 32767,    -1,
//                  0,     0,     0,   100,     0, 16384,     0,     0,     0,
//                  0,     0,     0,     4,     0,     0,  -256,   255,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,-32768,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,   128,     0,     0,     0,     0,
//                  0,     0,     0,     0,  -256,     0,     0,    32,     0,
//                  0,     0,     0,     0,     0,     0,  4352,     4,   228,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,  5632,     0,     0,
//                  0,     0,-32768,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,   256,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//              -3944, 10500,  4285, 10459, -6474, 10204, -6539, 11601, -6824,
//              13385, -7142, 13872,-11553, 13670, -7725, 13463, -6887,  7874,
//              -5580, 12600, -4964, 12480,  3254, 11741, -4210,  9741, -3155,
//               7558, -5468,  5431, -1073,  3641, -1304,     0,    -1,   343,
//                 26,     0,     0,   150,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,     0,     0,     0,     0,     0,     0,
//                  0,     0,     0,  1799,  1799,  1799,  1799,  1799, -2553,
//                  7,  1792,  1799,  1799,  1799,  1799,  1799,  1799,  1799,
//               1799,  1799,  1799,  1799, -9721
//         };
// void * opus_mem_alloc(size_t size)
// {
// 	return opus_alloc(size);
// }
/*
 * ==============================================================================
 * Opus 编码器/解码器实例 - 核心编码资源管理
 * ==============================================================================
 *
 * 全局编码器/解码器实例:
 * - encoder: Opus编码器实例指针，用于PCM到Opus的压缩编码
 * - decoder: Opus解码器实例指针，用于Opus到PCM的解压缩解码
 * - Steal_time: 时间控制变量，用于编码帧时间管理
 *
 * 生命周期管理:
 * - 在录音开始时创建编码器实例
 * - 在播放开始时创建解码器实例
 * - 在录音/播放结束时销毁实例释放资源
 *
 * 编码参数:
 * - 采样率: 16kHz (支持8/12/16/24/48kHz)
 * - 声道模式: 单声道或立体声自适应
 * - 应用模式: OPUS_APPLICATION_RESTRICTED_LOWDELAY (低延迟模式)
 * - 比特率: 16kbps * 声道数 (自适应调整)
 */
static OpusEncoder *encoder=NULL;
static OpusDecoder *decoder=NULL;
static int Steal_time=0;
//extern OpusEncoder *wkt1_opus_encoder_open(u16_t one_pice_pcm);
/*
 * ==============================================================================
 * Opus编码器创建函数 - 初始化音频压缩引擎
 * ==============================================================================
 *
 * 功能描述:
 * - 创建并配置Opus编码器实例，用于PCM音频数据的实时压缩
 * - 根据输入参数自动选择合适的编码帧大小和声道配置
 * - 配置专业的编码参数以优化语音质量和压缩效率
 *
 * 在音频数据流中的角色:
 * 1. 接收来自TA202模块的PCM音频数据
 * 2. 根据应用场景选择合适的编码参数
 * 3. 输出压缩后的Opus数据，大幅减少传输带宽
 * 4. 为WiFi/BLE传输提供优化后的音频数据
 *
 * 编码流程:
 * PCM数据(16kHz) -> Opus编码器 -> 压缩数据 -> 网络传输
 *
 * @param one_pice_pcm: 每帧PCM数据的采样点数，决定编码帧时长
 * @return: 成功创建的Opus编码器实例指针，失败返回NULL
 */
OpusEncoder *wkt1_opus_encoder_open(u16_t one_pice_pcm)
{	
	int err;
	u16_t FRAMSIZE_ = 0;
	t_media_processor *processor = get_processor_struct();
	
	/* 
	 * 声道模式选择
	 * data=1: 单声道模式 (user_mode != 2)
	 * data=2: 立体声模式 (user_mode == 2)
	 */
	uint8_t data=(processor->user_mode==2)?2:1;
	Steal_time=one_pice_pcm*(40/40)*data; // 计算时间控制参数
	printk("wkt1_opus_encoder_open:%d\n",data);
	
	/*
	 * =========================================================================
	 * 帧大小配置 - 根据PCM数据长度选择合适的Opus帧时长
	 * =========================================================================
	 */
	if(data==1){ // 单声道模式下的帧大小配置
		switch(one_pice_pcm)
		{
			case 320:  // 320 samples = 20ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_10_MS;
				break;
			case 640:  // 640 samples = 40ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_20_MS;
				break;
			case 1280: // 1280 samples = 80ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_40_MS;
				break;
			case 1920: // 1920 samples = 120ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_60_MS;
				break;
			case 2560: // 2560 samples = 160ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_80_MS;
				break;
			case 3200: // 3200 samples = 200ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_100_MS;
				break;
			case 3840: // 3840 samples = 240ms @ 16kHz
				FRAMSIZE_ = OPUS_FRAMESIZE_120_MS;
				break;
			default:
				printk("error:wrong one_pice_pcm:%d\n",one_pice_pcm);
				break;
		}
	}else if(data==2){ // 立体声模式下的帧大小配置
		switch(one_pice_pcm)
		{
			case 640:  // 立体声每声道320 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_10_MS;
				break;
			case 1280: // 立体声每声道640 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_20_MS;
				break;
			case 2560: // 立体声每声道1280 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_40_MS;
				break;
			case 3840: // 立体声每声道1920 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_60_MS;
				break;
			case 5120: // 立体声每声道2560 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_80_MS;
				break;
			case 6400: // 立体声每声道3200 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_100_MS;
				break;
			case 7680: // 立体声每声道3840 samples
				FRAMSIZE_ = OPUS_FRAMESIZE_120_MS;
				break;
			default:
				printk("error:wrong one_pice_pcm:%d\n",one_pice_pcm);
				break;
		}
	}

	/* 
	 * =========================================================================
	 * Opus编码器实例创建 - 核心编码引擎初始化
	 * =========================================================================
	 */
	OpusEncoder *encoder = NULL;
	encoder = opus_encoder_create(16000, data, OPUS_APPLICATION_RESTRICTED_LOWDELAY, &err);
	// 参数说明:
	// 16000: 采样率16kHz (电话质量)
	// data: 声道数(1=单声道, 2=立体声)
	// OPUS_APPLICATION_RESTRICTED_LOWDELAY: 低延迟应用模式
	if (err<0) printk("opus encoder create NG:%d\n",err);
	else printk("opus encoder create OK\n");

	/* 
	 * =========================================================================
	 * 编码参数配置 - 优化音频质量和传输效率
	 * =========================================================================
	 */
    
    // 设置比特率：16kbps * 声道数
    if (opus_encoder_ctl(encoder, OPUS_SET_BITRATE(data*16000)) != OPUS_OK) {
        printk("Failed to set bitrate\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 设置最大带宽：全频带支持
    if (opus_encoder_ctl(encoder, OPUS_SET_MAX_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND)) != OPUS_OK) {
        printk("Failed to set max bandwidth\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 禁用可变比特率(VBR)，使用固定比特率保证传输稳定性
    if (opus_encoder_ctl(encoder, OPUS_SET_VBR(0)) != OPUS_OK) {
        printk("Failed to set VBR\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 禁用VBR约束
    if (opus_encoder_ctl(encoder, OPUS_SET_VBR_CONSTRAINT(0)) != OPUS_OK) {
        printk("Failed to set VBR constraint\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 设置编码复杂度：1 (低复杂度，平衡CPU使用率和压缩效率)
    if (opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(1)) != OPUS_OK) {
        printk("Failed to set complexity\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 设置信号类型：语音信号优化
    if (opus_encoder_ctl(encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE)) != OPUS_OK) {
        printk("Failed to set signal\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }

    // 强制声道数设置
    if (opus_encoder_ctl(encoder, OPUS_SET_FORCE_CHANNELS(data)) != OPUS_OK) {
        printk("Failed to set force channels\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 禁用带内前向纠错(FEC)，减少数据开销
    if (opus_encoder_ctl(encoder, OPUS_SET_INBAND_FEC(0)) != OPUS_OK) {
        printk("Failed to set inband FEC\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
    
    // 禁用预测，简化编码过程，降低延迟
    if (opus_encoder_ctl(encoder, OPUS_SET_PREDICTION_DISABLED(1)) != OPUS_OK) {
        printk("Failed to disable prediction\n");
        opus_encoder_destroy(encoder);
        return NULL;
    }
	
	// 设置专家级帧时长配置
	opus_encoder_ctl(encoder, OPUS_SET_EXPERT_FRAME_DURATION(FRAMSIZE_));

    return encoder;
}


s8_t wkt_opus_encoder_init(void)
{
	// opus_mem_init();

	if(decoder){
		opus_decoder_destroy(decoder);
		decoder = NULL;
	}
	
	if(encoder){
		opus_encoder_destroy(encoder);
		encoder = NULL;
	}
	encoder = wkt1_opus_encoder_open(one_pice_pcm_len);
	if (encoder==NULL)
   {
	  printk( "Cannot create encoder\n");
	  return -1;
   }
	return 1;
}


s8_t wkt_opus_encode(s16_t *pcm_data, int pcm_len, u8_t *encode_data, u32_t encode_data_size)
{
	if (pcm_data == NULL)
	{
		printk("wkt_opus_encode: s16_pcm_data is null\n");
		return -1;
	}
	if (encode_data == NULL)
	{
		printk("wkt_opus_encode: encode_data is null\n");
		return -1;
	}
	if (pcm_len < 320)
	{
		printk("wkt_opus_encode: pcm_data_len:%d < min_pcm_len:320\n", pcm_len);
		return -1;
	}
	if (encode_data_size < (pcm_len / 2))
	{
		printk("wkt_opus_encode: encode_buf_len:%d < min_encode_len:%d\n", encode_data_size, pcm_len / 2);
		return -1;
	}
	return opus_encode(encoder, pcm_data, pcm_len / 2, encode_data, encode_data_size);
}


s8_t wkt_opus_encoder_destroy(void)
{
if(encoder){
	opus_encoder_destroy(encoder);
	Steal_time=0;
	printk("opus encoder destroy\n");
	encoder = NULL;
}
	return 1;
}


s8_t wkt_opus_decoder_init(void)
{
	if(decoder){
		opus_decoder_destroy(decoder);
		decoder = NULL;
	}
	
	if(encoder){
		opus_encoder_destroy(encoder);
		encoder = NULL;
	}
	int err=0;
	decoder = opus_decoder_create(16000, 2, &err);
	if(decoder == NULL)
	{
		printk( "Cannot create decoder: %d\n",err);
		opus_decoder_destroy(decoder);
		return -1;
	}
	return 1;
}

s8_t wkt_opus_decode(u8_t *encode_data ,s32_t encode_data_len , s8_t *pcm_data ,u32_t pcm_data_size)
{
	if(encode_data==NULL){
		printk("wkt_opus_decode:encode_data is null\n");
		return -1;
	}
	/*if(pcm_data==NULL){
		printk("wkt_opus_decode:pcm_data is null\n");
		return -1;
	}
	if(encode_data_len<20){
		printk("wkt_opus_decode:pcm_data_len:%d<min_pcm_len:20\n",encode_data_len);
		return -1;
	}
	if(pcm_data_size<(encode_data_len*16)){
		printk("wkt_opus_decode:encode_buf_len:%d<min_encode_len:%d\n",pcm_data_size,encode_data_len*16);
		return -1;
	}
	*/
	return opus_decode(decoder, encode_data,encode_data_len, (s16_t *)pcm_data, pcm_data_size, 0);
}

s8_t wkt_opus_decoder_destroy(void)
{
if(decoder){
	
	opus_decoder_destroy(decoder);
	printk("1234455566777\n\n");
	decoder = NULL;
}
	return 1;
}
K_SEM_DEFINE(stream_sem,0,1);

#define WKT_VOICE_WITH_BLE_TASK_STACK_SIZE 30000
#define WKT_VOICE_WITH_BLE_TASK_PRIORITY 15

K_SEM_DEFINE(opus_write_sem,0,1);
#define OPUS_WRITE_TASK_STACK_SIZE 30000
#define OPUS_WRITE_TASK_PRIORITY 14


static s8_t pcm_buf[one_pice_pcm_len*2];
static u8_t encoder_buf[one_pice_enc_len];

static u8_t opus_status=opus_status_idle;

#define opus_do_pow 3
static char opus_do_cache[1<<opus_do_pow];

ACTS_RINGBUF_DEFINE_POW2(opus_do_rbf, opus_do_cache, opus_do_pow);

static void opus_do_read(u8_t *buf)
{
	acts_ringbuf_get(&opus_do_rbf, buf, 1);
}

static void opus_do_write(u8_t *buf)
{
	acts_ringbuf_put(&opus_do_rbf, buf, 1);
}

static uint32_t opus_do_peek_all(u8_t *buf)
{
	 return acts_ringbuf_peek(&opus_do_rbf, buf, 1<<opus_do_pow);
}

u8_t get_opus_status(void){return opus_status;}

#define OPUS_DATA_BUF_LEN 6400*2

typedef struct{
	u8_t data[OPUS_DATA_BUF_LEN];
	u8_t data2[1000*129];
#ifdef CONFIG_USER_AES_256_GCM
	u8_t data1[OPUS_DATA_BUF_LEN];
	u8_t data3[OPUS_DATA_BUF_LEN];
#endif
	uint32_t write_len;
	uint32_t read_len;
}opus_data_t;
opus_data_t opus_data;
extern void show_reg(u8_t *data, u16_t length);
/*
 * ==============================================================================
 * Opus编码主循环 - 音频数据处理核心线程
 * ==============================================================================
 *
 * 功能描述:
 * - 这是录音卡项目中最重要的音频处理线程之一
 * - 负责接收PCM数据流，进行Opus编码，并输出压缩数据
 * - 管理编码器的生命周期和状态转换
 *
 * 在完整音频流水线中的角色:
 * 硬件采集 -> SPI传输 -> PCM缓冲 -> Opus编码 -> 加密 -> 网络传输
 *                          ↑
 *                  wkt_voice_with_ble_loop (本函数)
 *
 * 数据处理流程:
 * 1. 从环形缓冲区获取编码命令
 * 2. 根据命令类型执行对应操作(初始化/编码/销毁/解码)
 * 3. opus_do_encode: 主编码循环，读取PCM数据进行实时压缩
 * 4. opus_do_decode: 解码循环(用于播放功能)
 *
 * 多模式支持:
 * - SPI模式: 从TA202模块接收已编码的Opus数据
 * - 直采模式: 直接对PCM数据进行Opus编码
 * - 本地编码模式: 使用硬件NDP120进行编码
 *
 * 线程同步:
 * 使用stream_sem信号量控制执行，确保数据处理的实时性和顺序性
 */
static void wkt_voice_with_ble_loop(void *parama1, void *parama2, void *parama3)
{	
	//u32_t start_time;
	//u32_t stop_time;
	//u32_t nanoseconds_spent;
	struct fs_file_t fs_write_file;    // 文件操作句柄，用于解码测试
	u8_t opus_do=opus_do_nothing;      // 操作命令类型(编码/解码/初始化等)
	char file_out[50], c[] = "opus_test.pcm";  // 解码输出文件名
	// uint32_t encoder_time_start,encoder_time_end;
	t_media_processor *processor = get_processor_struct();  // 获取全局处理器结构
	int ret = -1;  // 函数返回值存储
	// static int cnt=0;
	
	/*
	 * 主循环 - 持续监听opus操作命令
	 * 采用信号量机制，确保命令处理的同步性
	 */
	while(1)
	{
		k_sem_take(&stream_sem, K_FOREVER);  // 等待处理信号，阻塞直到有命令
		opus_do_read(&opus_do);              // 从环形缓冲区读取命令类型
		printk("opus cmd:%d\n",opus_do);   // 调试输出命令类型
		
		/*
		 * 命令分发器 - 根据命令类型执行对应操作
		 * 支持编码/解码/初始化/销毁等核心功能
		 */
		switch(opus_do){
			/*opus编码*/
			case opus_do_encode:													//编码
				if(opus_status == opus_status_encoder_ready){						//处于编码待机状态		
					opus_status = opus_status_encoding;								//变为编码状态

					stream_flush(processor->opus_stream);
					/*
					 * ===== 实时编码主循环 =====
					 * 持续读取PCM数据并进行Opus编码
					 * 循环直到录音状态变为IDLE
					 */
					do{
						/* 
						 * 数据源选择 - 支持多种录音模式
             * - 模式0x01/0x10: 从SPI接收AAC206/TA202芯片的PCM数据
             * - 模式0x11: 从ATS3089主控直采麦克风PCM数据
						 */
						if(processor->record_mode_falg!=0x11){
							// 模式A: SPI接收模式 (从TA202模块)
							ret = stream_read(processor->spi_pcm_stream, pcm_buf, one_pice_pcm_len);
							if(ret==one_pice_pcm_len){
								ta202_record_spi_trans_write_sem_give();  // 通知TA202可以继续发送
							}
							// printk("get_spi_len:%d\n",stream_get_length(processor->spi_pcm_stream));
						}
						else if(processor->record_mode_falg==0x11){
							// 模式B: 直接麦克风采集模式
							ret = stream_read(processor->p_audio_record.mic_recoder->audio_stream, pcm_buf, one_pice_pcm_len);
								
							// printk("get_pcm_len:%d\n",stream_get_length(processor->p_audio_record.mic_recoder->audio_stream));
						}
						
						/* 
						 * 读取结果处理
						 * ret < 0: 流读取错误
						 * ret = 0: 无数据可读
						 * ret > 0: 成功读取数据
						 */
						if(ret<0){
							// printk("stream_read file ret:%d\n",ret);
							os_sleep(10);  // 等待10ms后重试
						}
						else if(ret==0){
							os_sleep(5);   // 等待5ms后重试
						}
						else if(ret>0){
							// 成功读取PCM数据，开始处理
							
							/* 时间管理 - 直接采集模式下的特殊处理 */
							if(Steal_time>0&&processor->record_mode_falg==0x11){
								Steal_time-=ret;  // 减少剩余时间
								printk("Steal_time:%d\n",Steal_time);
							}
							else{
								// VAD(语音活动检测)时间统计
								processor->record_vad_time+=ret;
								fs_part_202();  // 文件系统相关操作
								
								/* 
								 * ========== PCM数据编码处理 ==========
								 * 这是最核心的音频压缩步骤
								 */
								// encoder_time_start = os_uptime_get_32();
								if(!processor->user_encode){
									// 软件Opus编码: PCM -> Opus压缩数据
									ret=wkt_opus_encode((s16_t *)pcm_buf, one_pice_pcm_len, opus_data.data, one_pice_pcm_len);
								}
								// printk("encode:%d\n",ret);
								
								/* 编码结果处理 */
								if(ret<0){
									printk("wkt_opus_encode fail:%d\n",ret);
								}
								else{
									// 编码成功，处理压缩数据
									// printk("opus len:%d\n",ret);
									// show_reg(opus_data.data, ret);
									// encoder_time_end = os_uptime_get_32();
									// printk("encoder time:%d\n",encoder_time_end-encoder_time_start);
									
								/* 
								 * ========== 数据加密管线 ==========
								 * Opus编码数据 -> 加密 -> 网络传输准备
								 */
							#ifdef CONFIG_USER_AES_256_GCM
								// AES-GCM加密模式
								if(ret>one_pice_pcm_len){ret=one_pice_enc_len;}
								
								// 第1步: 将Opus数据写入加密流
								ret = stream_write(processor->encrypt_stream, opus_data.data, ret);
								if(ret>0){
									// 第2步: 从加密流读取待加密数据
									ret=stream_read(processor->encrypt_stream, opus_data.data3, ret);
									if(ret>0){
										// 第3步: AES-GCM加密处理
										if(encrypt_update(&aes256gcm,opus_data.data3,ret,opus_data.data1)!=0){
											printk("encrypt_update err:%d\n",ret);
										}
										
										// 第4步: 将加密数据写入输出流
										if(!processor->user_encode){
											// 压缩模式: 写入加密的Opus数据
											stream_write(processor->opus_stream, opus_data.data1, ret);
										}
										else{
											// 原始模式: 写入加密的PCM数据
											stream_write(processor->opus_stream, pcm_buf, ret);
										}
										}
									}
							#else
								// 无加密模式
								if(!processor->user_encode){
									// 压缩模式: 直接输出Opus数据
									stream_write(processor->opus_stream, opus_data.data, ret);
								}
								else{
									// 原始模式: 直接输出PCM数据
									stream_write(processor->opus_stream, pcm_buf, ret);
								}
							#endif
									// stream_write(processor->opus_stream, pcm_buf, ret);
									
									/* 
									 * 通知opus_write_loop线程有新数据可写
									 * 该线程负责将数据写入存储或发送到网络
									 */
									k_sem_give(&processor->user_sem[OPUS_WRITE_SEM]);
									// printk("success\n");
								}
							}
						}
					}while(processor->record_state!=RECORD_IDLE);  // 继续循环直到录音停止
					opus_status=opus_status_encoder_ready;														//变为编码待机状态
				}else{printk("err:opus encoder not ready !!\n");}
			break;

			/*opus编码初始化*/
			case opus_do_encoder_init:												//编码初始化
				if(opus_status == opus_status_idle){
					/* 
					 * 创建Opus编码器实例
					 * 只有在idle状态下才允许初始化，确保编码器生命周期管理
					 */
					if(wkt_opus_encoder_init()==1)opus_status=opus_status_encoder_ready;						//变为编码待机状态
					printk("opus encoder init\n");
					opus_data.write_len=0;  // 重置数据长度计数器
				}else{printk("err:opus encoder init fail :%d !!\n",opus_status);}
			break;

			/*opus编码销毁*/
			case opus_do_encoder_destory:											//编码销毁
				if(opus_status == opus_status_encoder_ready){
					/* 
					 * 销毁Opus编码器实例
					 * 释放编码资源，回到idle状态等待下次初始化
					 */
					if(wkt_opus_encoder_destroy()==1)opus_status=opus_status_idle;								//变为idle状态
					printk("opus encoder destory \n");
				}else{printk("err:opus encoder destory fail :%d !!\n",opus_status);}
			break;

			/*opus解码*/
			case opus_do_decode:													//解码
				if(opus_status == opus_status_decoder_ready){													//处于解码待机状态
					opus_status=opus_status_decoding;	//变为解码状态
					//wkt_cancel_stop_playback_delaywork();
					printk("wkt0\n");
					
					/* 
					 * 解码功能主要用于测试和播放
					 * 将压缩的Opus数据解码回PCM格式
					 */
					sprintf(file_out,"/SD:/record/%s", c);//目录存储文件
					ret = fs_open(&fs_write_file, file_out, FS_O_WRITE);
					printk("wkt1\n");
					
					/* 
					 * 解码主循环 - 用于音频播放
					 * 从Opus文件读取压缩数据 -> 解码为PCM -> 写入PCM文件
					 * 循环直到BLE连接断开
					 */
					do{						
						fs_read(&processor->fs_send_file, encoder_buf, 80);  // 读取80字节Opus数据
						show_reg(encoder_buf, 80);                        // 调试输出Opus数据
						wkt_opus_decode(encoder_buf, 80, pcm_buf, 1280);  // Opus解码为PCM
						show_reg(pcm_buf, 80);                          // 调试输出PCM数据
						fs_write(&fs_write_file, pcm_buf, 80);          // 写入PCM文件用于播放
						
						printk("wkt\n");
					}while(processor->ble_conected);  // BLE连接维持期间持续解码
					
					fs_close(&fs_write_file);
					//wkt_start_stop_playback_delaywork();
					opus_status=opus_status_decoder_ready;														//变为解码待机状态
				}else{printk("err:opus decoder not ready !!\n");}
			break;

			/*opus解码初始化*/
			case opus_do_decoder_init:												//解码初始化
				if(opus_status == opus_status_idle){
					/*
					 * 创建Opus解码器实例
					 * 用于音频播放功能，将接收到的Opus数据解码为PCM
					 */
					if(wkt_opus_decoder_init()==1)opus_status=opus_status_decoder_ready;						//变为解码待机状态
					opus_data.read_len=0;   // 重置读取长度计数器
					//wkt_voice_rbf_write(opus_data.data,opus_data.write_len);
					printk("opus decoder init\n");
				}else{printk("err:opus decoder init fail :%d !!\n",opus_status);}
			break;

			/*opus解码销毁*/
			case opus_do_decoder_destory: 											//解码销毁
				if(opus_status == opus_status_decoder_ready){
					/*
					 * 销毁Opus解码器实例
					 * 释放解码资源，返回到idle状态
					 */
					if(wkt_opus_decoder_destroy()==1)opus_status=opus_status_idle;								//变为idle状态
					printk("opus decoder destory \n");
				}else{printk("err:opus decoder destroy fail :%d !!\n",opus_status);}
			break;
			default :
				printk("err:opus decoder wrong cmd:%d !!\n",opus_do);
			break;
			}
	}
}

void wkt_stream_sem_give(u8_t sth)
{
	u8_t opus_do_all[1<<opus_do_pow]={opus_do_nothing};
	u8_t i=0;
	u8_t no_write = 0;
	u8_t ring_len = 0;
	ring_len=opus_do_peek_all(opus_do_all);
	for(i=0;i<ring_len;i++)
	{
		if((opus_do_all[i]==sth)&&((sth==opus_do_decode)||(sth==opus_do_encode)))
			no_write = 1;
	}
	if(no_write == 0){
		opus_do_write(&sth);
	}	
	
	k_sem_give(&stream_sem);
}
/*
 * ==============================================================================
 * Opus数据写入线程 - 存储和网络传输分发器
 * ==============================================================================
 *
 * 功能描述:
 * - 负责将编码完成的音频数据写入存储或发送到网络
 * - 作为opus编码流水线的下游处理环节
 * - 根据录音模式选择不同的写入策略
 *
 * 在完整音频流水线中的角色:
 * 硬件采集 -> SPI传输 -> PCM缓冲 -> Opus编码 -> 加密 -> opus_write_loop -> 存储/网络
 *                                                               ↑
 *                                                       (本函数)
 *
 * 数据处理模式:
 * 1. 模式A (record_mode_falg!=0x01): 写入到eMMC存储
 * 2. 模式B (record_mode_falg==0x01): TA202本地编码文件写入
 *
 * 线程同步:
 * 使用OPUS_WRITE_SEM信号量，由wkt_voice_with_ble_loop触发执行
 */
static void opus_write_loop(void *parama1, void *parama2, void *parama3)
{	
	t_media_processor *processor = get_processor_struct();  // 获取全局处理器结构
	int ret = -1;      // 函数返回值存储
	int space=-1;      // 流数据长度存储
	
	/* 
	 * 主循环 - 持续监听写入信号
	 * 等待wkt_voice_with_ble_loop线程的写入通知
	 */
	while(1)
	{
		// 等待编码线程通知有新数据可写，阻塞直到收到信号
		k_sem_take(&processor->user_sem[OPUS_WRITE_SEM], K_FOREVER);
		
		/*
		 * ===== 模式A: 其他编码写盘模式 =====
		 * 处理非TA202本地编码的数据写入
		 * 通常用于软件编码或外部数据源
		 */
		if(processor->record_mode_falg!=0x01){//其他编码写盘
			// 获取opus_stream中待写入的数据量
			space=stream_get_length(processor->opus_stream);
			
			// 批量写入策略：当数据量达到128KB时执行写入
			// 这样可以减少频繁的小文件写入操作，提高存储效率
			if(space>=1000*128){
				printk("space:%d\n",space);  // 调试输出待写入数据量
				
				// 从opus_stream读取所有待处理数据
				ret = stream_read(processor->opus_stream, opus_data.data2, space);
				
				if(ret<0){
					// os_sleep(5);
					printk("stream_read file ret:%d\n",ret);  // 读取失败
				}
				else if(ret>0){
					// 成功读取编码数据，写入到输出流(存储或网络)
					ret=stream_write(processor->enc_out_stream, opus_data.data2, ret);
					
					if(ret<=0){
						// os_sleep(5);
						printk("stream_write file ret:%d\n",ret);  // 写入失败
					}
					// printk("wkt_opus_encode success\n");
				}
			}
		}
		
		/*
		 * ===== 模式B: 本地TA202编码写盘模式 =====
		 * 处理来自TA202硬件模块的编码数据
		 * 需要特殊的电源管理和同步控制
		 */
		else if(processor->record_mode_falg==0x01){//本地202编码写盘
			// 获取当前待写入数据量
			space=stream_get_length(processor->opus_stream);
			
			// 条件判断注释掉的代码显示原有的停止控制逻辑
			// if(((space>=1000*128)&&(processor->ta202_record_spi_ok_to_pro_stop==0))||
			// 	(processor->ta202_record_spi_ok_to_pro_stop==1)){
				
				printk("space:%d,flag:%d\n",space,processor->ta202_record_spi_ok_to_pro_stop);
				
				/* 电源管理: 获取唤醒锁，确保写入期间系统不休眠 */
				sys_wake_lock(PARTIAL_WAKE_LOCK);
				
				// 读取所有可用的编码数据
				ret = stream_read(processor->opus_stream, opus_data.data2, space);
				
				if(ret<0){
					// os_sleep(5);
					printk("stream_read file ret:%d\n",ret);  // 读取错误
				}
				else if(ret>0){
					// 处理模式判断，排除模式0x10
					if(processor->record_mode_falg!=0x10){
						printk("start emmc :%d\n",os_uptime_get_32());  // 记录写入开始时间
						
						// 写入编码数据到eMMC存储
						ret=stream_write(processor->enc_out_stream, opus_data.data2, ret);
						
						if(ret<=0){
							// os_sleep(5);
							printk("stream_write file ret:%d\n",ret);  // 写入错误
						}
						
						printk("stop emmc :%d\n",os_uptime_get_32());   // 记录写入结束时间
					}
				}
				
				// TA202停止控制逻辑(注释掉的代码)
				// if(processor->ta202_record_spi_ok_to_pro_stop==1){
				// 	k_sem_give(&processor->user_sem[TA202_STOP_SEM]);
				// 	processor->ta202_record_spi_ok_to_pro_stop=0;
				// }
				
				/* 释放唤醒锁，允许系统进入低功耗模式 */
				sys_wake_unlock(PARTIAL_WAKE_LOCK);
			//}
		}
	}
}
/*
 * 紧急停止写入函数 - 处理录音强制停止时的数据刷新
 * 确保所有缓冲的数据都被写入存储，防止数据丢失
 */
void stop_to_write(void){
	t_media_processor *processor = get_processor_struct();
	
	// 检查TA202写入停止标志，防止重复停止
	if(processor->ta202_record_spi_ok_to_write_stop==1){
        // sys_wake_unlock(PARTIAL_WAKE_LOCK);
        // os_thread_suspend(ta202_encode_k_tid);
		processor->ta202_record_spi_ok_to_write_stop=2;  // 设置为已处理状态
		ta202_record_spi_trans_write_sem_give();           // 通知TA202停止传输
		printk("ta202_write-------------------\n");
	}
	
	int ret = -1;
	int space=-1;
	
	// 获取剩余待写入的数据量
	space=stream_get_length(processor->opus_stream);
	printk("space:%d\n",space);
	
	// 读取并写入所有剩余数据
	ret = stream_read(processor->opus_stream, opus_data.data2, space);
	if(ret<0){
		// os_sleep(5);
		printk("stream_read file ret:%d\n",ret);
	}
	else if(ret>0){
		// 排除模式0x10的特殊情况
		if(processor->record_mode_falg!=0x10){
			ret=stream_write(processor->enc_out_stream, opus_data.data2, ret);
			if(ret<=0){
				// os_sleep(5);
				printk("stream_write file ret:%d\n",ret);
			}
		}
		// printk("wkt_opus_encode success\n");
	}
}

/*
 * TA202专用写入函数 - 优化硬件编码数据的写入
 * 提供专门的eMMC写入时序控制和调试信息
 */
void ta202_write(void){
	t_media_processor *processor = get_processor_struct();
	
	// TA202停止控制逻辑
	if(processor->ta202_record_spi_ok_to_write_stop==1){
        // sys_wake_unlock(PARTIAL_WAKE_LOCK);
        // os_thread_suspend(ta202_encode_k_tid);
		processor->ta202_record_spi_ok_to_write_stop=2;  // 状态转换
		ta202_record_spi_trans_write_sem_give();           // 信号通知
		printk("ta202_write-------------------\n");
	}
	
	int ret = -1;
	int space=-1;
	
	// 获取待写入数据量并执行写入操作
	space=stream_get_length(processor->opus_stream);
	// sys_wake_lock(PARTIAL_WAKE_LOCK);
	
	// 读取所有可用数据
	ret = stream_read(processor->opus_stream, opus_data.data2, space);
	if(ret<0){
		// os_sleep(5);
		printk("stream_read ret:%d\n",ret);
	}
	else if(ret>0){
		// 记录eMMC写入开始时间用于性能分析
		printk("start emmc :%d\n",os_uptime_get_32());
		
		// 批量写入到eMMC存储
		ret=stream_write(processor->enc_out_stream, opus_data.data2, ret);
		if(ret<=0){
			// os_sleep(5);
			printk("stream_write ret:%d\n",ret);
		}
		
		// 记录eMMC写入结束时间
		printk("stop emmc :%d\n",os_uptime_get_32());
	}
	// sys_wake_unlock(PARTIAL_WAKE_LOCK);
}

/*
 * 文件系统分区写入函数 - 用于文件系统层面的数据刷新
 * 负责将内存缓冲的数据写入到文件系统，确保数据持久化
 */
void fs_part_write(void){
	t_media_processor *processor = get_processor_struct();
	int ret = -1;
	int space=-1;
	
	// 获取待处理的数据量
	space=stream_get_length(processor->opus_stream);
	
	// 电源管理：确保写入期间系统保持唤醒
	sys_wake_lock(PARTIAL_WAKE_LOCK);
	
	// 执行数据读取和写入操作
	ret = stream_read(processor->opus_stream, opus_data.data2, space);
	if(ret<0){
		// os_sleep(5);
		printk("stream_read ret:%d\n",ret);
	}
	else if(ret>0){
		// 记录写入操作的时间戳
		printk("start emmc :%d\n",os_uptime_get_32());
		
		// 执行实际的文件系统写入
		ret=stream_write(processor->enc_out_stream, opus_data.data2, ret);
		if(ret<=0){
			// os_sleep(5);
			printk("stream_write ret:%d\n",ret);
		}
		
		// 记录写入完成时间
		printk("stop emmc :%d\n",os_uptime_get_32());
	}
	
	// 释放唤醒锁，允许系统进入低功耗状态
	sys_wake_unlock(PARTIAL_WAKE_LOCK);
}

struct k_thread voice_with_ble_thread_data;
K_THREAD_STACK_DEFINE(wkt_voice_with_ble_stack, WKT_VOICE_WITH_BLE_TASK_STACK_SIZE);

struct k_thread opus_write_thread_data;
K_THREAD_STACK_DEFINE(opus_write_stack, OPUS_WRITE_TASK_STACK_SIZE);

k_tid_t zss1,zss2;
void wkt_voice_with_ble_task_start(void)
{
	zss1=k_thread_create(&voice_with_ble_thread_data, wkt_voice_with_ble_stack, WKT_VOICE_WITH_BLE_TASK_STACK_SIZE, 
		(void(*) (void *, void *, void *)) wkt_voice_with_ble_loop, NULL, NULL, NULL, 
		WKT_VOICE_WITH_BLE_TASK_PRIORITY, 0, K_NO_WAIT);

	zss2=k_thread_create(&opus_write_thread_data, opus_write_stack, OPUS_WRITE_TASK_STACK_SIZE, 
						(void(*) (void *, void *, void *)) opus_write_loop, NULL, NULL, NULL, 
						OPUS_WRITE_TASK_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(zss1, "wkt_voice_opus_thread");
	k_thread_name_set(zss2, "opus_write_thread");			
}





