/** @file
 *  @brief serial uart Service 
 */

/*
 * Copyright (c) 2018 Smartcores (Jiaxing) Technology Co., Ltd.
 *
 * 
 */
#ifndef _SUS_H
#define _SUS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "kernel.h"
#include <stream.h>
#include "noise_cancel.h"
#define SUS_DATA_LEN 512

typedef uint8_t (*attsWriteCback_t)(uint8_t *pValue, uint16_t len);

//cmd list

typedef enum
{
	SEND_RECORD_STATE=0X00,						//告知录音状态
	START_RECORD = 0x01,						//开始录音
	STOP_RECORD,								//停启、结束录音
	UPLOAD_LIST,								//上传录音文件列表
	UPLOAD_FILE_INDEX,							//上传文件索引	
	DELETE_FILE,								//删除文件
	MODIFY_FILE_NAME,							//修改文件名称
	RECORD_SEND,								//修改录音数据是否开启上传，存盘//失效
	KEY_AI_MIC,									//AI功能按键按下抬起
	SW_REBOOT = 0x09,							//软重启
	SEND_FILE_WAY,								//控制上传录音文件的方式	
	BONGDING_DEV,								//设备绑定与解绑
	SET_DEV_MODE = 0x0d,						//录音模式切换
	GET_DEV_MODE,								//获取录音模式
	SET_RECORD_GAIN,							//录音增益修改

	GET_USB_CARD_PLUGIN=0x21,					//获取USB线电脑的状态
	USB_STATE_IMP,								//临时限制U盘操作
	LABEL_SEND,									//发送标签数据
	STATUS_SYNC,								//同步状态	
	
	//DJV15 新增两个指令，用于控制0x01模式下，是否开启上传录音数据
	UPLOAD_RECORD_DATA_START=0x30,
	UPLOAD_RECORD_DATA_STOP,
	
	KEEP_CONNECT = 0xE0,						//蓝牙保持连接
	READ_BATT,									//查询设备电量
	GET_SW=0xE3,								//查询版本号
	FLASH_READ_PROTECT,							//U盘数据保护
	TIME_SYNC,									//RTC同步时间
	DEV_OTA,									//进入设备的OTA
	REAL_TIME_MODE,								//控制录音的模式
	GET_FS_INFO,								//获取磁盘的使用状况	
	CLEAR_DEV=0xE9,								//恢复出厂设置
	SET_USER_ENCODE,						    //设置用户编码参数

	WIFI_SSID=0xF0,								//WIFI SSID	
	WIFI_PASSWORD,								//WIFI PASSWORD
	WIFI_MODE,									//WIFI模式	
	WIFI_ON_OFF,								//打开/关闭设备wifi功能
	WIFI_INFO_SEND,								//发送wifi信息
	SEND_DIP_KEY,								//发送按键信息
	WRITE_OTA_FILE,								//写入OTA文件	
	SET_USER_MODE,								//设置编码参数
	LOG_EVENT_LOG,
	SEND_TYPE,

} sus_cmd_type;

void sus_init(void);

//void sus_setWriteCback(attsWriteCback_t susCB);

void sus_notify(uint8_t *data, uint16_t len);
void sus_trans_notify(uint8_t *data, uint16_t len);
void sus_trans2_notify(uint8_t *data, uint32_t len);
void sus_send_log_notify(uint8_t *data, uint16_t len);
void sus_send_factory_notify(uint8_t *data, uint16_t len);
void sus_send_factory_file_notify(uint8_t *data, uint32_t len);
void send_data_to_app(uint8_t *data, uint16_t length);

void ble_conected_hr_timer_init(void);

void ble_conected_hr_timer_start(void);
void ble_conected_hr_timer_stop(void);
void ota_file_start(void);
#ifdef __cplusplus
}
#endif


#endif    /* _SUS_H */
