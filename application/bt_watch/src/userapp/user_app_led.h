#ifndef __USER_APP_LED_H__
#define __USER_APP_LED_H__
#include <os_common_api.h>
#include "noise_cancel.h"
#include <drivers/pwm.h>

#if(1)

/* 
 * RED(51), GREEN(50), BLUE(49) - 低电平点亮
 * LED控制逻辑: 0=点亮, 1=熄灭 (共阳极)
 */
#define LED_OFF SET_GPIO_LOW(49); SET_GPIO_LOW(50); SET_GPIO_LOW(51);

/* 单色彩灯控制 - 激活时熄灭对应颜色LED */
#define BLUE(x)     if(x) SET_GPIO_HIGH(49);else SET_GPIO_LOW(49);    // x=1:熄灭蓝色, x=0:点亮蓝色
#define GREEN(x)    if(x) SET_GPIO_HIGH(50);else SET_GPIO_LOW(50);    // x=1:熄灭绿色, x=0:点亮绿色
#define RED(x)   	if(x) SET_GPIO_HIGH(51);else SET_GPIO_LOW(51);    // x=1:熄灭红色, x=0:点亮红色

/* 复合色彩灯控制 - 激活时显示对应颜色 */
#define WHITE(x)    if(x){SET_GPIO_HIGH(49);SET_GPIO_HIGH(50);SET_GPIO_HIGH(51);} else {SET_GPIO_LOW(49); SET_GPIO_LOW(50);SET_GPIO_LOW(51);}  // 三基色全亮=白光
#define VIOLET(x)   if(x){SET_GPIO_HIGH(49);SET_GPIO_HIGH(51);} else {SET_GPIO_LOW(49);SET_GPIO_LOW(51);}  // 红色+蓝色=紫光
#define ORANGE(x)   if(x){SET_GPIO_HIGH(50);SET_GPIO_HIGH(51);} else {SET_GPIO_LOW(50);SET_GPIO_LOW(51);}  // 绿色+红色=橙光
#else
extern const struct device *pwm_dev;
static inline void RED_set(uint32_t x) { 
    if (pwm_dev) {
        pwm_pin_set_usec(pwm_dev, 2, 2550, x, PWM_POLARITY_INVERTED);
    }
}
static inline void GREEN_set(uint32_t x) { 
    if (pwm_dev) {
        pwm_pin_set_usec(pwm_dev, 1, 2550, x, PWM_POLARITY_INVERTED);
    }
}
static inline void BLUE_set(uint32_t x) { 
    if (pwm_dev) {
        pwm_pin_set_usec(pwm_dev, 0, 2550, x, PWM_POLARITY_INVERTED);
    }
}
#define LED_OFF RED_set(0);GREEN_set(0);BLUE_set(0);
#define BLUE(x)     if(x) BLUE_set(1000);else BLUE_set(0);
#define GREEN(x)    if(x) GREEN_set(500);else GREEN_set(0);
#define RED(x)   	if(x) RED_set(1000);else RED_set(0);
#define WHITE(x)    if(x){BLUE_set(1000);GREEN_set(500);RED_set(1000);} else {BLUE_set(0); GREEN_set(0);RED_set(0);}
#define VIOLET(x)   if(x){BLUE_set(1000);RED_set(1000);} else {BLUE_set(0);RED_set(0);}
#define ORANGE(x)   if(x){GREEN_set(500);RED_set(1000);} else {GREEN_set(0);RED_set(0);}
#define WHITE_set(x,y,z) {BLUE_set(x);GREEN_set(y);RED_set(z);}
#endif

/* 
 * 用户LED颜色枚举 - 定义系统中使用的所有LED颜色
 * 在user_set_led_colour函数中作为第一个参数使用
 */
typedef enum{
	Red,    // 红色 - 用于电量不足、错误状态
	Green,  // 绿色 - 用于正常状态、充电完成
	Blue,   // 蓝色 - 用于录音状态、蓝牙连接
	Orange, // 橙色 - 用于警告状态、emmc满
	White,  // 白色 - 用于绑定状态
	Violet, // 紫色 - 用于关机状态
	empty,  // 空，无颜色 - 用于熄灭所有LED
}user_led_colour;
	
/*
 * LED工作模式枚举 - 定义LED的显示方式
 * 在user_set_led_colour函数中作为第二个参数使用
 */
typedef enum{
	Breathing,								//呼吸灯 - LED亮度渐变呼吸效果
	Steady,									//常亮 - LED保持恒定亮度
	Breathing_interval,						//延时呼吸灯 - 周期性呼吸效果
}user_led_static;

// typedef enum{
// 	charge_in_no_record_low,			//充电不录音，电量<=90%				//红灯常亮
// 	charge_in_no_record_pull,			//充电不录音，90%<电量<100%			//黄灯闪烁
// 	charge_in_no_record_full,			//充电不录音，电量100%				//绿灯常亮			
// 	charge_in_record_low,				//充电录音，电量<20%				//红灯闪烁
// 	charge_in_record_pull,				//充电录音，电量>20%				//绿灯闪烁
// 	// charge_in_record_full,			//充电录音，电量100%				
// 	charge_out_record_low,				//不充电录音，电量<20%				//红灯呼吸
// 	charge_out_record_pull,				//不充电录音，电量>20%				//绿灯呼吸
// 	charge_out_no_record,				//不录音不充电						//熄灭

// 	led_power_on_low,					//开机电量不足<20%					//红灯亮五秒
// 	led_power_on_high,					//开机电量充足>20%					//绿灯亮五秒
// 	led_power_off,						//关机								//低电关机

// 	key_down,							//按键按下							//蓝灯常亮
// 	key_up,								//按键释放							//恢复原来灯光
// 	key_fail,							//按键失败							//红灯闪烁
// 	//////////////////////////////先不管////////////////////////////////////////////////////		
// 	app_binding_wait,					//等待绑定							//白灯闪烁
// 	app_binding_success_power_low,		//绑定成功<10%						//红灯闪烁，延迟5s关闭红灯闪烁
// 	app_binding_success_power_high,		//绑定成功>10%						//白灯常亮
// 	emmc_full,							//emmc满
// }user_led_event;

/*
 * LED事件枚举 - 定义所有触发LED显示的系统事件
 * 使用优先级: record_start(最高) > charge events > binding events > empty(最低)
 */
typedef enum{
	// 充电状态事件
	charge_in_power_low,				//充电不录音，电量<=90%				//红灯呼吸
	charge_in_power_pull,				//充电不录音，90%<电量<100%			//绿灯呼吸 
	charge_in_power_full,				//充电不录音，电量100%				//绿灯常亮

	// 绑定状态事件
	app_binding_wait,					//等待绑定							//白灯呼吸
	app_binding_low,					//等待绑定							//红灯呼吸
	app_binding_success_power_low,		//绑定成功<10%						//红灯常亮，延迟5s后关闭
	app_binding_success_power_high,		//绑定成功>10%						//白灯常亮，延迟5s后关闭
	
	// 系统状态事件
	emmc_full,							//emmc满							//橙灯常亮
	led_power_off,						//关机								//紫灯常亮

	// 录音状态事件 (最高优先级)
	record_start,						//录音开始							//蓝灯常亮
	record_stop_no_power_in,			///不充电录音停止					//灯光熄灭
	record_stop_power_in,				//充电录音停止						//恢复充电灯光

	// 特殊状态 
	even_empty_number,  // 无事件，清除所有LED状态
}user_led_event;


/*
 * LED状态管理结构体 - 管理所有LED的实时状态
 * 系统中有多个LED事件同时发生时，用这个结构体来管理优先级和状态
 */
typedef struct led_t {
	uint8_t led_mode[empty];     // 存储每个颜色LED的工作模式（Breathing/Steady等）
	uint8_t led_contorl[3];      // RGB三色的独立控制状态
	uint8_t led_onoff[empty];    // 存储每个颜色LED的开关状态（1=开启, 0=关闭）
} user_led_t;

extern user_led_t _led;  // 全局LED状态实例
uint8_t get_state_power(void);
void user_led_init(void);
void hrtimer_poweroff_init(void);
void user_set_led_colour(user_led_colour colour,user_led_static state);
void user_app_led_event_pro(uint8_t event);
void cal_state_set_led(uint8_t event);
void app_hr_timer_state(int value);
void user_dwork_init(void);
void led_set_clour(user_led_colour colour,uint8_t x);
void key_motor_task_start(uint8_t mode);
void key_motor_task_stop(void);


#endif


