#ifndef _WIFI_CON_H
#define _WIFI_CON_H

/*
 * ==============================================================================
 * WiFi传输模块 - 网络数据传输控制器
 * ==============================================================================
 *
 * 功能描述:
 * - 负责录音卡项目的WiFi网络数据传输功能
 * - 将编码压缩后的音频数据通过WiFi发送到云端或移动APP
 * - 支持实时流传输和录音文件传输两种模式
 *
 * 在完整音频流水线中的角色:
 * 硬件采集 -> SPI传输 -> PCM缓冲 -> Opus编码 -> 加密 -> WiFi传输 -> 云端/APP
 *                                                                  ↑
 *                                                          (本模块负责)
 *
 * 核心功能:
 * 1. WiFi模块电源和网络连接管理
 * 2. 音频数据协议封装和分包传输
 * 3. SPI接口与WiFi芯片通信
 * 4. 传输错误处理和断点续传
 */

#include "kernel.h"
#include <stream.h>

#include <soc.h>
#include <drivers/gpio.h>
#include <file_stream.h>

#include <os_common_api.h>
#include <mem_manager.h>

#include "fs/fs_interface.h"
#include "tw_spi.h"

/* WiFi模块电源控制宏定义 */

/**
 * RET_WIFI - WiFi模块硬件重启序列
 * 执行流程: 断电(拉低GPIO) -> 延时500ms -> 上电(拉高GPIO)
 * 用途: WiFi模块卡死或通信异常时进行硬件级重启
 */
#define RET_WIFI			do { \
						SET_GPIO_LOW(dev_wifi_onoff);\
						os_sleep(500); \
						SET_GPIO_HIGH(dev_wifi_onoff); \
						} while (0)

/**
 * WIFI_POWER_OFF - WiFi模块断电控制
 * 功能: 拉低WiFi电源控制GPIO，关闭模块供电
 * 用途: 低功耗模式下关闭WiFi节省电量
 */
#define WIFI_POWER_OFF	do {SET_GPIO_LOW(dev_wifi_onoff);} while (0)

/**
 * WIFI_POWER_ON - WiFi模块上电控制
 * 功能: 拉高WiFi电源控制GPIO，为模块供电
 * 用途: 开始WiFi传输前的电源初始化
 */
#define WIFI_POWER_ON	do {SET_GPIO_HIGH(dev_wifi_onoff);} while (0)

/*
 * ==============================================================================
 * WiFi连接配置数据结构
 * ==============================================================================
 */

/**
 * wifi_conn_t - WiFi网络连接配置
 *
 * 用于配置WiFi模块连接的参数结构
 * 存储网络认证信息和连接模式
 */
typedef struct{
	uint8_t ssid[16];     // WiFi网络名称(SSID)，最大15字符+1结束符
	uint8_t password[16]; // WiFi连接密码，最大15字符+1结束符
	uint8_t mode;         // 连接模式: 0=STA模式, 1=AP模式, 2=STA+AP混合模式
}wifi_conn_t;

/*
 * ==============================================================================
 * WiFi通信协议数据结构
 * ==============================================================================
 */

//////////////////通信协议///////////////

/**
 * wifi_data_t - WiFi数据传输协议结构
 *
 * 定义设备和WiFi模块之间的数据传输格式
 * 提供数据完整性校验和分包传输支持
 */
typedef struct{
	uint8_t head;          // 数据包头标识: 0xAA (数据), 0x55 (命令)
	uint16_t data_len;     // 数据负载长度 (不包含头尾标识和校验位)
	uint8_t *data;         // 数据负载指针，指向实际的传输数据
	uint8_t tail;          // 数据包尾标识: 0x55
	uint8_t sum_effect;    // 校验和，用于验证数据完整性
}wifi_data_t;

/*
 * ==============================================================================
 * WiFi射频控制函数
 * ==============================================================================
 */

/**
 * WIFI_RF_OFF - 关闭WiFi射频模块
 * 功能: 禁用WiFi芯片的射频发射器，停止所有无线信号发送
 * 用途: 
 * - 低功耗模式下节省电量
 * - 避免电磁干扰
 * - 国家法规要求时关闭发射
 */
void WIFI_RF_OFF(void);

/**
 * WIFI_RF_ON - 开启WiFi射频模块
 * 功能: 启用WiFi芯片的射频发射器，恢复正常无线通信
 * 用途:
 * - 开始WiFi连接前初始化射频
 * - RF关闭后的重新启用
 * - 从低功耗模式恢复到正常工作模式
 */
void WIFI_RF_ON(void);



#endif    

