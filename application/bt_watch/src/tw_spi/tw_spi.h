/*
 * ==============================================================================
 * TW SPI接口层 - 硬件抽象接口
 * ==============================================================================
 *
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 * SPDX-License-Identifier: Apache-2.0
 *
 * 功能描述:
 * - 提供WiFi芯片和ATS3089主控之间的SPI通信接口
 * - 封装底层SPI传输细节，提供高层API
 * - 管理OTA升级和文件传输功能
 *
 * 在系统架构中的位置:
 * ATS3089主控 <--SPI--> WiFi芯片 <--WiFi--> 云端/APP
 *       ↑
 *   (本模块)
 *
 * 核心组件协作:
 * - opus_task.c: 提供编码后的音频数据
 * - wifi_con.h: 定义WiFi传输协议
 * - tw_spi.h: 提供硬件SPI通信接口
 */

#ifndef __TW_SPI_H__
#define __TW_SPI_H__

/* SPI调试配置 */
#define ATCMD_SPI_DEBUG

#ifdef ATCMD_SPI_DEBUG
#define SPI_LOG(...) printk(__VA_ARGS__)  // 启用SPI调试日志输出
#else
#define SPI_LOG(...)                      // 禁用SPI调试日志（空宏）
#endif


/*
 * ==============================================================================
 * 文件路径配置 - OTA升级和数据传输路径
 * ==============================================================================
 */

/** ATS3089主控芯片OTA升级文件路径 */
#define OTA_3085_SPI_FILE_PATH "/SD:/ota.bin"

/** TA202协处理器MCU固件升级路径 */
#define OTA_202_SPI_FILE_PATH  "/SD:/ta202_ota/mcu_ota.bin"

/** TA202引导程序升级路径 */
#define OTA_202_BOOT_FILE_PATH "/SD:/ta202_ota/grus.boot"

/** WiFi芯片OTA升级文件路径 */
#define OTA_8711_SPI_FILE_PATH "/SD:/ota8711.bin"

/** WiFi文件传输源文件目录路径 */
#define WIFI_SEND_FILE_PATH    "/SD:/record/"

/** 默认OTA文件路径 (WiFi芯片OTA) */
#define OTA_TRL_FILE_PATH  OTA_8711_SPI_FILE_PATH

/*
 * ==============================================================================
 * WiFi功能API接口 - 核心功能函数
 * ==============================================================================
 */

/**
 * wifi_transfer_file - 文件传输核心函数
 * @file_p: 文件句柄指针，指向要传输的音频文件
 * @file_len: 文件总长度(字节)
 * @cur_send_len: 当前已发送的数据长度(用于断点续传)
 * 
 * 功能描述:
 * 将编码完成的音频文件通过WiFi发送到服务器或移动APP
 * 在完整音频流水线中的位置: ...-> Opus编码 -> 存储 -> WiFi传输(本函数)
 * 
 * 工作流程:
 * 1. 打开指定文件
 * 2. 定位到已发送位置(current_send_len)
 * 3. 分块读取文件数据
 * 4. 通过SPI发送到WiFi模块
 * 5. 网络传输到目标服务器
 * 
 * 返回值: 0=传输成功, 负数=传输失败, 正数=传输进度信息
 */
int wifi_transfer_file(struct fs_file_t * file_p, u32_t file_len, u32_t cur_send_len);

/**
 * wifi_transfer_func_start - WiFi传输功能初始化启动
 * @priority: 传输线程优先级 (建议值: 10-20)
 * @ap_disable: AP模式控制 (0=启用AP模式, 1=禁用AP模式)
 * 
 * 功能描述:
 * 初始化WiFi传输所需的所有资源，建立网络连接
 * 
 * 执行流程:
 * 1. WiFi模块上电和复位
 * 2. SPI通信接口初始化
 * 3. WiFi固件加载和启动
 * 4. 网络连接建立(STA模式)
 * 5. 传输线程创建和启动
 * 
 * 返回值: 0=初始化成功, 非0=错误码
 * 错误码说明:
 *   -1: WiFi模块通信失败
 *   -2: 网络连接失败
 *   -3: 内存分配失败
 *   -4: 线程创建失败
 */
int wifi_transfer_func_start(int priority, int ap_disable);

/**
 * wifi_ota_func_start - WiFi OTA空中升级功能启动
 * @priority: OTA升级线程的优先级
 * 
 * 功能描述:
 * 启动WiFi芯片的OTA(Over-The-Air)升级功能
 * 支持通过无线网络更新WiFi模块固件
 * 
 * OTA升级流程:
 * 1. 从服务器下载新固件到本地存储
 * 2. 固件完整性校验(MD5/SHA256)
 * 3. 通过SPI接口写入WiFi芯片
 * 4. WiFi芯片重启应用新固件
 * 
 * 安全性考虑:
 * - 固件签名验证
 * - 断电恢复机制
 * - 版本回滚支持
 * 
 * 返回值: 0=OTA启动成功, 非0=错误码
 */
int wifi_ota_func_start(int priority);

/**
 * wifi_ota_info_get - 获取OTA升级信息和版本号
 * 
 * 功能描述:
 * 查询WiFi芯片的OTA状态和固件版本信息
 * 用于监控升级进度和版本管理
 * 
 * 返回值说明:
 *   大于0: WiFi芯片固件版本号 (如21表示v2.1版本)
 *   等于0: OTA升级正在进行中
 *   小于0: 错误码
 *     -1: WiFi模块未响应
 *     -2: 通信协议错误
 *     -3: 芯片处于异常状态
 */
int wifi_ota_info_get(void);

/**
 * wifi_func_stop - 停止WiFi功能和资源释放
 * 
 * 功能描述:
 * 安全停止WiFi所有功能，释放占用的系统资源
 * 应该在系统关机或进入低功耗模式前调用
 * 
 * 停止流程:
 * 1. 停止所有传输线程
 * 2. 关闭网络连接
 * 3. WiFi模块进入低功耗模式
 * 4. 释放内存和信号量等资源
 * 5. SPI接口反初始化
 *
 * 注意: 
 * 调用此函数后，需要重新调用wifi_transfer_func_start
 * 才能再次使用WiFi功能
 */
void wifi_func_stop(void);


#endif /* __TW_SPI_H__ */
