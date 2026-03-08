#ifndef __USER_IMU_LSM6DSOW_H__
#define __USER_IMU_LSM6DSOW_H__

#if defined(CONFIG_AILY_IMU)

#include <stdint.h>
#include <zephyr.h>
#include <device.h>
#include <drivers/spi.h>
#include <drivers/gpio.h>

/* ==============================================================================
 * LSM6DSOWTR Six-Axis Inertial Measurement Unit (IMU) Driver
 * ==============================================================================
 *
 * Device Overview:
 * - Manufacturer: STMicroelectronics
 * - Device: LSM6DSOWTR (LSM6DSO Series)
 * - Function: 3-axis Accelerometer + 3-axis Gyroscope
 * - Communication: SPI/I2C (本项目使用SPI)
 * - Package: LGA-14L (2.5 x 3.0 x 0.83 mm)
 *
 * Hardware Interface:
 * - SPI Mode: 4-wire SPI (Mode 0,0 CPOL=0, CPHA=0)
 * - Clock Speed: Up to 10MHz
 * - CS Pin: Chip Select (active low)
 * - Data Order: MSB First
 */

#define IMU_DEVICE_ID		0x6C

/*
 * GPIO Pin Definitions - 需根据实际硬件连接调整
 * 根据ATS3089主控硬件设计定义中断引脚
 */
<<<<<<< HEAD
#define IMU_SPI_INT1_PIN    47  /* INT1中断引脚号 */
=======
#define IMU_SPI_INT1_PIN	47
>>>>>>> 0816494d0e45b2f49ed537e00bb1a9df3467248e

/*
 * SPI Device Configuration
 * 使用SPI1连接IMU传感器，在代码中直接绑定SPI_1设备
 */
#define IMU_SPI_FREQ        1000000      // SPI时钟频率 1MHz

/*
 * LSM6DSOWTR Register Addresses (关键寄存器定义)
 */
// Basic Registers - 基础寄存器
#define LSM6DSO_WHO_AM_I    0x0F         // 设备ID寄存器 (只读，值应为0x6C)
#define LSM6DSO_CTRL1_XL    0x10         // 加速度计控制寄存器
#define LSM6DSO_CTRL2_G     0x11         // 陀螺仪控制寄存器  
#define LSM6DSO_CTRL3_C     0x12         // 主控寄存器

// Data Output Registers - 数据输出寄存器
#define LSM6DSO_OUTX_L_G    0x22         // 陀螺仪X轴数据低字节
#define LSM6DSO_OUTX_H_G    0x23         // 陀螺仪X轴数据高字节
#define LSM6DSO_OUTY_L_G    0x24         // 陀螺仪Y轴数据低字节
#define LSM6DSO_OUTY_H_G    0x25         // 陀螺仪Y轴数据高字节
#define LSM6DSO_OUTZ_L_G    0x26         // 陀螺仪Z轴数据低字节
#define LSM6DSO_OUTZ_H_G    0x27         // 陀螺仪Z轴数据高字节
#define LSM6DSO_OUTX_L_A    0x28         // 加速度计X轴数据低字节
#define LSM6DSO_OUTX_H_A    0x29         // 加速度计X轴数据高字节
#define LSM6DSO_OUTY_L_A    0x2A         // 加速度计Y轴数据低字节
#define LSM6DSO_OUTY_H_A    0x2B         // 加速度计Y轴数据高字节
#define LSM6DSO_OUTZ_L_A    0x2C         // 加速度计Z轴数据低字节
#define LSM6DSO_OUTZ_H_A    0x2D         // 加速度计Z轴数据高字节

// Embedded Function Registers - 嵌入式功能寄存器
#define LSM6DSO_TAP_CFG     0x58         // 敲击检测配置
#define LSM6DSO_WAKE_UP_THS 0x5B         // 唤醒阈值
#define LSM6DSO_WAKE_UP_DUR 0x5C         // 唤醒持续时间
#define LSM6DSO_FREE_FALL   0x5D         // 自由落体检测
#define LSM6DSO_MD1_CFG     0x5E         // 模式检测配置1
#define LSM6DSO_MD2_CFG     0x5F         // 模式检测配置2

// Interrupt Control Registers - 中断控制寄存器
#define LSM6DSO_INT1_CTRL   0x0D         // INT1中断控制寄存器
#define LSM6DSO_INT2_CTRL   0x0E         // INT2中断控制寄存器

/*
 * Control Register Bit Masks - 控制寄存器位掩码
 */
// CTRL1_XL (加速度计控制)
#define CTRL1_XL_ODR_104Hz  0x40         // 输出数据速率 104Hz
#define CTRL1_XL_FS_2g      0x00         // ±2g 量程
#define CTRL1_XL_FS_4g      0x08         // ±4g 量程
#define CTRL1_XL_FS_8g      0x0C         // ±8g 量程
#define CTRL1_XL_FS_16g     0x04         // ±16g 量程

// CTRL2_G (陀螺仪控制) 
#define CTRL2_G_ODR_104Hz   0x40         // 输出数据速率 104Hz  
#define CTRL2_G_FS_250dps   0x02         // ±250 dps 量程
#define CTRL2_G_FS_500dps   0x04         // ±500 dps 量程
#define CTRL2_G_FS_1000dps  0x06         // ±1000 dps 量程
#define CTRL2_G_FS_2000dps  0x08         // ±2000 dps 量程

// CTRL3_C (主控控制)
#define CTRL3_C_BDU         0x04         // 块数据更新 (Block Data Update)
#define CTRL3_C_IF_INC      0x08         // 自动递增地址

/*
 * Data Structures - 数据结构定义
 */
// 三轴数据16位有符号结构
typedef struct {
    int16_t x;  // X轴数据
    int16_t y;  // Y轴数据  
    int16_t z;  // Z轴数据
} imu_axis_data_t;

// 六轴完整数据（加速度计+陀螺仪）
typedef struct {
    imu_axis_data_t acc;     // 加速度计数据 (±g)
    imu_axis_data_t gyro;    // 陀螺仪数据 (±dps)
    float temperature;       // 温度数据 (°C)
} imu_full_data_t;

// 动作检测状态结构
typedef struct {
    bool pickup_detected;     // 拿起检测
    bool putdown_detected;    // 放下检测  
    bool walking_detected;    // 走路检测
    bool freefall_detected;   // 自由落体检测
    uint32_t last_pickup_time;  // 上次拿起时间
    uint32_t last_putdown_time; // 上次放下时间
    uint32_t last_walking_time; // 上次走路检测时间
} imu_motion_status_t;

/*
 * Function Prototypes - 函数原型声明
 */
// 设备初始化和配置
int imu_lsm6dso_init(void);                      // 初始化传感器
int imu_lsm6dso_configure(void);                 // 配置传感器参数
int imu_lsm6dso_self_test(void);                 // 自检功能

// 数据读取函数
int imu_lsm6dso_read_accel(imu_axis_data_t *data);    // 读取加速度计数据
int imu_lsm6dso_read_gyro(imu_axis_data_t *data);     // 读取陀螺仪数据
int imu_lsm6dso_read_full(imu_full_data_t *data);     // 读取完整六轴数据
float imu_lsm6dso_read_temperature(void);             // 读取温度数据

// 动作检测功能
int imu_lsm6dso_enable_motion_detection(void);    // 启用动作检测
int imu_lsm6dso_enable_wakeup_detection(void);    // 启用唤醒检测
int imu_lsm6dso_enable_pickup_detection(void);    // 启用拿起检测
int imu_lsm6dso_enable_walking_detection(void);   // 启用走路检测

// 中断处理
void imu_lsm6dso_int1_handler(const struct device *dev, struct gpio_callback *cb, uint32_t pins);
void imu_lsm6dso_int2_handler(const struct device *dev, struct gpio_callback *cb, uint32_t pins);

// 算法处理函数
void imu_lsm6dso_pickup_putdown_algorithm(imu_full_data_t *data);
void imu_lsm6dso_walking_detection_algorithm(imu_full_data_t *data);
void imu_lsm6dso_update_motion_status(imu_motion_status_t *status);

// 辅助函数
uint8_t imu_lsm6dso_who_am_i(void);              // 读取设备ID
int imu_lsm6dso_read_register(uint8_t reg);      // 读取单个寄存器
int imu_lsm6dso_write_register(uint8_t reg, uint8_t value); // 写入单个寄存器

// 调试和监控函数
void imu_lsm6dso_print_data(imu_full_data_t *data);      // 打印传感器数据
void imu_lsm6dso_print_motion_status(imu_motion_status_t *status); // 打印运动状态

// 任务控制
void imu_lsm6dso_task_start(void);               // 启动IMU任务
void imu_lsm6dso_task_stop(void);                // 停止IMU任务

// 全局变量声明
extern imu_full_data_t g_imu_data;               // 全局传感器数据
extern imu_motion_status_t g_motion_status;      // 全局运动状态
extern bool g_imu_initialized;                   // 传感器初始化标志

/*
 * Application-specific Message Types for IMU
 * Range: 240-249 (within application defined range 200+)
 */
#define MSG_IMU_READ_DATA           240     // Read IMU sensor data
#define MSG_IMU_GET_MOTION_STATUS   241     // Get motion detection status
#define MSG_IMU_START_DETECTION     242     // Start specific detection type
#define MSG_IMU_STOP                243     // Stop IMU task

#endif  // CONFIG_AILY_IMU

#endif  // __USER_IMU_LSM6DSOW_H__


