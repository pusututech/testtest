#include <os_common_api.h>
#include "app_defines.h"
#include <app_manager.h>
#include "led_manager.h"
#include <led_hal.h>
#include <os_common_api.h>
#include <mem_manager.h>
#include <string.h>
#include <sys_monitor.h>
#include "user_app_led.h"

#include "noise_cancel.h"
#include "hotplug_manager.h"
#include "drivers/power_supply.h"
#include <acts_bluetooth/services/bas.h>
#include "userapp.h"
#include "sys_wakelock.h"
#include "task_wdt_manager.h"
#include "drivers/hrtimer.h"
#include "userapp.h"
#include "noise_cancel.h"
#include "mcu_ta202.h"
#include "power_manager.h"
user_led_t _led;
/////////////////////////
//0:红色，1：绿色，2蓝色
/////////////////////////
    // SET_GPIO_HIGH(49);
	// SET_GPIO_HIGH(50);
	// SET_GPIO_HIGH(51);51 50 49
#define BLUE_LED_ON SET_GPIO_LOW(49); SET_GPIO_HIGH(50); SET_GPIO_HIGH(51);
#define GREEN_LED_ON SET_GPIO_HIGH(49); SET_GPIO_LOW(50); SET_GPIO_HIGH(51);
#define RED_LED_ON SET_GPIO_HIGH(49); SET_GPIO_HIGH(50); SET_GPIO_LOW(51);
#define ORANGE_LED_ON SET_GPIO_LOW(51); SET_GPIO_LOW(50); SET_GPIO_HIGH(49);
#define WHITE_LED_ON SET_GPIO_LOW(49); SET_GPIO_LOW(50); SET_GPIO_LOW(51);

static K_MUTEX_DEFINE(userapp_led_mutex);
#define DEALY_LED_OFF_USER_HRTIMER 0
#if(DEALY_LED_OFF_USER_HRTIMER)
struct hrtimer led_hrtimer;
struct k_delayed_work led_hrtimer_work_stop;
#else
struct k_delayed_work led_steady_dealy_off_work;
#endif
static bool led_flag=false;
const struct device *pwm_dev=NULL;
extern uint8_t user_charge_state;
extern int nvram_config_set_factory(const char *name, const void *data, int len);
extern int nvram_config_set(const char *name, const void *data, int len);
extern void ver_send(void);
uint8_t get_state_power(void){
	t_media_processor *processor = get_processor_struct();
	uint8_t out =0;
	if(processor->power_full==1){
		if(processor->charge_ntc_state==0||processor->charge_ntc_state==5){
			out=BAT_CHG_EVENT_DC5V_OUT;
		}
		else{
			out=3;
		}
	}else{
		out=processor->power_state;//hotplug_manager_get_state(HOTPLUG_CHARGER);
	}
	return out;
}
void led_set_clour(user_led_colour colour,uint8_t x){
		switch(colour){
		case Red:
			// LED_OFF
			BLUE(0)
			GREEN(0)
			RED(x)
			break;
		case Green:
			// LED_OFF
			BLUE(0)
			GREEN(x)
			RED(0)
			break;
		case Orange:
			// LED_OFF
			BLUE(0)
			ORANGE(x)
			break;
		case Blue:
			// LED_OFF
			BLUE(x)
			GREEN(0)
			RED(0)
			break;
		case White:
			// LED_OFF
			WHITE(x);
			break;
		case Violet:
			// LED_OFF
			GREEN(0)
			VIOLET(x)
			break;
		default:
			LED_OFF
			break;
	}
}
void set_pro_charge_led(uint8_t x){
	led_set_clour(x,1);
}
void user_set_led_colour(user_led_colour colour,user_led_static state)
{
	if(colour==empty){
		LED_OFF
		for(int i=0;i<empty;i++){
			_led.led_onoff[i]=0;
		}
	}
	else{
		for(int i=0;i<empty;i++){
			if(colour==i)
				_led.led_onoff[i]=1;
			else
				_led.led_onoff[i]=0;
		}
	}
	_led.led_mode[colour]=state;
	printk("led_colour:%d,led_state:%d\n",colour,state);
}

// void user_set_led_colour(user_led_colour colour,user_led_static state){
// 	switch(colour){
// 		case Red:
// 			led_manager_set_display(Green,LED_OFF,500,NULL);
// 			led_manager_set_display(Blue,LED_OFF,500,NULL);
// 		goto colour_set;
// 		case Green:
// 			led_manager_set_display(Red,LED_OFF,500,NULL);
// 			led_manager_set_display(Blue,LED_OFF,500,NULL);
// 		goto colour_set;
// 		case Blue:
// 			led_manager_set_display(Red,LED_OFF,500,NULL);
// 			led_manager_set_display(Green,LED_OFF,500,NULL);
// 		colour_set:
// 			switch(state){
// 				case Breathing:
// 					led_manager_set_blink(0, 200, 100, 500, LED_START_STATE_ON, NULL);
// 					led_set_Breathing(colour,100,0,500,NULL);
// 					break;
// 				case Steady:
// 					led_manager_set_display(colour,LED_ON,500,NULL);
// 					break;
// 				case Breathing_interval:
// 					led_set_Breathing(colour,100,2500,500,NULL);
// 					break;
// 			}
// 		break;
// 		case Orange:
// 			led_manager_set_display(Blue,LED_OFF,500,NULL);
// 			switch(state){
// 				case Breathing:
// 					led_manager_set_blink(0, 200, 100, 500, LED_START_STATE_ON, NULL);
// 					led_set_Breathing(Red,100,0,500,NULL);
// 					led_set_Breathing(Green,100,0,500,NULL);
// 					break;
// 				case Steady:
// 					led_manager_set_display(Red,LED_ON,500,NULL);
// 					led_manager_set_display(Green,LED_ON,500,NULL);
// 					break;
// 				case Breathing_interval:
// 					led_set_Breathing(Red,100,2500,500,NULL);
// 					led_set_Breathing(Green,100,2500,500,NULL);
// 					break;
// 			}
// 		break;
// 		case empty:
// //			led_manager_sleep();
// 		break;
// 		}
// }
#if(DEALY_LED_OFF_USER_HRTIMER)
static void led_dealy_off_led_task(struct hrtimer *led_work,char time_s)
#else
static void led_dealy_off_led_task(user_dwork_t led_work,char time_s)
#endif
{
#if(DEALY_LED_OFF_USER_HRTIMER)
	if(hrtimer_is_running(led_work)){
		printk("hrtimer_stop\n");
		hrtimer_stop(led_work);
	}
	hrtimer_start(led_work,(1000*1000*time_s), (1000*1000*time_s));
#else
	t_media_processor *processor = get_processor_struct();
	if(!processor->user_dwork_flag[led_work]){
		processor->user_dwork_flag[led_work]=1;
		sys_wake_lock(PARTIAL_WAKE_LOCK);
	}
	k_delayed_work_submit(&processor->user_dwork[led_work], K_MSEC(1000*time_s));
#endif
}
#if(DEALY_LED_OFF_USER_HRTIMER)
static void led_cancel_led_task(struct hrtimer *led_work)
#else
static void led_cancel_led_task(user_dwork_t led_work)
#endif
{
#if(DEALY_LED_OFF_USER_HRTIMER)
	if(hrtimer_is_running(led_work)){
		printk("hrtimer_stop\n");
		hrtimer_stop(led_work);
	}
#else
	t_media_processor *processor = get_processor_struct();
	if(processor->user_dwork_flag[led_work]){
		processor->user_dwork_flag[led_work]=0;
		if(!k_delayed_work_cancel(&processor->user_dwork[led_work])){//任务还没开启就关闭了
			sys_wake_unlock(PARTIAL_WAKE_LOCK);
		}
	}

#endif
}
/*
 * LED事件处理函数 - LED灯效系统核心控制器
 *
 * @param event: user_led_event枚举类型，表示触发LED的具体事件
 *
 * 工作流程:
 * 1. 接收来自系统各种模块的事件通知
 * 2. 根据事件类型和优先级设置LED颜色和模式
 * 3. 管理LED冲突处理和时间延迟控制
 * 4. 保证高优先级事件(如录音)覆盖低优先级事件
 *
 * 事件优先级顺序:
 * record_start > emmc_full/led_power_off > charge events > binding events > empty
 *
 * 设计意义:
 * 这是录音卡设备状态可视化的核心机制，让用户通过LED灯光
 * 精确了解设备当前的运行状态
 */
void user_app_led_event_pro(uint8_t event)
{
	t_media_processor *processor = get_processor_struct();
	static uint8_t led_last_event=even_empty_number;
	uint8_t led_event=event;
	printk("led_event:%d\n",led_event);
	// k_mutex_lock(&userapp_led_mutex, K_FOREVER);
	
	// 录音暂停时重置LED标志，允许其他事件恢复显示
	if(processor->record_state==RECORD_PAUSE){
		led_flag=false;
	}
	
	// 获取唤醒锁，确保LED状态可以正常显示
	sys_wake_lock(PARTIAL_WAKE_LOCK);
	
	// 高优先级系统事件处理 (emmc满和关机)
	if(led_event==emmc_full||led_power_off){
		switch(led_event){
			case emmc_full:					if(!led_flag){user_set_led_colour(Orange,Steady);			 		led_flag=false;}break;
			case led_power_off:				if(!led_flag){user_set_led_colour(Violet,Steady);			 		led_flag=false;}break;
		}
	}
	led_recovery:
	
	switch(led_event){
		case charge_in_power_low:			if((!(processor->user_dwork_flag[LED_BINDING_RESERVE]==1))&&(!(processor->user_dwork_flag[LED_BINDING_SUCCEED]==1))){
												if(!led_flag){user_set_led_colour(Red,Breathing);				 	led_flag=false;}}break;
		case charge_in_power_pull:			if((!(processor->user_dwork_flag[LED_BINDING_RESERVE]==1))&&(!(processor->user_dwork_flag[LED_BINDING_SUCCEED]==1))){
												if(!led_flag){user_set_led_colour(Green,Breathing);		 		led_flag=false;}}break;
		case charge_in_power_full:			if((!(processor->user_dwork_flag[LED_BINDING_RESERVE]==1))&&(!(processor->user_dwork_flag[LED_BINDING_SUCCEED]==1))){
												if(!led_flag){user_set_led_colour(Green,Steady);			 	led_flag=false;}}break;
		case app_binding_wait:				if(!led_flag){user_set_led_colour(White,Breathing);					led_dealy_off_led_task(LED_BINDING_RESERVE,30);
																												led_flag=false;}break;
		case app_binding_low:				if(!led_flag){user_set_led_colour(Red,Breathing);					led_dealy_off_led_task(LED_BINDING_RESERVE,30);
																												led_flag=false;}break;
		case app_binding_success_power_low:	if(!led_flag){user_set_led_colour(Red,Steady);			 			led_dealy_off_led_task(LED_BINDING_SUCCEED,5);
																												led_flag=false;}break;
		case app_binding_success_power_high:if(!led_flag){user_set_led_colour(White,Steady);					led_dealy_off_led_task(LED_BINDING_SUCCEED,5);
																												led_flag=false;}break;
		case even_empty_number:				if((!(processor->user_dwork_flag[LED_BINDING_RESERVE]==1))&&(!(processor->user_dwork_flag[LED_BINDING_SUCCEED]==1))){
												if(!led_flag){user_set_led_colour(empty,Steady);			 	led_flag=false;}}break;
		case record_start:					if(!led_flag){user_set_led_colour(Blue,Steady);			 			led_flag=true;
											led_cancel_led_task(LED_BINDING_RESERVE);						led_cancel_led_task(LED_BINDING_SUCCEED);}break;
		case record_stop_no_power_in:		if(((!(processor->user_dwork_flag[LED_BINDING_RESERVE]==1))&&(!(processor->user_dwork_flag[LED_BINDING_SUCCEED]==1)))||led_flag){
												if(led_flag){user_set_led_colour(empty,Steady);		led_flag=false;}}break;
		case record_stop_power_in:			if(((!(processor->user_dwork_flag[LED_BINDING_RESERVE]==1))&&(!(processor->user_dwork_flag[LED_BINDING_SUCCEED]==1)))||led_flag){
												if(led_flag) {
													processor->charge_state=get_state_power();
													processor->batt_level = bt_bas_get_battery_level();
													if(processor->charge_state==BAT_CHG_EVENT_DC5V_IN&&processor->batt_level>10){//在充电
														if(processor->batt_level>10){
															led_event=charge_in_power_pull;
														}else{
															led_event=charge_in_power_low;
														}
													}else if(processor->charge_state==3){//满电
														led_event=charge_in_power_full;
													}else{//其他事件状态
														led_event=led_last_event;
													}
												led_flag=false;goto led_recovery;}}break;
		// case record_stop_power_in:			if(led_flag) {led_event=led_last_event;							 	led_flag=false;goto led_recovery;}break;
	}
	if(led_event!=record_start&&led_event!=record_stop_no_power_in&&led_event!=record_stop_power_in&&led_event!=app_binding_wait&&led_event!=app_binding_low &&led_event!=app_binding_success_power_low&&led_event!=app_binding_success_power_high){
		led_last_event=led_event;
	}
	printk("led_last_event:%d\n",led_last_event);
	sys_wake_unlock(PARTIAL_WAKE_LOCK);
	// k_mutex_unlock(&userapp_led_mutex);
}
static uint8_t send_data[3];
void cal_state_set_led(uint8_t event){
	t_media_processor *processor = get_processor_struct();
	uint8_t led_state=even_empty_number;
	processor->charge_state=get_state_power();
	processor->batt_level = bt_bas_get_battery_level();
	if(processor->batt_level!=processor->batt_last_level||processor->charge_state!=processor->charge_last_state){
		send_data[0]=0xE1;
		send_data[1]=processor->batt_level;
		send_data[2]=processor->charge_state;
		sus_notify(send_data,3);
	}
	// printk("batt:%d\n\n\n",processor->batt_level);
	if(event==app_binding_wait||event==app_binding_low||event==app_binding_success_power_low||
		event==record_stop_no_power_in||event==record_stop_power_in||
		event==app_binding_success_power_high||event==emmc_full||event==led_power_off){
		user_app_led_event_pro(event);
	}
	else{
		switch(processor->record_state){
			case RECORD_IDLE://不录音
			case RECORD_PAUSE://录音
			case RECORD_PRO_IDLE:
				if(processor->charge_state==BAT_CHG_EVENT_DC5V_IN)
				{
					if(processor->batt_level>10){
						led_state=charge_in_power_pull;
					}
					else{
						led_state=charge_in_power_low;
					}
				}else if(processor->charge_state==BAT_CHG_EVENT_DC5V_OUT){
					led_state=even_empty_number;
				}else if(processor->charge_state==3){
					led_state=charge_in_power_full;
				}
				break;
			case RECORD_ING:
				led_state=record_start;
				break;
		}
		user_app_led_event_pro(led_state);
	}
	processor->batt_last_level=processor->batt_level;
	processor->charge_last_state=processor->charge_state;
}
#if(CONFIG_LED_USE_HRTIMER)
static void my_led_handle(struct hrtimer *timer, void *expiry_fn_arg){
#else
static void my_led_handle(struct thread_timer *timer, void *expiry_fn_arg){
#endif
	t_media_processor *processor = get_processor_struct();
	static uint32_t wdt_cnt=0;
	if(!processor->led_test){
		for(int i=0;i<empty;i++){
			if(_led.led_onoff[i]){
				_led.led_contorl[_led.led_mode[i]]++;//控制
				//  printk("led_color:%d\n\n",i);
				switch(_led.led_mode[i]){
					case Breathing:
						if(_led.led_contorl[_led.led_mode[i]]==2){
							// LED_OFF
							led_set_clour(i,1);
						}
						if(_led.led_contorl[_led.led_mode[i]]==4){
							_led.led_contorl[_led.led_mode[i]]=0;
							// LED_OFF
							led_set_clour(i,0);
						}
					break;
					case Steady:
							_led.led_contorl[_led.led_mode[i]]=0;//常量
							// LED_OFF
							led_set_clour(i,1);
					break;
					case Breathing_interval:
						if(_led.led_contorl[_led.led_mode[i]]==2){
							// LED_OFF
							led_set_clour(i,1);
						}
						if(_led.led_contorl[_led.led_mode[i]]==4){
							// LED_OFF
							led_set_clour(i,0);
						}
						if(_led.led_contorl[_led.led_mode[i]]==10){
							_led.led_contorl[_led.led_mode[i]]=0;
						}
					break;
				}
			}
		}
	}

	wdt_cnt++;
	if(wdt_cnt%5==0){
		// task_wdt_user_feed();
	}
	if(wdt_cnt%50==0){
		// if(user_charge_state){
		// 	extern void bat_charge_update(void);
		// 	bat_charge_update();
		// }
		processor->charge_state = get_state_power();
		processor->batt_level = bt_bas_get_battery_level();
		printk("batt_level:%d\n",processor->batt_level);
		printk("charge_state:%d\n",processor->charge_state);
		if(processor->batt_level!=processor->batt_last_level||processor->charge_state!=processor->charge_last_state){
			send_data[0]=0xE1;
			send_data[1]=processor->batt_level;
			send_data[2]=processor->charge_state;
			sus_notify(send_data,3);
			send_led_tc();
		}
		processor->batt_last_level=processor->batt_level;
		processor->charge_last_state=processor->charge_state;
		// bt_bas_set_battery_level(processor->batt_level);
	}
}
// #if(DEALY_LED_OFF_USER_HRTIMER)
// static void led_steady_dealy_off_work_cb(struct hrtimer *timer, void *expiry_fn_arg){
// #else
// static void led_steady_dealy_off_work_cb(struct k_work *work){
// #endif
// 	led_flag=false;
// 	send_led_tc();
// #if(DEALY_LED_OFF_USER_HRTIMER)
// 	sys_wake_lock(PARTIAL_WAKE_LOCK);
// 	k_delayed_work_submit(&led_hrtimer_work_stop, K_MSEC(1));
// #endif
// }

void led_test(uint8_t color,uint8_t mode){
	t_media_processor *processor = get_processor_struct();
	if(processor->led_test){
		LED_OFF
		led_set_clour(color,mode);
	}
	else{
		LED_OFF
	}
}


#if(DEALY_LED_OFF_USER_HRTIMER)
static void led_hrtimer_work_stop_cb(struct k_work *work){
	if(hrtimer_is_running(&led_hrtimer)){
		printk("hrtimer_stop\n");
		sys_wake_unlock(PARTIAL_WAKE_LOCK);
		hrtimer_stop(&led_hrtimer);
	}
	else{
		k_delayed_work_submit(&led_hrtimer_work_stop, K_MSEC(1));
	}
}
#endif
void user_led_init(void){
	t_media_processor *processor = get_processor_struct();
	if(pwm_dev==NULL){
        pwm_dev=device_get_binding(CONFIG_PWM_NAME);
    }
	// led_manager_init();
#if(DEALY_LED_OFF_USER_HRTIMER)
	hrtimer_init(&led_hrtimer, led_steady_dealy_off_work_cb, NULL);
	k_delayed_work_init(&led_hrtimer_work_stop, led_hrtimer_work_stop_cb);
#else
	// k_delayed_work_init(&led_steady_dealy_off_work, led_steady_dealy_off_work_cb);
#endif
#if(CONFIG_LED_USE_HRTIMER)
	hrtimer_init(&processor->led_hrtimer, my_led_handle, NULL);
	hrtimer_start(&processor->led_hrtimer,1000*200, 1000*200);
#else
	thread_timer_init(&processor->led_timer, my_led_handle, NULL);
	thread_timer_start(&processor->led_timer,200, 200);
#endif
	// task_wdt_manager_init();
	// task_wdt_start(CONFIG_TASK_WDT_TIMEOUT);
}
void app_hr_timer_state(int value){
	t_media_processor *processor = get_processor_struct();
	if(value==USER_HRTIMER_START||value==USER_HRTIMER_RE_START){
		if(processor->record_state!=RECORD_IDLE){
			return;
		}
	}
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_HRTIMER_POWEROFF;
	msg.value=value;
	send_async_msg(APP_ID_USERAPP, &msg);
}
static void user_hr_timer_poweroff_cb(struct hrtimer *timer, void *expiry_fn_arg){
	t_media_processor *processor=(t_media_processor *)expiry_fn_arg;
	processor->poweroff_cnt++;
	printk("t:%d\n",processor->poweroff_cnt);
	if(processor->poweroff_cnt>=48){
		sys_wake_lock(FULL_WAKE_LOCK);
		k_delayed_work_submit(&processor->hrtimer_time_out, K_SECONDS(1));
		processor->poweroff_cnt=0;
	}else if(processor->poweroff_cnt%2==0){//1小时
		k_delayed_work_submit(&processor->hrtimer_time_set_bat, K_SECONDS(1));
	}
}
static void user_hrtimer_time_out_cb(struct k_work *work){
	struct app_msg msg = {0};
	msg.type= MSG_POWER_OFF;
	send_async_msg("main", &msg);
}
static void user_hrtimer_time_set_bat_cb(struct k_work *work){
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_HRTIMER_TIME_SET_BAT;
	send_async_msg("userapp", &msg);
}

void hrtimer_poweroff_init(void){
	t_media_processor *processor = get_processor_struct();
	hrtimer_init(&processor->hrtimer_poweroff, user_hr_timer_poweroff_cb, processor);
	k_delayed_work_init(&processor->hrtimer_time_out, user_hrtimer_time_out_cb);
	k_delayed_work_init(&processor->hrtimer_time_set_bat, user_hrtimer_time_set_bat_cb);
	processor->poweroff_cnt=0;
}
// void app_hr_record_state(int value){
// 	struct app_msg msg = {0};
// 	msg.type= MSG_USERAPP_HRTIMER_RESETRECORD;
// 	msg.value=value;
// 	send_async_msg(APP_ID_USERAPP, &msg);
// }
// static void user_hr_timer_setrecord_cb(struct hrtimer *timer, void *expiry_fn_arg){
// 	t_media_processor *processor=(t_media_processor *)expiry_fn_arg;
// 	sys_wake_lock(FULL_WAKE_LOCK);
// 	k_delayed_work_submit(&processor->hrtimer_setrecord_time_out, K_SECONDS(1));
// }
// static void user_hrtimer_setrecord_time_out_cb(struct k_work *work){
// 	t_media_processor *processor = get_processor_struct();
// 	struct app_msg msg = {0};
// 	msg.type= MSG_POWER_OFF;
// 	send_async_msg(APP_ID_USERAPP, &msg);
// 	sys_wake_lock(FULL_WAKE_LOCK);
// }

// void hrtimer_setrecord_init(void){
// 	t_media_processor *processor = get_processor_struct();
// 	hrtimer_init(&processor->hrtimer_setrecord, user_hr_timer_setrecord_cb, processor);
// 	k_delayed_work_init(&processor->hrtimer_setrecord_time_out, user_hrtimer_setrecord_time_out_cb);
// }
/////////////////////////////////////////////////////////user_work//////////////////////////////////////////////////////////

static void led_binding_reserve_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	processor->user_dwork_flag[LED_BINDING_RESERVE]=0;
	led_flag=false;
	send_led_tc();
	sys_wake_unlock(PARTIAL_WAKE_LOCK);
}
static void led_binding_succeed_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	processor->user_dwork_flag[LED_BINDING_SUCCEED]=0;
	led_flag=false;
	send_led_tc();
	sys_wake_unlock(PARTIAL_WAKE_LOCK);
}	
static void factory_set_work_cb(struct k_work *work){
	factory_set();
}
static void ta202_1s_set_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	if(processor->ble_mac_ctl[0]!=0){
		processor->user_dwork_flag[TA202_1S_SET]=0;
		printk("2\n\n\n\n");
		if(processor->record_state==RECORD_IDLE)
		{
			processor->key_temp=0;
			key_motor_task_start(1);
		}
		else if(processor->record_state!=RECORD_IDLE&&processor->record_state!=	RECORD_PRO_IDLE){
			ai_key_send(6);
			processor->key_temp=1;
			key_motor_task_start(0);
		}
	}else {
		printk("dev no bound trigger key press recording is filtered out.\n");
		event_type_code_save(0xA0,0x4A);
	}

}
static void ta202_order_start_work_cb(struct k_work *work){
	printk("start\n\n");
	nc_start();
	sys_wake_unlock(FULL_WAKE_LOCK);
}
static void key_motor_task_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	processor->motor_cnt++;
	if(processor->motor_cnt>10){//长按模式
		if((processor->motor_cnt-10)>=3){//300ms
			SET_GPIO_LOW(dev_motor);//关闭马达
			sys_wake_unlock(FULL_WAKE_LOCK);
		}
		else{
			k_delayed_work_submit(&processor->user_dwork[KEY_MOTOR_TASK], K_MSEC(100));
		}
	}
	else{
		if((processor->motor_cnt)==1){//短按模式
			// 保持马达开启更长时间，让用户能感知到震动
			k_delayed_work_submit(&processor->user_dwork[KEY_MOTOR_TASK], K_MSEC(200));//延长到200ms
		}
		else{
			SET_GPIO_LOW(dev_motor);//关闭马达
			sys_wake_unlock(FULL_WAKE_LOCK);
		}
	}
}
void key_motor_task_start(uint8_t mode){
	t_media_processor *processor = get_processor_struct();
	if(mode){//启动
		processor->motor_cnt=10;
		printk("key_motor_task_start\n");
	}
	else{//	停止
		processor->motor_cnt=0;
	}
	SET_GPIO_HIGH(dev_motor);//开启马达
	sys_wake_lock(FULL_WAKE_LOCK);
	if(processor->user_dwork_flag[KEY_MOTOR_TASK]==0){
		k_delayed_work_init(&processor->user_dwork[KEY_MOTOR_TASK], key_motor_task_work_cb);
		processor->user_dwork_flag[KEY_MOTOR_TASK]=1;
	}
	k_delayed_work_submit(&processor->user_dwork[KEY_MOTOR_TASK], K_MSEC(100));
}

void key_motor_task_stop(void){
	t_media_processor *processor = get_processor_struct();
	SET_GPIO_LOW(dev_motor);//开启马达
	if(!k_delayed_work_cancel(&processor->user_dwork[KEY_MOTOR_TASK])){
		sys_wake_unlock(FULL_WAKE_LOCK);
	}
}

static void stop_transmission_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	if(processor->user_dwork_flag[STOP_TRANSMISSION]==1){
		sys_wake_unlock(FULL_WAKE_LOCK);
		processor->user_dwork_flag[STOP_TRANSMISSION]=0;
	}
}
static void stop_btsleep_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	if(processor->user_dwork_flag[STOP_BTSLEEP]==1){
		sys_wake_unlock(PARTIAL_WAKE_LOCK);
		processor->user_dwork_flag[STOP_BTSLEEP]=0;
	}
}
uint8_t data_wifi_send[3];
static void wifi_ota_warit_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	int ret=wifi_ota_info_get();
	if(ret<=0){
		k_delayed_work_submit(&processor->user_dwork[WIFI_OTA_WARIT],K_MSEC(500));
	}
	else{
		processor->TL8711_Ver[0]='v';
		processor->TL8711_Ver[1]=(ret/10)+'0';
		processor->TL8711_Ver[2]='.';
		processor->TL8711_Ver[3]=(ret%10)+'0';
		processor->TL8711_Ver[4]='\0';
		printk("TL8711_ota ok:%s\n",&processor->TL8711_Ver[0]);
		ret=nvram_config_set("TL8711_Ver",&processor->TL8711_Ver[0],4);
		if(ret<0){
			printk("nvram TL8711_Ver set error\n");
		}
		else{
			printk("nvram TL8711_Ver set ok\n");
		}
		data_wifi_send[0]=DEV_OTA;
		data_wifi_send[1]=0x03;
		data_wifi_send[2]=0x01;
		sus_notify(data_wifi_send,3);
		WIFI_POWER_OFF;
		processor->wifi_power_state=0;
		ret = fs_unlink(OTA_TRL_FILE_PATH);//ota成功删除文件
		if (ret < 0) {
			printk("Failed to delete file: %d\n", ret);
		} else if(ret==0){
			printk("File %s deleted successfully.\n",OTA_TRL_FILE_PATH);
		}
		wifi_func_stop();
		sys_wake_unlock(FULL_WAKE_LOCK);
	}
}

static void wifi_202_version_timeout_work_cb1(struct k_work *work){
	static int8_t cnt=0;
	t_media_processor *processor = get_processor_struct();
	printk("stop ver1 :%d:%d:%d\n",cnt,processor->MCU_202_Ver_state,processor->TL8711_Ver_state);
	if(processor->MCU_202_Ver_state!=0){
		processor->MCU_202_Ver_state=0;
		// sys_write32(0x1000, GPION_CTL(dev_202_tx));//配置成高阻
		// sys_write32(0x1000, GPION_CTL(dev_202_rx));//配置成高阻
		set_202_power_onoff(0);//202低供电
		printk("202_Ver stop\n");
		sys_wake_unlock(FULL_WAKE_LOCK);
	}
	cnt++;
	if(cnt>=3){
		cnt=0;
	}else{
		processor->MCU_202_Ver_state=1;
		ver_send();
	}
}
static void wifi_202_version_timeout_work_cb2(struct k_work *work){
	static int8_t cnt=0;
	t_media_processor *processor = get_processor_struct();
	printk("stop ver2 :%d:%d:%d\n",cnt,processor->MCU_202_Ver_state,processor->TL8711_Ver_state);
	if(processor->TL8711_Ver_state!=0){
		processor->TL8711_Ver_state=0;
		processor->wifi_rf_state=0;
		if(processor->wifi_power_state==1){
			wifi_func_stop();
			WIFI_POWER_OFF;
			WIFI_RF_OFF();
			processor->wifi_wifo_state=0;
			// if(processor->record_send_file_state==1&&processor->record_send_file_way==1){
			// 	processor->stop_wifi=1;
			// }
			processor->record_send_file_state=0;
			printk("processor->record_send_file_state =0,resion 4\n");
			processor->record_send_file_way=0;
			processor->wifi_power_state=0;
			printk("wifi off\n");
			event_type_code_save('U','A');//关闭WIFI
			app_hr_timer_state(USER_HRTIMER_RE_START);
			sys_wake_unlock(FULL_WAKE_LOCK);
		}
		else if(processor->wifi_power_state==0){
			event_type_code_save('E','A');//关闭WIFI失败
		}
	}
	cnt++;
	if(cnt>=3){
		cnt=0;
	}else{
		processor->TL8711_Ver_state=1;
		ver_send();
	}
}
static void reset_mcu_state_work_cb(struct k_work *work){
	printk("record 202 send 00\n");
	os_sleep(550);
	SET_MCU_STATE(0,1);
	os_sleep(10);
	SET_MCU_STATE(0,0);
}

static void reset_202_record_work_cb(struct k_work *work){
	static int8_t cnt=0;
	t_media_processor *processor = get_processor_struct();
	printk("reset_202_record cnt :%d\n",cnt);
	printk("record_state:%d\n",processor->record_state);
	if(processor->record_state!=RECORD_IDLE){
		event_type_code_save(0XA0,0x45);//重发开始
		set_202_power_onoff(0);//202断电
		os_sleep(10);
		set_202_power_onoff(1);//202供电
		k_delayed_work_submit(&processor->user_dwork[RESET_MCU_STATE], K_MSEC(1050));
	}
	cnt++;
	if(cnt>=5){
		cnt=0;
	}else{
		printk("reset record 202\n");
		k_delayed_work_submit(&processor->user_dwork[RESET_202_RECORD], K_MSEC(2500));
	}
}
static void resume_system_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	if(processor->user_dwork_flag[RESUME_SYSTEM]==1){
		sys_wake_unlock(PARTIAL_WAKE_LOCK);
		processor->user_dwork_flag[RESUME_SYSTEM]=0;
	}
}
static void button_press_work_cb(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	if(processor->user_dwork_flag[BUTTON_PRESS]==1){
		led_set_clour(Blue,1);
		sys_wake_unlock(PARTIAL_WAKE_LOCK);
		processor->led_test=0;
		processor->user_dwork_flag[BUTTON_PRESS]=0;
	}
}
void user_dwork_init(void){
	t_media_processor *processor = get_processor_struct();
	k_delayed_work_init(&processor->user_dwork[LED_BINDING_RESERVE], led_binding_reserve_work_cb);
	k_delayed_work_init(&processor->user_dwork[LED_BINDING_SUCCEED], led_binding_succeed_work_cb);
	if(processor->user_ta202_1s_set_flag==0){
		k_delayed_work_init(&processor->user_dwork[TA202_1S_SET], ta202_1s_set_work_cb);
		processor->user_ta202_1s_set_flag=1;
	}
	k_delayed_work_init(&processor->user_dwork[TA202_ORDER_START], ta202_order_start_work_cb);
	if(processor->user_dwork_flag[KEY_MOTOR_TASK]==0){
		k_delayed_work_init(&processor->user_dwork[KEY_MOTOR_TASK], key_motor_task_work_cb);
		processor->user_dwork_flag[KEY_MOTOR_TASK]=1;
	}
	k_delayed_work_init(&processor->user_dwork[FACTORY_SET], factory_set_work_cb);
	k_delayed_work_init(&processor->user_dwork[STOP_TRANSMISSION], stop_transmission_work_cb);
	k_delayed_work_init(&processor->user_dwork[STOP_BTSLEEP], stop_btsleep_work_cb);
	k_delayed_work_init(&processor->user_dwork[WIFI_OTA_WARIT], wifi_ota_warit_work_cb);
	
	k_delayed_work_init(&processor->user_dwork[WIFI_202_VERSION_TIMEOUT1], wifi_202_version_timeout_work_cb1);
	k_delayed_work_init(&processor->user_dwork[WIFI_202_VERSION_TIMEOUT2], wifi_202_version_timeout_work_cb2);

	k_delayed_work_init(&processor->user_dwork[RESET_MCU_STATE], reset_mcu_state_work_cb);
	k_delayed_work_init(&processor->user_dwork[RESET_202_RECORD], reset_202_record_work_cb);
	k_delayed_work_init(&processor->user_dwork[RESUME_SYSTEM], resume_system_work_cb);
	k_delayed_work_init(&processor->user_dwork[BUTTON_PRESS], button_press_work_cb);
}
