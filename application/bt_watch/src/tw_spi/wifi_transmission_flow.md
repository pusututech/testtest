# WiFi传输流程详细说明

## 1. 整体架构概述

WiFi传输是录音卡项目的最后一个环节，负责将已编码和加密的音频数据通过WiFi网络发送到云端或移动设备。整个传输流程是音频流水线的下游处理环节。

### 完整的音频传输流水线：
```
硬件采集 -> SPI传输 -> PCM缓冲 -> Opus编码 -> 加密 -> WiFi传输 -> 云端/APP
                                                                          ↑
                                                                  WiFi传输模块
```

## 2. 核心数据结构和配置

### 2.1 WiFi连接配置 (wifi_con.h)

```c
/* WiFi连接参数结构 */
typedef struct{
    uint8_t ssid[16];      // WiFi网络名称(SSID)
    uint8_t password[16];  // WiFi连接密码
    uint8_t mode;          // 连接模式
}wifi_conn_t;

/* WiFi数据传输协议结构 */
typedef struct{
    uint8_t head;          // 数据包头标识
    uint16_t data_len;     // 数据负载长度
    uint8_t *data;         // 数据负载指针
    uint8_t tail;          // 数据包尾标识
    uint8_t sum_effect;    // 校验和
}wifi_data_t;
```

### 2.2 电源管理宏定义
```c
/* WiFi模块电源控制 */
#define WIFI_POWER_ON   do {SET_GPIO_HIGH(dev_wifi_onoff);} while (0)
#define WIFI_POWER_OFF  do {SET_GPIO_LOW(dev_wifi_onoff);} while (0)
#define RET_WIFI        // WiFi模块重启序列
```

## 3. 核心API接口说明 (tw_spi.h)

### 3.1 主要传输函数
```c
/**
 * wifi_transfer_file - 文件传输核心函数
 * @file_p: 文件句柄指针
 * @file_len: 文件总长度
 * @cur_send_len: 当前已发送的数据长度
 * 
 * 功能: 将编码完成的音频文件通过WiFi发送
 * 在完整流程中的角色: 接收来自存储的音频文件，分块传输到网络
 * 
 * 数据流路径: 存储文件 -> 内存缓冲 -> WiFi模块 -> 网络传输
 */
int wifi_transfer_file(struct fs_file_t * file_p, u32_t file_len, u32_t cur_send_len);

/**
 * wifi_transfer_func_start - WiFi传输功能启动
 * @priority: 传输线程优先级
 * @ap_disable: 是否禁用AP模式
 * 
 * 功能: 初始化WiFi传输环境，建立网络连接
 * 返回值: 0=成功，其他值为错误码
 */
int wifi_transfer_func_start(int priority, int ap_disable);

/**
 * wifi_ota_func_start - WiFi OTA升级启动
 * @priority: OTA线程优先级
 * 
 * 功能: 启动WiFi OTA(空中升级)功能
 */
int wifi_ota_func_start(int priority);

/**
 * wifi_func_stop - 停止WiFi功能
 * 功能: 安全关闭WiFi模块，释放资源
 */
void wifi_func_stop(void);
```

## 4. WiFi传输详细流程

### 4.1 传输启动流程
```
1. 上电初始化
   └─ WiFi模块电源控制(WIFI_POWER_ON)
   └─ GPIO引脚配置
   └─ SPI通信接口初始化

2. 网络连接建立
   └─ WiFi_transfer_func_start()
   └─ SSID和密码验证
   └─ 网络连接建立
   └─ IP地址获取

3. 准备传输
   └─ 打开音频文件
   └─ 获取文件大小
   └─ 建立数据传输会话
```

### 4.2 数据传输流程
```
wifi_transfer_file() 主循环:

├── 1. 文件读取
│   └─ fs_read() 从eMMC读取音频数据块
│   └─ 数据缓存在内存缓冲区
│
├── 2. 数据分片
│   └─ 根据MTU大小分割大文件
│   └─ 添加协议头和数据校验
│
├── 3. SPI发送到WiFi模块
│   └─ 通过SPI接口发送数据到WiFi芯片
│   └─ 硬件流控保证传输稳定性
│
├── 4. 网络传输
│   └─ WiFi模块将数据发送到网络
│   └─ TCP/UDP协议栈处理
│
└── 5. 确认和重传
    └─ 等待ACK确认
    └─ 超时重传机制
    └─ 错误处理和恢复
```

### 4.3 数据协议格式
```c
/* 应用层数据协议格式 */
struct wifi_data_packet {
    uint8_t  header;     // 0xAA 或 0x55 (同步头)
    uint16_t length;     // 数据负载长度
    uint8_t  type;       // 数据类型(音频/命令/心跳)
    uint8_t  sequence;   // 序列号
    uint8_t  data[];     // 实际数据负载
    uint8_t  checksum;   // 校验和
    uint8_t  tail;       // 0x55 (包尾标识)
};

/* 数据类型定义 */
#define DATA_TYPE_AUDIO     0x01  // 音频数据
#define DATA_TYPE_COMMAND   0x02  // 控制命令
#define DATA_TYPE_HEARTBEAT 0x03  // 心跳包
#define DATA_TYPE_ACK       0x04  // 确认包
```

## 5. 多模式传输支持

### 5.1 实时流传输模式
```c
/* 实时音频流传输 */
流程:
录音中 -> Opus编码 -> 加密 -> 实时分片 -> WiFi传输
                                 实时性要求高
                                 延迟控制在毫秒级
                                 支持暂停和恢复
```

### 5.2 文件传输模式
```c
/* 录音后文件传输 */
流程:
录音完成 -> 文件存储 -> 完整文件读取 -> 分块传输 -> 完整性校验
                                 保证数据完整性
                                 支持断点续传
                                 传输状态持久化
```

### 5.3 OTA升级模式
```c
/* WiFi空中升级 */
流程:
升级请求 -> 固件下载 -> 完整性校验 -> 安全写入 -> 重启生效
                                 安全验证机制
                                 支持版本回滚
                                 断电保护
```

## 6. 错误处理和可靠性

### 6.1 传输错误处理
```c
// 错误类型定义
typedef enum {
    WIFI_ERR_NONE = 0,           // 无错误
    WIFI_ERR_NO_SIGNAL,          // 无WiFi信号
    WIFI_ERR_CONNECTION_LOST,    // 连接断开
    WIFI_ERR_TRANSFER_TIMEOUT,   // 传输超时
    WIFI_ERR_MEMORY_FULL,        // 内存不足
    WIFI_ERR_FILE_CORRUPTED      // 文件损坏
} wifi_error_t;

// 重试机制
#define MAX_RETRY_COUNT 3        // 最大重试次数
#define RETRY_DELAY_MS   1000    // 重试延迟
```

### 6.2 断点续传机制
```c
/* 传输状态保存 */
struct wifi_transfer_state {
    uint32_t total_size;         // 文件总大小
    uint32_t sent_size;          // 已发送大小
    uint32_t last_seq_num;       // 最后发送的序列号
    uint8_t  file_hash[16];      // 文件校验hash
    uint32_t resume_position;    // 断点续传位置
};
```

## 7. 性能优化策略

### 7.1 数据分块优化
```c
/* 动态块大小调整 */
- 小文件(<1MB): 使用大块(8KB)
- 中等文件(1-10MB): 使用中等块(4KB)
- 大文件(>10MB): 使用小块(2KB)
- 实时音频流: 使用最小块(512字节)
```

### 7.2 多线程架构
```c
/* 传输线程模型 */
- 文件读取线程: 负责从存储读取数据
- 数据处理线程: 负责协议封装和加密
- SPI发送线程: 负责WiFi模块通信
- 网络状态线程: 监控网络连接状态
```

### 7.3 内存管理
```c
/* 缓存优化 */
- 使用环形缓冲区减少内存拷贝
- 预分配固定大小的数据缓冲区
- 实现零拷贝技术提高传输效率
```

## 8. 与上游模块的协作

### 8.1 与Opus编码器的协作
```c
/* 数据流协同 */
opus_task.c (编码线程)
    └─ 编码完成的Opus数据
    └─ 通过opus_stream传递给下游
    └─ opus_write_loop线程负责写存储
    └─ 最终由WiFi模块读取文件并传输

关键协作点:
- 编码器生成压缩数据减少传输带宽
- 存储系统缓存数据保证传输连续性
- WiFi模块按网络状况调整传输速率
```

### 8.2 与加密模块的协作
```c
/* 端到端加密协作 */
#ifdef CONFIG_USER_AES_256_GCM
    编码数据 -> AES-GCM加密 -> WiFi传输
#endif

安全保障:
- 录音数据在编码后立即加密
- 加密密钥安全存储
- 传输过程防止中间人攻击
```

## 9. 调试和监控

### 9.1 调试接口
```c
/* 传输状态查询 */
- 当前传输速率
- 已传输数据量
- 网络信号强度
- 错误统计信息
- 缓冲区使用情况
```

### 9.2 日志记录
```c
/* 关键事件记录 */
- 连接建立/断开事件
- 传输开始/结束事件
- 重传和错误事件
- 性能统计数据
```

这个WiFi传输模块是整个录音卡项目的网络输出环节，确保高质量的音频数据能够可靠地传输到云端或移动设备上，支持实时流传输和文件传输两种模式，具备良好的错误处理和性能优化机制。