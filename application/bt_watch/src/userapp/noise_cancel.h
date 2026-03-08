#ifndef NOISE_CANCEL_H
#define NOISE_CANCEL_H

#include <stream.h>
#include <media_player.h>
#include <file_stream.h>
//#include <fs/fs_interface.h>
//#include <fs/fs.h>
#include <os_common_api.h>
#include <mem_manager.h>
#include "my_fs.h"
#include "wifi_con.h"
#include "kernel.h"
#include "drivers/hrtimer.h"
#include "mic_recorder.h"
#include "audio_record_t.h"
#include "fs/fs_interface.h"
#include "userapp.h"
#include "drivers/rtc.h"
#include "drivers/uart.h"
#include "sct_event_log.h"
#define NOISE_CANCEL_CHECK_PERIOD 1000
#define UPLOADER_RING_BUF_LEN		(1024 * 16)
#define RECORD_PCM_BUF_LEN   		(1024 * 16)

#define send_mtu_size 500
#define RECORD_MAX_TIME    (18000)//(18000)//(120)       /* 5小时 */

#define record_bps 16000*2    //opus录音每秒字节=采样�?采样�?通道�?压缩倍率（opus=8�?
#define BLE_WAKE_LOCK_TIME  10
#define VAD_SIGN_MAXVAL 10000

#define RECORD_FILE_SEND_SLEEP 6500
#define SLEEP_BT_TIME 2000
//struct sus_work_data {
//    uint8_t sus_head;
//	uint8_t sus_data;
//};

typedef enum{
	RECORD_IDLE,
	RECORD_ING,
	RECORD_PAUSE,
	RECORD_PRO_IDLE,
}record_state_t;

typedef enum {
	TA202_STOP_SEM=0,
	OPUS_WRITE_SEM,
	RECORED_SEND_WARIT_OK_SEM,
	RECORED_202_WARTIT_WRITE_OK_SEM,
	RECORD_SEM,
	RECORD_START_SEM,
	RECORD_PAUSE_SEM,
	RECORD_RESUME_SEM,
	RECORD_STOP_SEM,
	RECORD_SIGN_FILE_SEM,
	RECORD_PAUSE_202_SEM,
	SEM_NUMBER,
}user_sem_t;

typedef enum {
	LED_BINDING_RESERVE=0,
	LED_BINDING_SUCCEED,
	TA202_VER_GET_OK,
	TA202_1S_SET,
	TA202_ORDER_START,
	KEY_MOTOR_TASK,
	FACTORY_SET,
	TA202_POWERON_UART_SEND,
	STOP_TRANSMISSION,
	STOP_BTSLEEP,
	WIFI_OTA_WARIT,
	WIFI_202_VERSION_TIMEOUT1,
	WIFI_202_VERSION_TIMEOUT2,
	RESET_MCU_STATE,
	RESET_202_RECORD,
	RESUME_SYSTEM,
	BUTTON_PRESS,
	DWORK_NUMBER,
}user_dwork_t;


typedef struct media_processor {
	struct k_sem user_sem[SEM_NUMBER];

	io_stream_t enc_out_stream;					//录音编码输出流
	media_player_t *player;						//播放器
	struct fs_file_t fs_send_file;				//发送文件的文件句柄
	struct fs_file_t record_file_f;
	uint8_t fs_send_file_path_name[137];				//发送文件的文件绝对路径
	int fs_send_file_size;
	int fs_send_file_tell_size;
	
	struct fs_file_t fs_ta202_ota;				//ta202_ota操作的文件句柄
	struct fs_file_t fs_ota_md5;				//ota校验操作的文件句柄
	uint8_t fs_md5[17];
	uint8_t fs_ota_md5_flag;					//ota校验标志
	t_audio_record p_audio_record;				//兼容Audio in 录音的handle
	io_stream_t spi_pcm_stream;					//spi数据转换的流
	io_stream_t opus_stream;					//编码数据的存储流
#ifdef CONFIG_USER_AES_256_GCM
	io_stream_t encrypt_stream;					//加密数据流
#endif
	io_stream_t record_stream;					//BLE上传数据流
	io_stream_t sgin_txt_stream;				//txt文件保存缓冲数据流
	io_stream_t ota_file_stream;				//ota文件操作的文件句柄
	io_stream_t log_write_stream;				//ota文件操作的文件句柄
	
	record_state_t record_state;				//录音状态
	record_state_t last_record_state;			//AI_KEY存储上一次的录音状态
	record_state_t pro_record_state;			//将要设置的录音状态
	uint8_t uploader_state;						//实时上传音频数据
	struct thread_timer power_off;							//关机定时器
#if(CONFIG_LED_USE_HRTIMER)
	struct hrtimer led_hrtimer;								//led 闪烁定时器2
#else
	struct thread_timer led_timer;							//led 闪烁定时器
#endif
	uint8_t power_state;									//DC5V状态
	uint8_t power_last_state;								//DC5V状态
	const char *record_path;								//录音文件路径
	uint32_t start_record_time;								//开始录音的系统时间
	uint32_t pro_record_time;			         			//当前文件录音时间			
	uint32_t max_record_time;								//最大录音时间
	uint8_t num_file;										//文件数量
	my_file record_file_toil[CONFIG_FS_FATFS_NUM_FILES];	//文件列表
	fs_file_info fs_info;									//U盘信息
	uint8_t usb_safe_state;									//U盘控制
	// uint8_t usb_state_in_out;							//是否进盘

	uint8_t pro_ta202_record_falg;							//是否已经实时上传音频数据模式开关
	uint8_t ta202_record_falg;								//是否由AAC206录音走SPI传输
	uint8_t ta202_record_falg_is_change;					//ta202录音spi传输标志已经改变，录音结束需要修改
	uint8_t ta202_record_spi_state;							//触发中断的高低电平,ta202录音spi传输标志，判断线程的关断
	uint8_t ta202_record_pro_stop;							//预停止录音标志
	uint8_t ta202_record_spi_ok_to_pro_stop;				//ta202录音spi传输完成标志，判断判断进入即将stop
	uint8_t ta202_record_spi_ok_to_wait_stop;				//ta202录音spi传输完成标志，判断判断进入即将stop
	uint8_t ta202_record_spi_ok_to_write_stop;				//ta202录音写盘结束标志
	uint8_t ota_state_falg;									//是否ta202的ota标志
	uint8_t pro_record_send_state;							//预备控制录音上传的标志
	uint8_t record_send_state;								//10：录音不上传存盘，11：录音上传存盘，01：录音上传不存盘，
	uint8_t record_stop_opus_state;							//停止opus录音标志
	uint8_t send_change_is_record_falg;						//是不是在录音状态下修改了上传方式
	uint8_t record_send_file_state;							//当前是否上传文件的标志
	uint8_t record_send_file_way;							//发送文件的方式，蓝牙/wifi
	uint8_t ai_key_state;									//ai录音按键标志
	uint8_t ai_key_keep_state;								//ai录音按键录音的keep标志
	uint8_t ai_key_stop_pro_reocrd_state;					//ai录音按键录音结束的pro标志
	wifi_conn_t wifi;										///ble控制wifi数据的handle

	uint8_t batt_level;										//电池电量
	uint8_t batt_last_level;
	uint8_t charge_state;									//led指示的DC5V状态2
	uint8_t usb_card_plugin;								//usb线插入电脑状态
	uint8_t usb_state_imp;									//usb线限制插入标志
	uint8_t charge_last_state;					
	//工厂测试写入数据
	uint8_t ble_mac_ctl[7];									//绑定控制字节和mac地址,1个字节控制，6个字节地址
	uint8_t factory_mode;									//工厂模式
	uint8_t dev_type[17];									//设备类型
	uint8_t led_test;										//led测试标志
	uint8_t report_ble_test;								//测试ble
	uint8_t ver_test;										//版本测试
	uint8_t manufacturer_data[32];							//广播的信息
	uint8_t reserved_buff[51];								//保留
	uint8_t wifi_uuid[48];
//	//工作队列
//	struct k_work work;
//	struct k_work_q my_sus_work_q;
// struct k_delayed_work ble_wake_lock_work;
	uint8_t ble_conected;				//BLE连接状态
	uint8_t ble_subscribe_flag;			//BLE订阅标志

//录音模式标志位
	uint8_t record_mode_falg;
	uint8_t pro_record_mode_falg;
	uint8_t record_mode_falg_is_change;
//用户delayed_work
	struct k_delayed_work delay_202_record_set;
	struct k_delayed_work delay_set_file_send;
	uint8_t delay_202_record_set_flag;

//RTC定时功能
	struct rtc_alarm_config rtc_power_off_config;
	uint8_t rtc_alarm_flag;
	struct hrtimer hrtimer_poweroff;
	struct hrtimer hrtimer_setrecord;
	struct k_delayed_work hrtimer_time_out;
	struct k_delayed_work hrtimer_time_set_bat;
	struct k_delayed_work hrtimer_setrecord_time_out;
//led保持lock定时功能
	struct k_delayed_work user_dwork[DWORK_NUMBER];
	uint8_t user_dwork_flag[DWORK_NUMBER];
	uint8_t user_ta202_1s_set_flag;
	uint8_t MCU_202_Ver[5];
	uint8_t MCU_202_Ver_state;
	uint8_t TL8711_Ver[5];
	uint8_t TL8711_Ver_state;
	uint8_t FW3085_Ver[5];
//设备mic增益
	int mic_gain;
	uint8_t record_gain[2];
//设备ota标志
	uint8_t dev_ota_state_falg;
//202波特率配置
	struct uart_config uart_202_cfg;
//录音时间获取
	struct rtc_time rtc_tm;
	uint32_t record_tm;
	uint32_t record_vad_time;
//录音标签txt文件
	char record_sign_file[124+13];
	uint8_t record_sign_tpye;//1：录音button标签，2：录音vad标签
	io_stream_t record_sign_stream;
	uint32_t vad_sign_val;//vad的值,时间
	uint8_t vad_sign_falg;//记录是否为vad
	uint8_t ver_sign_vad_write;
//强制停止wifi，WiFi异常
	uint8_t stop_wifi;
//motor的控制cnt
	uint8_t motor_cnt;
//wifi变量控制
	uint8_t wifi_power_state;
	int8_t wifi_wifo_state;
//互斥
	// k_mutex record_mutex;
//202uart回调
	uint8_t ta202_uart_callback;
//dip_key_state
	uint8_t dip_key_state;
//后台app是否允许
	uint8_t quit_mode;
//文件分开设计。
	uint8_t fs_port_falg;
//录音方式切换
	uint8_t user_mode;
	uint8_t user_encode;
//202发送UART数据buff
	uint8_t *ta202_uart_send_ptr;
	uint8_t ta202_uart_send_len;
	uint8_t ta202_uart_send_flag;
	uint8_t ta202_uart_connect;
//蓝牙速度
	uint8_t bt_speed;
	uint8_t log_onoff;
//coredump
	io_stream_t coredump_stream;
	uint8_t coredump_stream_ok;

	uint8_t wifi_rf_state; //wifi rf状态





//////////////////////////测试//////////////////////////////////
	io_stream_t log_to_disk_file_stream;	//日志文件的文件句柄
	uint8_t log_to_disk_file_flag;

	uint8_t hw_dev;

	uint8_t poweroff_cnt;
	uint8_t onoff_reboot_falg;
	
	uint16_t reboot_type;
	uint8_t reason;
	uint8_t power_full;
/////////////////////////
	uint8_t key_temp;
	uint8_t charge_ntc_state;
	#ifdef CONFIG_DJ_CUSTOMER
	uint8_t dj_record_lock_falg;
	#endif
} t_media_processor;

struct media_processor* get_processor_struct(void);
extern k_tid_t au_upload_k_tid;
extern t_media_processor nc_processor;
uint8_t noise_cancel_start(const char *saved_url);
uint8_t noise_cancel_stop(void);
uint8_t noise_cancel_pause(void);//暂停
uint8_t noise_cancel_resume(void);//恢复
void user_app_event_pro(struct app_msg msg);
void user_nvram_read(void);

u8_t open_audio_ble_stream(void);
// uint8_t create_open_ta202_spi_record_in_out(void);

void userapp_init(void);
int create_open_record_dir(t_media_processor *processor);
int close_record_dir(t_media_processor *processor);
void noise_cancel_get_vad(void);
void falg_change(void);
void record_stop_give_sem(void);
void record_stop_take_sem(void);
void close_stream(io_stream_t stream);
io_stream_t open_file_stream(const char *url, int mode);

/// @brief ////////////////////////////////////////
/// @param  底层函数///////////////////////////
/// @return 
int user_coredump_start(void);
int user_coredump_flash_backend_cmd(uint8_t cmd_id);
#endif

