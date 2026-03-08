#include "user_imu_lsm6dsow.h"
#include "msg_manager.h"
#include <zephyr.h>
#include <device.h>
#include <drivers/gpio.h>
#include <board_cfg.h>
#include "stdbool.h"
#include "thread_timer.h"
#include "app_defines.h"
#include "app_manager.h"
#include "srv_manager.h"
#include <logging/log.h>
#include <sys/time.h>
#include <kernel.h>  /* 包含BIT宏定义 */


#if defined(CONFIG_AILY_IMU)

#ifdef CONFIG_IMU_DEBUG
#define IMU_TRACE(...) printk("IMU: " __VA_ARGS__)
#else
#define IMU_TRACE(...)
#endif

/*
 * Global Variables - 全局变量定义
 */
char __aligned(ARCH_STACK_PTR_ALIGN) imu_lsm6dsow_stack_area[1024 * 4];

// 传感器数据全局变量
imu_full_data_t g_imu_data;                    // 六轴传感器数据
imu_motion_status_t g_motion_status;           // 运动状态
bool g_imu_initialized = false;                // 初始化标志

// 设备结构体
static const struct device *imu_int1_gpio;     // INT1引脚GPIO设备

// SPI配置
static struct spi_config imu_spi_config = {
    .frequency = 1000000,  // 1MHz SPI时钟
    .operation = SPI_WORD_SET(8) | SPI_OP_MODE_MASTER | SPI_HOLD_ON_CS,
    .slave = 0,
    .cs = NULL,
};

static struct spi_dt_spec imu_spi_spec = {0};

// 中断回调结构
static struct gpio_callback int1_cb;           // INT1中断回调

// 算法处理状态
static uint32_t last_timestamp = 0;            // 上次数据时间戳
static float accel_magnitude_threshold = 1.3f; // 拿起/放下检测阈值
static float walking_accel_threshold = 0.8f;  // 走路检测加速度阈值

/*
 * SPI Communication Functions - SPI通信函数
 */


/*
 * imu_spi_read_register - SPI读取单个寄存器
 * @reg: 寄存器地址
 * @返回值: 读取到的数据，失败返回负值
 */
static int imu_spi_read_register(uint8_t reg, uint8_t *value)
{
	int ret;
	uint8_t tx_buf[2] = {0};
	uint8_t rx_buf[2] = {0};
	
	// SPI读取：最高位置1表示读操作
	tx_buf[0] = reg | 0x80;
	
	struct spi_buf tx_buf_desc = {
		.buf = tx_buf,
		.len = 2
	};
	struct spi_buf_set tx_set = {
		.buffers = &tx_buf_desc,
		.count = 1
	};
	
	struct spi_buf rx_buf_desc = {
		.buf = rx_buf,
		.len = 2
	};
	struct spi_buf_set rx_set = {
		.buffers = &rx_buf_desc,
		.count = 1
	};
	
	// 使用spi_transceive_dt进行传输
	ret = spi_transceive_dt(&imu_spi_spec, &tx_set, &rx_set);
	
	if (ret == 0) {
		*value = rx_buf[1];  // 第一个字节是命令，第二个字节是数据
		return 0;
	}
	
	return ret;
}

/*
 * imu_spi_write_register - SPI写入单个寄存器
 * @reg: 寄存器地址
 * @value: 要写入的数据
 * @返回值: 成功=0, 失败=负值
 */
static int imu_spi_write_register(uint8_t reg, uint8_t value)
{
	int ret;
	uint8_t tx_buf[2];
	
	// SPI写入：最高位为0表示写操作
	tx_buf[0] = reg & 0x7F;
	tx_buf[1] = value;
	
	struct spi_buf tx_buf_desc = {
		.buf = tx_buf,
		.len = 2
	};
	struct spi_buf_set tx_set = {
		.buffers = &tx_buf_desc,
		.count = 1
	};
	
	// 使用spi_transceive_dt进行传输
	ret = spi_transceive_dt(&imu_spi_spec, &tx_set, NULL);
	
	return ret;
}

/*
 * Device Initialization Functions - 设备初始化函数
 */

/*
 * imu_gpio_init - 初始化GPIO引脚
 * @返回值: 成功=0, 失败=负值
 */
static int imu_gpio_init(void)
{
	int ret;
	
<<<<<<< HEAD
// 初始化INT1引脚（输入，上升沿触发中断）
imu_int1_gpio = device_get_binding(CONFIG_GPIO_PIN2NAME(IMU_SPI_INT1_PIN));
if (!imu_int1_gpio) {
	LOG_ERR("Cannot find INT1 GPIO device");
	return -ENODEV;
}

ret = gpio_pin_configure(imu_int1_gpio, IMU_SPI_INT1_PIN, GPIO_INPUT | GPIO_ACTIVE_HIGH);
=======
	// 初始化INT1引脚（输入，上升沿触发中断）
	imu_int1_gpio = device_get_binding(CONFIG_GPIO_PIN2NAME(IMU_SPI_INT1_PIN));
	if (!imu_int1_gpio) {
		LOG_ERR("Cannot find INT1 GPIO device");
		return -ENODEV;
	}
	
	ret = gpio_pin_configure(imu_int1_gpio, IMU_SPI_INT1_PIN % 32, GPIO_INPUT | GPIO_ACTIVE_HIGH);
>>>>>>> 0816494d0e45b2f49ed537e00bb1a9df3467248e
	if (ret) {
		LOG_ERR("Failed to configure INT1 pin");
		return ret;
	}
	
	LOG_INF("GPIO initialization completed");
	return 0;
}

/*
 * imu_spi_init - 初始化SPI设备
 * @返回值: 成功=0, 失败=负值
 */
static int imu_spi_init(void)
{
	// 获取SPI设备 (使用SPI_1)
	imu_spi_spec.bus = device_get_binding("SPI_1");
	if (!imu_spi_spec.bus) {
		LOG_ERR("Cannot find SPI device: SPI_1");
		return -ENODEV;
	}
	
	imu_spi_spec.config = imu_spi_config;
	
	LOG_INF("SPI device ready");
	return 0;
}

/*
 * imu_lsm6dso_who_am_i - 读取设备ID验证传感器
 * @返回值: 设备ID值
 */
uint8_t imu_lsm6dso_who_am_i(void)
{
	uint8_t who_am_i;
	int ret;
	
	ret = imu_spi_read_register(LSM6DSO_WHO_AM_I, &who_am_i);
	if (ret) {
		LOG_ERR("Failed to read WHO_AM_I register");
		return 0xFF;
	}else {
		LOG_INF("SPI device find!");
	}
	
	return who_am_i;
}

/*
 * imu_lsm6dso_init - 初始化LSM6DSOWTR传感器
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_init(void)
{
	int ret;
	uint8_t device_id;
	
	LOG_INF("Starting LSM6DSOWTR initialization...");
	
	// 初始化GPIO
	ret = imu_gpio_init();
	if (ret) {
		LOG_ERR("GPIO initialization failed: %d", ret);
		goto cleanup;
	}
	
	// 初始化SPI
	ret = imu_spi_init();
	if (ret) {
		LOG_ERR("SPI initialization failed: %d", ret);
		goto cleanup;
	}
	
	// 延迟确保设备稳定
	k_sleep(K_MSEC(10));
	
	// 验证设备ID
	device_id = imu_lsm6dso_who_am_i();
	if (device_id == 0xFF) {
		LOG_ERR("Communication failed, cannot read device ID");
		ret = -EIO;
		goto cleanup;
	}
	
	// LSM6DSO的设备ID应为0x6C
	if (device_id != IMU_DEVICE_ID) {
		LOG_ERR("Invalid device ID: 0x%02X (expected 0x6C)", device_id);
		ret = -ENODEV;
		goto cleanup;
	}
	
	LOG_INF("LSM6DSOWTR device found (ID: 0x%02X)", device_id);
	
	// 配置传感器
	ret = imu_lsm6dso_configure();
	if (ret) {
		LOG_ERR("Sensor configuration failed: %d", ret);
		goto cleanup;
	}
	
	// 重置运动状态
	memset(&g_motion_status, 0, sizeof(g_motion_status));
	memset(&g_imu_data, 0, sizeof(g_imu_data));
	
	g_imu_initialized = true;
	LOG_INF("LSM6DSOWTR initialization completed");
	
	return 0;
	
cleanup:
	g_imu_initialized = false;
	return ret;
}

/*
 * imu_lsm6dso_configure - 配置传感器参数
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_configure(void)
{
	int ret;
	uint8_t reg_value;
	
	LOG_INF("Configuring LSM6DSOWTR sensor...");
	
	// 1. 软复位设备
	ret = imu_spi_write_register(LSM6DSO_CTRL3_C, 0x01);
	if (ret) {
		LOG_ERR("Failed to reset device");
		return ret;
	}
	
	// 等待复位完成
	k_sleep(K_MSEC(20));
	
	// 2. 配置加速度计：104Hz, ±2g
	reg_value = CTRL1_XL_ODR_104Hz | CTRL1_XL_FS_2g;
	ret = imu_spi_write_register(LSM6DSO_CTRL1_XL, reg_value);
	if (ret) {
		LOG_ERR("Failed to configure accelerometer");
		return ret;
	}
	LOG_INF("Accelerometer configured: 104Hz, ±2g");
	
	// 3. 配置陀螺仪：104Hz, ±250dps  
	reg_value = CTRL2_G_ODR_104Hz | CTRL2_G_FS_250dps;
	ret = imu_spi_write_register(LSM6DSO_CTRL2_G, reg_value);
	if (ret) {
		LOG_ERR("Failed to configure gyroscope");
		return ret;
	}
	LOG_INF("Gyroscope configured: 104Hz, ±250dps");
	
	// 4. 配置控制寄存器3：启用BDU和地址自动递增
	reg_value = CTRL3_C_BDU | CTRL3_C_IF_INC;
	ret = imu_spi_write_register(LSM6DSO_CTRL3_C, reg_value);
	if (ret) {
		LOG_ERR("Failed to configure control register");
		return ret;
	}
	LOG_INF("Control register configured");
	
	// 5. 配置唤醒检测阈值和持续时间
	reg_value = 0x02;  // 唤醒阈值 = 2 * 15.625mg = 31.25mg
	ret = imu_spi_write_register(LSM6DSO_WAKE_UP_THS, reg_value);
	if (ret) {
		LOG_ERR("Failed to configure wakeup threshold");
		return ret;
	}
	
	reg_value = 0x01;  // 唤醒持续时间 = 1 * 6.4ms = 6.4ms
	ret = imu_spi_write_register(LSM6DSO_WAKE_UP_DUR, reg_value);
	if (ret) {
		LOG_ERR("Failed to configure wakeup duration");
		return ret;
	}
	
	LOG_INF("Sensor configuration completed");
	return 0;
}

/*
 * Data Reading Functions - 数据读取函数
 */

/*
 * imu_lsm6dso_read_raw_data - 读取原始传感器数据
 * @acc_data: 加速度计原始数据数组[x_l, x_h, y_l, y_h, z_l, z_h]
 * @gyro_data: 陀螺仪原始数据数组[x_l, x_h, y_l, y_h, z_l, z_h]
 * @返回值: 成功=0, 失败=负值
 */
static int imu_lsm6dso_read_raw_data(uint8_t *acc_data, uint8_t *gyro_data)
{
	int ret;
	uint8_t reg_addr;
	
	// 读取陀螺仪数据 (6字节连续读取)
	reg_addr = LSM6DSO_OUTX_L_G;
	for (int i = 0; i < 6; i++) {
		ret = imu_spi_read_register(reg_addr + i, &gyro_data[i]);
		if (ret) {
			LOG_ERR("Failed to read gyro data at reg 0x%02X", reg_addr + i);
			return ret;
		}
	}
	
	// 读取加速度计数据 (6字节连续读取) 
	reg_addr = LSM6DSO_OUTX_L_A;
	for (int i = 0; i < 6; i++) {
		ret = imu_spi_read_register(reg_addr + i, &acc_data[i]);
		if (ret) {
			LOG_ERR("Failed to read accel data at reg 0x%02X", reg_addr + i);
			return ret;
		}
	}
	
	return 0;
}

/*
 * imu_lsm6dso_convert_to_float - 将原始数据转换为浮点数
 * @raw_data: 原始数据(高低字节)
 * @scale: 缩放因子
 * @返回值: 转换后的浮点值
 */
static float imu_lsm6dso_convert_to_float(uint8_t low_byte, uint8_t high_byte, float scale)
{
	int16_t raw_value;
	
	// 组合高低字节
	raw_value = (int16_t)((high_byte << 8) | low_byte);
	
	// 转换为浮点数并应用缩放因子
	return (float)raw_value * scale;
}

/*
 * imu_lsm6dso_read_accel - 读取加速度计数据
 * @data: 存储加速度计数据的结构体
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_read_accel(imu_axis_data_t *data)
{
	int ret;
	uint8_t acc_data[6];
	
	if (!g_imu_initialized || !data) {
		return -EINVAL;
	}
	
	// 读取原始加速度计数据
	ret = imu_lsm6dso_read_raw_data(acc_data, NULL);
	if (ret) {
		return ret;
	}
	
	// 转换为16位有符号整数
	data->x = (int16_t)((acc_data[1] << 8) | acc_data[0]);
	data->y = (int16_t)((acc_data[3] << 8) | acc_data[2]);  
	data->z = (int16_t)((acc_data[5] << 8) | acc_data[4]);
	
	return 0;
}

/*
 * imu_lsm6dso_read_gyro - 读取陀螺仪数据
 * @data: 存储陀螺仪数据的结构体
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_read_gyro(imu_axis_data_t *data)
{
	int ret;
	uint8_t gyro_data[6];
	
	if (!g_imu_initialized || !data) {
		return -EINVAL;
	}
	
	// 读取原始陀螺仪数据
	ret = imu_lsm6dso_read_raw_data(NULL, gyro_data);
	if (ret) {
		return ret;
	}
	
	// 转换为16位有符号整数
	data->x = (int16_t)((gyro_data[1] << 8) | gyro_data[0]);
	data->y = (int16_t)((gyro_data[3] << 8) | gyro_data[2]);
	data->z = (int16_t)((gyro_data[5] << 8) | gyro_data[4]);
	
	return 0;
}

/*
 * imu_lsm6dso_read_full - 读取完整的六轴数据
 * @data: 存储完整数据的结构体
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_read_full(imu_full_data_t *data)
{
	int ret;
	uint8_t acc_data[6], gyro_data[6];
	
	if (!g_imu_initialized || !data) {
		return -EINVAL;
	}
	
	// 读取原始数据
	ret = imu_lsm6dso_read_raw_data(acc_data, gyro_data);
	if (ret) {
		return ret;
	}
	
	// 组合加速度计数据
	data->acc.x = (int16_t)((acc_data[1] << 8) | acc_data[0]);
	data->acc.y = (int16_t)((acc_data[3] << 8) | acc_data[2]);
	data->acc.z = (int16_t)((acc_data[5] << 8) | acc_data[4]);
	
	// 组合陀螺仪数据
	data->gyro.x = (int16_t)((gyro_data[1] << 8) | gyro_data[0]);
	data->gyro.y = (int16_t)((gyro_data[3] << 8) | gyro_data[2]);
	data->gyro.z = (int16_t)((gyro_data[5] << 8) | gyro_data[4]);
	
	return 0;
}

/*
 * Motion Detection Algorithms - 动作检测算法
 */

/*
 * 简单浮点绝对值函数 - 替代fabs
 */
static float simple_fabs(float value)
{
	return (value < 0.0f) ? -value : value;
}

/*
 * calculate_accel_magnitude - 计算加速度矢量大小
 * @acc: 加速度计数据
 * @返回值: 加速度矢量大小
 */
static float calculate_accel_magnitude(imu_axis_data_t *acc)
{
	float x_g, y_g, z_g;
	
	// 转换为g值 (±2g量程, 灵敏度约为0.061mg/LSB)
	x_g = imu_lsm6dso_convert_to_float((uint8_t)(acc->x & 0xFF), (uint8_t)((acc->x >> 8) & 0xFF), 0.000061f);
	y_g = imu_lsm6dso_convert_to_float((uint8_t)(acc->y & 0xFF), (uint8_t)((acc->y >> 8) & 0xFF), 0.000061f);
	z_g = imu_lsm6dso_convert_to_float((uint8_t)(acc->z & 0xFF), (uint8_t)((acc->z >> 8) & 0xFF), 0.000061f);
	
	// 计算矢量大小 - 使用简单的近似算法避免sqrtf
	float magnitude_squared = x_g*x_g + y_g*y_g + z_g*z_g;
	
	// 简单近似开方: 如果 magnitude_squared < 1，结果约为 magnitude_squared
	// 如果 magnitude_squared >= 1，结果约为 1 + (magnitude_squared-1)/2
	if (magnitude_squared < 1.0f) {
		return magnitude_squared;
	} else {
		return 1.0f + (magnitude_squared - 1.0f) * 0.5f;
	}
}

/*
 * imu_lsm6dso_pickup_putdown_algorithm - 拿起/放下动作检测算法
 * @data: 当前传感器数据
 * 
 * 算法原理：
 * - 拿起：设备从静止状态突然加速（总加速度增加超过阈值）
 * - 放下：设备从运动状态突然减速或静止（总加速度减少超过阈值）
 * - 静止：加速度大小接近1g（重力加速度）
 */
void imu_lsm6dso_pickup_putdown_algorithm(imu_full_data_t *data)
{
	static float last_magnitude = 0.0f;
	static uint32_t last_detect_time = 0;
	static bool was_stationary = true;
	
	if (!data || !g_imu_initialized) {
		return;
	}
	
	uint32_t current_time = k_uptime_get_32();
	float current_magnitude = calculate_accel_magnitude(&data->acc);
	
	// 防止重复检测（最小间隔500ms）
	if (current_time - last_detect_time < 500) {
		last_magnitude = current_magnitude;
		return;
	}
	
	// 检测拿起动作
	// 条件：从静止状态（~1g）突然增加超过阈值
	if (was_stationary && 
		current_magnitude > accel_magnitude_threshold &&
		simple_fabs(current_magnitude - 1.0f) > 0.2f) {
		
		g_motion_status.pickup_detected = true;
		g_motion_status.last_pickup_time = current_time;
		last_detect_time = current_time;
		
		LOG_INF("Pickup motion detected! Accel magnitude: %.3fg", current_magnitude);
	}
	
	// 检测放下动作  
	// 条件：从运动状态快速回到静止（接近1g）
	else if (!was_stationary && 
		 current_magnitude >= 0.9f && current_magnitude <= 1.1f &&
		 simple_fabs(last_magnitude - current_magnitude) > 0.3f) {
		
		g_motion_status.putdown_detected = true;
		g_motion_status.last_putdown_time = current_time;
		last_detect_time = current_time;
		
		LOG_INF("Putdown motion detected! Accel magnitude: %.3fg", current_magnitude);
	}
	
	// 更新静止状态标志
	was_stationary = (current_magnitude >= 0.95f && current_magnitude <= 1.05f);
	
	last_magnitude = current_magnitude;
}

/*
 * imu_lsm6dso_walking_detection_algorithm - 走路动作检测算法
 * @data: 当前传感器数据
 *
 * 算法原理：
 * - 周期性加速度变化检测
 * - 加速度大小变化的频率和幅度分析
 * - 典型的走路产生0.5-2Hz的周期性加速度变化
 */
void imu_lsm6dso_walking_detection_algorithm(imu_full_data_t *data)
{
	#define WALKING_SAMPLE_BUFFER 128  // 采样缓冲区大小
	#define WALKING_FREQ_MIN 2         // 最小走路频率 (Hz)
	#define WALKING_FREQ_MAX 8         // 最大走路频率 (Hz)
	
	static float accel_buffer[WALKING_SAMPLE_BUFFER];
	static int buffer_index = 0;
	static uint32_t last_sample_time = 0;
	static uint32_t last_walking_detection = 0;
	
	if (!data || !g_imu_initialized) {
		return;
	}
	
	uint32_t current_time = k_uptime_get_32();
	
	// 限制采样频率为10Hz
	if (current_time - last_sample_time < 100) {
		return;
	}
	
	float magnitude = calculate_accel_magnitude(&data->acc);
	
	// 填充缓冲区
	accel_buffer[buffer_index] = magnitude;
	buffer_index = (buffer_index + 1) % WALKING_SAMPLE_BUFFER;
	
	// 只有缓冲区满时才进行分析
	static bool buffer_full = false;
	if (buffer_index == 0) {
		buffer_full = true;
	}
	
	if (!buffer_full) {
		last_sample_time = current_time;
		return;
	}
	
	// 防止重复检测
	if (current_time - last_walking_detection < 1000) {
		last_sample_time = current_time;
		return;
	}
	
	// 计算加速度变化的方差和标准差
	float sum = 0.0f, sum_squares = 0.0f;
	int sample_count = WALKING_SAMPLE_BUFFER;
	
	for (int i = 0; i < sample_count; i++) {
		sum += accel_buffer[i];
		sum_squares += accel_buffer[i] * accel_buffer[i];
	}
	
	float mean = sum / sample_count;
	float variance = (sum_squares / sample_count) - (mean * mean);
	
	// 简单近似平方根 - 避免sqrtf
	float std_dev;
	if (variance < 1.0f) {
		std_dev = variance;  // 小值的简化处理
	} else {
		std_dev = 1.0f + (variance - 1.0f) * 0.5f;  // 大值的线性近似
	}
	
	// 走路检测条件
	// 1. 加速度变化大于阈值（表明有运动）
	// 2. 变异系数（标准差/均值）在一定范围内
	float cv = (mean > 0.001f) ? std_dev / mean : 0.0f;
	
	if (std_dev > walking_accel_threshold && 
		cv > 0.05f && cv < 0.3f &&
		mean > 0.95f && mean < 1.05f) {
		
		g_motion_status.walking_detected = true;
		g_motion_status.last_walking_time = current_time;
		last_walking_detection = current_time;
		
		LOG_INF("Walking detected! Std:%.3fg, Mean:%.3fg, CV:%.3f", 
				std_dev, mean, cv);
	}
	
	last_sample_time = current_time;
}

/*
 * Interrupt Handlers - 中断处理函数
 */

/*
 * imu_lsm6dso_int1_handler - INT1引脚中断处理（动作检测中断）
 */
void imu_lsm6dso_int1_handler(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	uint32_t current_time = k_uptime_get_32();
	
	// INT1通常用于唤醒和重大动作检测
	LOG_DBG("INT1 interrupt triggered at %d ms", current_time);
	
	// 在此可以触发紧急数据采集或状态更新
	// 具体处理取决于实际应用场景
}

/*
 * imu_lsm6dso_int2_handler - INT2引脚中断处理（数据就绪中断） 
 */
void imu_lsm6dso_int2_handler(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	uint32_t current_time = k_uptime_get_32();
	
	// INT2通常用于数据就绪中断
	LOG_DBG("INT2 interrupt triggered at %d ms", current_time);
	
	// 触发数据读取和处理
	imu_full_data_t data;
	int ret = imu_lsm6dso_read_full(&data);
	
	if (ret == 0) {
		// 更新全局数据
		memcpy(&g_imu_data, &data, sizeof(g_imu_data));
		
		// 执行动作检测算法
		imu_lsm6dso_pickup_putdown_algorithm(&data);
		imu_lsm6dso_walking_detection_algorithm(&data);
	}
}

/*
 * Utility Functions - 辅助函数
 */

/*
 * imu_lsm6dso_enable_motion_detection - 启用运动检测功能
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_enable_motion_detection(void)
{
	int ret;
	uint8_t reg_value;
	
	if (!g_imu_initialized) {
		return -EINVAL;
	}
	
	// 配置INT1引脚用于唤醒中断
	reg_value = 0x20;  // 启用唤醒中断到INT1
	ret = imu_spi_write_register(LSM6DSO_MD1_CFG, reg_value);
	if (ret) {
		LOG_ERR("Failed to configure MD1_CFG");
		return ret;
	}
	
	// 配置中断引脚
	reg_value = 0x40;  // 配置INT1为推挽输出，上升沿有效
	ret = imu_spi_write_register(0x0D, reg_value);  // INT1_CTRL
	if (ret) {
		LOG_ERR("Failed to configure INT1_CTRL");
		return ret;
	}
	
	// 设置中断回调
	gpio_init_callback(&int1_cb, imu_lsm6dso_int1_handler, BIT(IMU_SPI_INT1_PIN % 32));
	ret = gpio_add_callback(imu_int1_gpio, &int1_cb);
	if (ret) {
		LOG_ERR("Failed to add INT1 callback");
		return ret;
	}
	
	// 启用中断
	ret = gpio_pin_interrupt_configure(imu_int1_gpio, IMU_SPI_INT1_PIN % 32, 
								GPIO_INT_EDGE_TO_ACTIVE);
	if (ret) {
		LOG_ERR("Failed to configure INT1 interrupt");
		return ret;
	}
	
	LOG_INF("Motion detection enabled");
	return 0;
}

/*
 * imu_lsm6dso_enable_wakeup_detection - 启用唤醒检测
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_enable_wakeup_detection(void)
{
	
	if (!g_imu_initialized) {
		return -EINVAL;
	}
	
	return imu_lsm6dso_enable_motion_detection();
}

/*
 * imu_lsm6dso_enable_pickup_detection - 启用拿起检测
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_enable_pickup_detection(void)
{
	// 通过算法实现，无需硬件配置
	LOG_INF("Pickup detection algorithm enabled");
	return 0;
}

/*
 * imu_lsm6dso_enable_walking_detection - 启用走路检测
 * @返回值: 成功=0, 失败=负值
 */
int imu_lsm6dso_enable_walking_detection(void)
{
	// 通过算法实现，无需硬件配置
	LOG_INF("Walking detection algorithm enabled");
	return 0;
}

/*
 * Debug and Monitoring Functions - 调试监控函数
 */

/*
 * imu_lsm6dso_print_data - 打印传感器数据
 */
void imu_lsm6dso_print_data(imu_full_data_t *data)
{
	if (!data) {
		return;
	}
	
	LOG_INF("IMU Data - Acc: X:%d Y:%d Z:%d | Gyro: X:%d Y:%d Z:%d",
			data->acc.x, data->acc.y, data->acc.z,
			data->gyro.x, data->gyro.y, data->gyro.z);
}

/*
 * imu_lsm6dso_print_motion_status - 打印运动状态
 */
void imu_lsm6dso_print_motion_status(imu_motion_status_t *status)
{
	if (!status) {
		return;
	}
	
	LOG_INF("Motion Status - Pickup:%d Putdown:%d Walking:%d Freefall:%d",
			status->pickup_detected, status->putdown_detected, 
			status->walking_detected, status->freefall_detected);
}

/*
 * Task Control Functions - 任务控制函数
 */

/*
 * imu_lsm6dso_task_start - 启动IMU数据采集任务
 */
void imu_lsm6dso_task_start(void)
{
	int ret;
	
	LOG_INF("Starting IMU data acquisition task...");
	
	// 初始化传感器
	ret = imu_lsm6dso_init();
	if (ret) {
		LOG_ERR("IMU initialization failed: %d", ret);
		return;
	}
	
	// 启用运动检测
	imu_lsm6dso_enable_pickup_detection();
	imu_lsm6dso_enable_walking_detection();  
	
	LOG_INF("IMU task started successfully");
}

/*
 * imu_lsm6dso_task_stop - 停止IMU任务
 */
void imu_lsm6dso_task_stop(void)
{
	if (!g_imu_initialized) {
		return;
	}
	
	LOG_INF("Stopping IMU task...");
	
	// 禁用中断
	gpio_pin_interrupt_configure(imu_int1_gpio, IMU_SPI_INT1_PIN, GPIO_INT_DISABLE);
	
	// 清理GPIO回调
	gpio_remove_callback(imu_int1_gpio, &int1_cb);
	
	// 重置设备状态
	imu_spi_write_register(LSM6DSO_CTRL1_XL, 0x00);  // 禁用加速度计
	imu_spi_write_register(LSM6DSO_CTRL2_G, 0x00);   // 禁用陀螺仪
	
	// 重置全局状态
	g_imu_initialized = false;
	memset(&g_motion_status, 0, sizeof(g_motion_status));
	
	LOG_INF("IMU task stopped");
}

/*
 * Main Application Interface - 应用主接口
 */

static void user_imu_lsm6dsow_msg_proc(void *p1, void *p2, void *p3)
{
	struct app_msg msg = { 0 };
	bool terminated = false;

	LOG_INF("IMU LSM6DSOW message process started");

	// 启动IMU任务
	imu_lsm6dso_task_start();

	while (!terminated)
	{
		if (receive_msg(&msg, thread_timer_next_timeout()))
		{
			switch(msg.type)
			{
				case MSG_IMU_READ_DATA:
					{
						// 读取IMU数据请求
						imu_full_data_t *data_ptr = (imu_full_data_t *)msg.ptr;
						if (data_ptr) {
							int ret = imu_lsm6dso_read_full(data_ptr);
							if (ret == 0) {
								imu_lsm6dso_print_data(data_ptr);
							}
						}
					}
					break;
					
				case MSG_IMU_GET_MOTION_STATUS:
					{
						// 获取运动状态请求
						imu_motion_status_t *status_ptr = (imu_motion_status_t *)msg.ptr;
						if (status_ptr) {
							memcpy(status_ptr, &g_motion_status, sizeof(g_motion_status));
							// 清除已检测的标志
							g_motion_status.pickup_detected = false;
							g_motion_status.putdown_detected = false;
							g_motion_status.walking_detected = false;
						}
					}
					break;
					
				case MSG_IMU_START_DETECTION:
					{
						// 启动特定检测功能
						uint8_t detection_type = (uint8_t)msg.value;
						
						switch(detection_type) {
							case 0: imu_lsm6dso_enable_pickup_detection(); break;
							case 1: imu_lsm6dso_enable_walking_detection(); break;
							case 2: imu_lsm6dso_enable_wakeup_detection(); break;
							default: break;
						}
					}
					break;
					
				case MSG_IMU_STOP:
						terminated = true;
						break;
					
				default:
					break;
			}
		}
		
		// 定期数据采集和处理（模拟中断触发）
		if (g_imu_initialized) {
			imu_full_data_t current_data;
			int ret = imu_lsm6dso_read_full(&current_data);
			
			if (ret == 0) {
				// 更新最后成功读取数据的时间戳
				last_timestamp = k_uptime_get_32();
				
				// 复制到全局变量
				memcpy(&g_imu_data, &current_data, sizeof(current_data));
				
				// 执行动作检测算法
				imu_lsm6dso_pickup_putdown_algorithm(&current_data);
				imu_lsm6dso_walking_detection_algorithm(&current_data);
				
				// 调试：每5秒打印一次数据
				static uint32_t last_print_time = 0;
				uint32_t current_time = k_uptime_get_32();
				if (current_time - last_print_time >= 5000) {
					imu_lsm6dso_print_data(&current_data);
					LOG_INF("Time since last data: %d ms", current_time - last_timestamp);
					last_print_time = current_time;
				}
			}
		}
	
	}

	// 任务结束，停止IMU
	imu_lsm6dso_task_stop();
	LOG_INF("IMU LSM6DSOW message process terminated");
}

APP_DEFINE(user_imu_lsm6dsow, imu_lsm6dsow_stack_area, sizeof(imu_lsm6dsow_stack_area),
		CONFIG_APP_PRIORITY,DEFAULT_APP| FOREGROUND_APP, NULL, NULL, NULL,
	   user_imu_lsm6dsow_msg_proc, NULL);

#endif  // CONFIG_AILY_IMU
