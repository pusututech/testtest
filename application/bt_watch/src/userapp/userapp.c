 /*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file key tone
 */
#include <os_common_api.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <srv_manager.h>
#include "sys_manager.h"
#include <noise_cancel.h>
#include "app_defines.h"
#include "userapp.h"
#include "noise_cancel.h"
#include <drivers/rtc.h>
#include "stdio.h"
#include <bt_manager.h>
#include <alarm_manager.h>
#include <sys_event_type.h>
#include <sus.h>
#include <my_fs.h>
#include <drivers/nvram_config.h>
#include <hotplug_manager.h>
#include "sys_wakelock.h"
#include "user_app_led.h"
#include "app_buttons.h"
#include "userapp.h"
#include "kernel.h"
#include <device.h>
#include <drivers/gpio.h>
#include "drivers/power_supply.h"
#include <acts_bluetooth/services/bas.h>
#include "mcu_ta202.h"
#include <acts_bluetooth/bluetooth.h>
#include "wifi_con.h"
#include "soc_regs.h"
#include "mcu_ta202.h"
#include <drivers/rtc.h>
#include <drivers/uart.h>
#include "factory_mode.h"
#include "task_wdt_manager.h"
#include <ui_manager.h>
// #include <app_ui.h>
#include <view_manager.h>
#include "userapp_view.h"
#ifdef CONFIG_USER_AES_256_GCM
#include "aes_256_gcm.h"
#endif
static K_MUTEX_DEFINE(send_file_ble_mag);
uint8_t uart_send=0;
extern char record_file[124+13];
extern bool bat_power_flag;
extern uint32_t get_battery_percent(void);
// extern struct k_delayed_work wio_work;
extern const struct device * wio_dev;
extern int card_reader_mode_check(void);
extern void show_reg(u8_t *data, u16_t length);
uint8_t check_rtc_time_file(void)
{
	memset(record_file, 0, sizeof(record_file));
#ifdef CONFIG_RTC_ACTS
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	struct rtc_time time={0};
	t_media_processor *processor = get_processor_struct();
	static uint8_t flag=0;
	if (!rtc)
		return -ENODEV;
	int ret = rtc_get_time(rtc, &time);
	time.tm_year += 1900;
	time.tm_mon += 1;
	if (ret) {
		SYS_LOG_ERR("get time error ret=%d\n", ret);
		return -1;
	}
	ret=check_my_file_null(processor->record_file_toil);
	if(ret<0){
		return -1;
	}
	if(processor->factory_mode=='1'){
		sprintf(record_file,"/factory_test_%d.asr",flag);
		sprintf(processor->record_sign_file,"/SD:/record/factory_test_%d.txt",flag);
		flag++;
	}
	else {
		sprintf(record_file,"/%04d%02d%02d_%02d%02d%02d.asr",
		time.tm_year,time.tm_mon,time.tm_mday,
		time.tm_hour,time.tm_min,time.tm_sec);
		sprintf(processor->record_sign_file,"/SD:/record/%04d%02d%02d_%02d%02d%02d.txt",
			time.tm_year,time.tm_mon,time.tm_mday,
			time.tm_hour,time.tm_min,time.tm_sec);
	}
#else
	sprintf(record_file,"/record.asr");
#endif
	return 1;
}
int ble_set_time(struct rtc_time *tm)
{
#ifdef CONFIG_RTC_ACTS
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	if (!rtc) {
		SYS_LOG_ERR("no set time device\n");
		return -1;
	}
	tm->tm_year -= 1900;
	tm->tm_mon -= 1;
	int ret = rtc_set_time(rtc, tm);

	if (ret) {
		SYS_LOG_ERR("set time error ret=%d\n", ret);
		return -1;
	}
	return ret;
#endif
}
void nc_start(void)
{
	struct app_msg msg = {0};
	if(check_rtc_time_file()<0){
		printk("file create fail \n");
		return;
	}
	msg.type= MSG_USERAPP_EVENT;
	msg.cmd = NC_START;
	msg.ptr = record_file;
	send_async_msg(APP_ID_USERAPP, &msg);
}

void nc_stop(void)
{
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_EVENT;
	msg.cmd = NC_STOP;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void nc_resume(void)
{
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_EVENT;
	msg.cmd = NC_RESUME;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void nc_pause(void)
{
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_EVENT;
	msg.cmd = NC_PAUSE;
	send_async_msg(APP_ID_USERAPP, &msg);
}
/*
 * LED状态同步函数 - LED灯效更新触发器
 *
 * 功能说明:
 * - 这是更新LED状态的统一入口函数
 * - 通过消息机制触发LED重新评估当前状态
 * - 确保LED显示与设备实际状态同步
 *
 * 工作流程:
 * 1. 构造LED设置消息
 * 2. 发送到用户应用主循环
 * 3. 触发LED事件处理器的重新计算
 * 4. 更新LED显示状态
 *
 * 调用时机:
 * - 电源状态变化时
 * - 录音状态变化时
 * - 蓝牙绑定状态变化时
 * - 系统事件发生时
 *
 * 设计意义:
 * 采用异步消息机制，避免在中断或其他上下文中直接操作LED，
 * 确保线程安全和状态一致性
 */
void send_led_tc(void)
{
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_LED_SET;  // LED设置消息类型
	msg.cmd=0;  // 默认事件类型
	send_async_msg(APP_ID_USERAPP, &msg);  // 异步发送到用户应用
}
/*
 * AI按键触发LED状态函数 - 智能按键LED事件分发器
 *
 * @param event: 要触发的LED事件类型(user_led_event枚举)
 *
 * 功能说明:
 * - 专门处理AI按键相关的LED状态变化
 * - 支持特定LED事件的触发和时序控制
 * - 用于处理录音开始/停止等特殊LED行为
 *
 * 与send_led_tc的区别:
 * - send_led_tc: 通用LED同步，cmd=0
 * - send_ai_key_led_tc: 特定事件触发，cmd=具体事件类型
 *
 * 典型使用场景:
 * - 录音停止时的灯光反馈
 * - AI按键事件的状态指示
 * - 特殊操作的LED响应
 *
 * 设计意义:
 * 分离通用LED控制与事件驱动LED控制，提高代码可维护性
 */
void send_ai_key_led_tc(uint8_t event)
{
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_LED_SET;  // LED设置消息类型
	msg.cmd=event;  // 特定LED事件类型
	send_async_msg(APP_ID_USERAPP, &msg);  // 异步发送到用户应用
}
void nc_get_vad(void)
{
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_EVENT;
	msg.cmd = NC_GET_VAD;
	send_async_msg(APP_ID_USERAPP, &msg);
}

void ai_key_send(int key_value){
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_BLE_EVENT;
	msg.cmd = KEY_AI_MIC;
	msg.value=key_value;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void wio_key_send(int key_value){
	struct app_msg msg = {0};
	msg.type= MSG_USEPAPP_WIO_EVENT;
	msg.value=key_value;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void card_read_cheak_send(struct app_msg *msg){
	send_async_msg(APP_ID_USERAPP, msg);
}
void record_state_send(void){
	struct app_msg msg = {0};
	t_media_processor *processor = get_processor_struct();
	msg.type= MSG_USERAPP_BLE_EVENT;
	msg.cmd = SEND_RECORD_STATE;
	msg.value=processor->record_state;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void dip_state_send(int in){
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_BLE_EVENT;
	msg.cmd = SEND_DIP_KEY;
	msg.value=in;
	send_async_msg(APP_ID_USERAPP, &msg);
}

void ota_state_send(uint8_t state){
	struct app_msg msg = {0};
	msg.type= START_TA202_OTA_TASK_EVENT;
	msg.cmd = state;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void wifi_ver_send(void *ptr){
	struct app_msg msg = {0};
	msg.type= MSG_DEV_VERSION_GET;
	msg.cmd = 203;
	msg.ptr=ptr;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void ver_send(void){
	struct app_msg msg = {0};
	msg.type= MSG_DEV_VERSION_GET;
	msg.cmd = 201;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void app_ota_send(void){
	struct app_msg msg = {0};
	msg.type= MSG_3085S4_OTA_EVENT;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void user_no_power_send(void){
	struct app_msg msg = {0};
	msg.type= MSG_POWER_OFF;
	send_async_msg("main", &msg);
}

void send_main_reset_card(void){
	struct app_msg msg={0};
	msg.type= MSG_HOTPLUG_EVENT;
	msg.cmd = HOTPLUG_USB_DEVICE;
	msg.value=HOTPLUG_OUT;
	printk("send_main_reset_card\n");
	send_async_msg("main", &msg);
}

void reset_charge(void){
	struct app_msg msg={0};
	msg.type= MSG_RESET_CHARGE;
	send_async_msg(APP_ID_USERAPP, &msg);
}
void send_charge_ntc_state(uint8_t state){
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_CHARGE_NTC_STATE;
	msg.cmd = state;
	send_async_msg(APP_ID_USERAPP, &msg);
}
static bool goto_power_off_pro(void)
{
	t_media_processor *processor = get_processor_struct();
	if(processor->record_state!=RECORD_IDLE){
		noise_cancel_stop();
		}
	memset(processor,0,sizeof(t_media_processor));
	return false;
}
static void userapp_key_event_pro(struct app_msg *msg)
{
	t_media_processor *processor = get_processor_struct();
	printk("svcc:%x\n",sys_read32(SYSTEM_SET_SVCC));
	switch ((msg->value)&(KEY_TYPE_ALL)) {
	case KEY_TYPE_SHORT_DOWN:
		// user_app_led_event_pro(key_down);
		sys_wake_lock(PARTIAL_WAKE_LOCK);
		printk("key  short down\n");
		break;
	case KEY_TYPE_SHORT_UP:
		recv_is_ok(FCT_EVENT_DIPKEY,FCT_EVENT_DIPKEY,1);
		printk("key  short up\n");
		// userapp_view_send_event(USERAPP_EVENT_KEY_RELEASE);
		if(processor->record_state==RECORD_ING){//手动签名
			processor->record_sign_tpye=1;
			k_sem_give(&processor->user_sem[RECORD_SIGN_FILE_SEM]);
		}
		else{
			if(processor->ble_mac_ctl[0]==1){
				if(processor->batt_level<=10){
					send_ai_key_led_tc(app_binding_success_power_low);
				}else{
					send_ai_key_led_tc(app_binding_success_power_high);
				}
			}
			else{
				if(processor->batt_level<=10){
					send_ai_key_led_tc(app_binding_low);
				}else{
					send_ai_key_led_tc(app_binding_wait);
				}
			}
			app_hr_timer_state(USER_HRTIMER_RE_START);
		}
		sys_wake_unlock(PARTIAL_WAKE_LOCK);
		break;
	case KEY_TYPE_LONG_UP:
	case KEY_TYPE_LONG6S_UP:
		// sys_wake_lock(PARTIAL_WAKE_LOCK);
		recv_is_ok(FCT_EVENT_DIPKEY,FCT_EVENT_DIPKEY,1);
		printk("key  long up\n");
		if(processor->user_dwork_flag[TA202_1S_SET]==0){
			if(processor->record_state==RECORD_IDLE&&processor->key_temp==0)
			{
				if(processor->ble_mac_ctl[0]!=0){
					key_motor_task_stop();
					ai_key_send(5);
				}else {
					printk("dev no bound trigger key press recording is filtered out.\n");
					event_type_code_save(0xA0,0x4A);
				}

			}
			sys_wake_unlock(PARTIAL_WAKE_LOCK);
		}
		else{//时间还没到
			k_delayed_work_cancel(&processor->user_dwork[TA202_1S_SET]);
			printk("1\n\n\n\n");
			if(processor->record_state==RECORD_ING){//手动签名
				processor->record_sign_tpye=1;
				k_sem_give(&processor->user_sem[RECORD_SIGN_FILE_SEM]);
			}
			else{
				if(processor->record_state==RECORD_IDLE)
				{
					// if(!k_delayed_work_cancel(&processor->delay_202_record_set)){//任务还没开启就关闭了
					// 	sys_wake_unlock(FULL_WAKE_LOCK);
					// }
					if(processor->record_mode_falg!=0x11){
						set_202_power_onoff(0);//202断电
					}
				}
				if(processor->ble_mac_ctl[0]==1){
					if(processor->batt_level<=10){
						send_ai_key_led_tc(app_binding_success_power_low);
					}else{
						send_ai_key_led_tc(app_binding_success_power_high);
					}
				}
				else{
					if(processor->batt_level<=10){
						send_ai_key_led_tc(app_binding_low);
					}else{
						send_ai_key_led_tc(app_binding_wait);
					}
				}
				app_hr_timer_state(USER_HRTIMER_RE_START);
			}
			sys_wake_unlock(PARTIAL_WAKE_LOCK);
		}
	break;
	case KEY_TYPE_HOLD_UP:
		recv_is_ok(FCT_EVENT_DIPKEY,FCT_EVENT_DIPKEY,1);
		sys_wake_unlock(PARTIAL_WAKE_LOCK);
	break;
	case KEY_TYPE_LONG_DOWN:
		printk("key  long down\n");
		//录音启停都要有这个1s判断
		if(processor->record_state==RECORD_IDLE)
		{
			if(processor->record_mode_falg!=0x11){
				set_202_power_onoff(1);//202供电
			}
			// processor->delay_202_record_set_flag=RECORD_START_S;
			// sys_wake_lock(FULL_WAKE_LOCK);
			// k_delayed_work_submit(&processor->delay_202_record_set, K_MSEC(TA202_START_TIME));
		}
		processor->user_dwork_flag[TA202_1S_SET]=1;
		k_delayed_work_submit(&processor->user_dwork[TA202_1S_SET], K_MSEC(TA202_1S_TIME));
		break;
	}
}
static uint8_t sus_send_data[SUS_DATA_LEN];//最大为24*255+2
static uint8_t send_data[50];
static void record_cmd_proc(struct app_msg *msg)
{
	t_media_processor *processor = get_processor_struct();
	int ret;
	switch (msg->cmd) {
	case MSG_USERAPP_KEY_EVENT:
		userapp_key_event_pro(msg);
		break;

	case NC_START:
		if(processor->record_state==RECORD_IDLE)
		{
			SYS_LOG_INF("record start\nfile:%s\n",record_file);
			// userapp_view_send_event(USERAPP_EVENT_RECORD_START);
//			noise_cancel_start(record_file);
			event_type_code_save('U','3'); // 用户操作: 录音开始
			ret=noise_cancel_start(msg->ptr);
			if(ret==1){
				processor->record_state=RECORD_ING;
				// 录音开始时触发震动反馈
				key_motor_task_start(1);
				// if(processor->record_mode_falg==0x11){
				led_set_clour(2,1);
				send_led_tc();
				// }
				// user_rtc_set_alam(false);
				app_hr_timer_state(USER_HRTIMER_STOP);
				send_data[0]=1;
				send_data[1]=1;
				send_data[2]=processor->record_state;
				event_type_code_save(0xA0,0x01);
				if(processor->record_mode_falg!=0x10){
					memcpy(&send_data[3],&record_file[1],strlen(record_file)-1);
					sus_notify(send_data,3+strlen(record_file)-1);
				}else{
					sus_notify(send_data,3);
				}
			}
			else  {
				if(processor->ta202_record_spi_state==1){
					if(!k_delayed_work_cancel(&processor->delay_202_record_set)){
						sys_wake_unlock(FULL_WAKE_LOCK);
					}
				}
				send_data[1]=0;
				set_202_power_onoff(0);//202供电
				check_and_delete_file(record_file);
				event_type_code_save('E','3'); // 错误事件: 录音开始失败
				send_data[0]=1;
				send_data[1]=0;
				send_data[2]=processor->record_state;
				sus_notify(send_data,3);
				send_aging_fail();
			}
			// if(processor->record_mode_falg==0x11){
			// }
		}
		break;
	case NC_PAUSE:
		if(processor->record_state==RECORD_ING)
		{
			SYS_LOG_INF("record pause\n");
			ret=noise_cancel_pause();
			if(ret==1){
				send_data[2]=1;
				processor->record_state=RECORD_PAUSE;
				event_type_code_save('U','5'); // 用户操作: 录音暂停
				send_led_tc();
			}
			else {
				send_data[2]=0;
				
			}
			send_data[0]=2;
			send_data[1]=RECORD_PAUSE;
			sus_notify(send_data,3);
		}
		break;
		
	case NC_RESUME:
		if(processor->record_state==RECORD_PAUSE)
		{
			SYS_LOG_INF("record resume\n");
			ret=noise_cancel_resume();
			if(ret==1){
				send_data[2]=1;
				processor->record_state=RECORD_ING;
				send_led_tc();
				event_type_code_save('U','6'); // 用户操作: 录音恢复
			}
			else {
				send_data[2]=0;
			}
			send_data[0]=2;
			send_data[1]=RECORD_ING;
			sus_notify(send_data,3);
		}
		break;

	case NC_STOP:
		if(processor->record_state!=RECORD_IDLE&&processor->record_state!=RECORD_PRO_IDLE)
		{
			SYS_LOG_INF("record stop\n");
			ret=noise_cancel_stop();
		if(ret==1){//后面不发送
			// 录音结束时触发震动反馈
			key_motor_task_start(0);
			// userapp_view_send_event(USERAPP_EVENT_RECORD_STOP);
			// send_data[0]=2;
			// send_data[1]=RECORD_IDLE;
			// send_data[2]=1;
			// send_led_tc();
			processor->charge_state=get_state_power();
				if(processor->charge_state==BAT_CHG_EVENT_DC5V_IN){
					send_ai_key_led_tc(record_stop_power_in);
				}
				else{send_ai_key_led_tc(record_stop_no_power_in);} 
				// user_rtc_set_alam(true);
				set_202_power_onoff(0);
				// processor->uploader_state=0;
				app_hr_timer_state(USER_HRTIMER_RE_START);
				if(processor->MCU_202_Ver_state==3){
					processor->MCU_202_Ver_state=1;
					ver_send();
				}
				event_type_code_save('U','4'); // 用户操作: 录音结束
			}
			else { 
				send_data[0]=2;
				send_data[1]=RECORD_IDLE;
				send_data[2]=0;
				processor->charge_state=get_state_power();
				if(processor->charge_state==BAT_CHG_EVENT_DC5V_IN){
					send_ai_key_led_tc(record_stop_power_in);
				}
				else{send_ai_key_led_tc(record_stop_no_power_in);} 
				sus_notify(send_data,3);
				event_type_code_save('E','4'); // 错误事件: 录音结束失败
				send_aging_fail();
			}
		}
		break;
	case NC_GET_VAD:
		noise_cancel_get_vad();
		break;

	default:
		SYS_LOG_INF("Unknown massage");
		break;
	}
	if (msg->callback)
		msg->callback(msg, 0, NULL);
}

/*
 * ==============================================================================
 * 蓝牙命令处理函数 - 录音卡设备端控制接口核心
 * ==============================================================================
 *
 * 功能描述:
 * - 这是录音卡项目最重要的蓝牙控制接口函数
 * - 负责接收和处理来自移动App的所有控制命令
 * - 管理录音、文件操作、设备配置等全部功能
 *
 * 在设备架构中的角色:
 * App(Android/iOS) -> BLE传输 -> ble_cmd_proc -> 设备控制
 *                                    ↑
 *                         设备端蓝牙控制核心
 *
 * 命令处理流程:
 * 1. 获取消息参数和接收到的命令数据
 * 2. 申请系统唤醒锁，防止处理期间设备休眠
 * 3. 根据命令类型分发到对应的处理逻辑
 * 4. 执行相应操作，发送响应到App
 * 5. 释放唤醒锁
 *
 * 支持的命令类型(sus_cmd_type枚举):
 * - 录音控制命令: SEND_RECORD_STATE, START_RECORD, STOP_RECORD
 * - 文件管理命令: UPLOAD_LIST, UPLOAD_FILE_INDEX, DELETE_FILE等
 * - 设备配置命令: SET_RECORD_GAIN, TIME_SYNC, GET_SW等
 * - WiFi控制命令: WIFI_SSID, WIFI_PASSWORD, WIFI_ON_OFF等
 * - 系统控制命令: SW_REBOOT, CLEAR_DEV, DEV_OTA等
 */
static void ble_cmd_proc(struct app_msg *msg){
	 t_media_processor *processor = get_processor_struct();
	 int ret,num_send_file_num=0;
	 uint8_t *sus_rev_data=(char*)msg->ptr;
	 sus_send_data[0]=msg->cmd;
	 uint16_t len=msg->sender;
	 struct app_msg msgs={0};
	struct rtc_time time={0};
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	u32_t time_s,send_times;
	uint8_t log_write_send[3];
//	 k_delayed_work_submit(&processor->ble_wake_lock_work, K_SECONDS(BLE_WAKE_LOCK_TIME));
	 sys_wake_lock(FULL_WAKE_LOCK);
	 switch(msg->cmd)
	 {
		case SEND_RECORD_STATE:
			sus_send_data[1]=msg->value;
			if(sus_send_data[1]==1||sus_send_data[1]==2){
				send_times=get_record_time(3);
				sus_send_data[2]=(uint8_t)((send_times)>>8);
				sus_send_data[3]=(uint8_t)((send_times));
				event_type_code_save(0xA0,0X04); // 系统操作: 录音文件查询开始
				memcpy(&sus_send_data[4],&record_file[1],strlen(record_file)-1);
				sus_notify(sus_send_data,4+strlen(record_file)-1);
			}
			else if(sus_send_data[1]==0){ 
				event_type_code_save(0xA0,0X05); // 系统操作: 录音文件查询成功
				sus_notify(sus_send_data,2);
			}
			processor->ble_subscribe_flag=1;
			if(processor->batt_level<=10){
				send_ai_key_led_tc(app_binding_success_power_low);
			}else{
				send_ai_key_led_tc(app_binding_success_power_high);
			}
			dip_state_send(processor->dip_key_state);
		break;
		case START_RECORD:
		 	if(processor->record_state==RECORD_IDLE&&len==3){
				printk("record start\n");
				printk("%x,%x",sus_rev_data[0],sus_rev_data[1]);
				processor->max_record_time=(((sus_rev_data[0]<<8)&0xFF00)|((sus_rev_data[1])&0XFF));
				processor->max_record_time=RECORD_MAX_TIME;//300;//18000;//18000;
				if(processor->record_mode_falg==0x01||processor->record_mode_falg==0x10){//AAC206录音
					set_202_power_onoff(1);//202供电
					event_type_code_save(0xA0,0X06); // 系统操作: 录音文件查询失败
					sys_wake_lock(FULL_WAKE_LOCK);
					k_delayed_work_submit(&processor->user_dwork[TA202_ORDER_START], K_MSEC(APP_TA202_1S_TIME));
				}
				else if(processor->record_mode_falg==0x11){//3085
					nc_start();
				}
		 	}
			else{ 
				sus_send_data[1]=0;
				sus_send_data[2]=processor->record_state;//不在空闲，告知录音状态是否有效
				event_type_code_save(0xA0,0X07); // 系统操作: 录音文件传输开始
				sus_notify(sus_send_data,3);
			}
			break;
			 
		 case STOP_RECORD:
		 	switch(sus_rev_data[0]){
				case RECORD_IDLE:
					if((processor->record_state==RECORD_ING||
						processor->record_state==RECORD_PAUSE)&&len==2){
						nc_stop();
					}
					else{ 
						sus_send_data[2]=0;
						sus_send_data[1]=RECORD_IDLE;
						sus_notify(sus_send_data,3);
					}
				break;
				case RECORD_ING:
					if(processor->record_state==RECORD_PAUSE&&len==2){
						nc_resume();
					}
					else{ 
						sus_send_data[2]=0;
						sus_send_data[1]=RECORD_ING;
						sus_notify(sus_send_data,3);
					}
				break;
				case RECORD_PAUSE:
					if(processor->record_state==RECORD_ING&&len==2){
						nc_pause();
					}
					else{ 
						sus_send_data[2]=0;
						sus_send_data[1]=RECORD_PAUSE;
						sus_notify(sus_send_data,3);
					}
				break;
		 	}
			break;

		case UPLOAD_LIST:
			if(!processor->usb_card_plugin){
				printk("len:%d\n\n\n",len);
				if(len==1){
					while(1){
						check_record_file_();
						printk("send1:%d\n\n",processor->num_file);
						ret=send_file_data(processor->record_file_toil,processor->num_file,(uint8_t*)&sus_send_data[1])+2;
						sus_notify(sus_send_data,ret);
						num_send_file_num+=sus_send_data[1];
						printk("send2:%d,%d\n\n",num_send_file_num,sus_send_data[1]);
					#ifdef CONFIG_DJ_CUSTOMER
						if(sus_send_data[1]<0x0a){
							break;
						}
						else if(sus_send_data[1]==0x0a&&processor->num_file==num_send_file_num){
							break;
						}
					#else
						if(sus_send_data[1]<0x0d){
							break;
						}
						else if(sus_send_data[1]==0x0d&&processor->num_file==num_send_file_num){
							break;
						}
					#endif
					}
					event_type_code_save(0xA0,0X08); // 系统操作: 录音文件传输结束
					event_type_code_save(0xE3,processor->num_file);
				}
				else if(len==2&&sus_rev_data[0]<processor->num_file&&sus_rev_data[0]>=0){
					printk("send2\n\n");
			// 发送单个文件的详细信息（通过BLE传输）
			ret=send_one_file_data(processor->record_file_toil,sus_rev_data[0],(uint8_t*)&sus_send_data[1]);
			
			// 将文件信息通过BLE发送到APP
			sus_notify(sus_send_data,ret+1);  // BLE传输到手机端
			
			event_type_code_save(0xA0,0X09); // 系统操作: 录音文件删除开始
				}
				else{
					printk("send3\n\n");
					sus_send_data[1]=0;
					sus_notify(sus_send_data,2);
					event_type_code_save(0xA0,0X0A); // 系统操作: 录音文件删除成功
				}
			}
			else{
				sus_send_data[1]=0;
				sus_notify(sus_send_data,2);
				event_type_code_save(0xA0,0X0A); // 系统操作: 录音文件删除成功
			}
			break;
			
		case UPLOAD_FILE_INDEX://上传文件
			if(len>6&&!processor->usb_card_plugin){
				ret=open_file_send_from_name(sus_rev_data+1,sus_rev_data[0]);
				if(ret){
					sus_send_data[1]=1;
					sys_wake_lock(FULL_WAKE_LOCK);
					extern void set_submit(void);
					set_submit();
					event_type_code_save('U','7'); // 用户操作: 文件上传
				}
				else{
					sus_send_data[1]=0;
					event_type_code_save('E','7'); // 错误事件: 文件上传请求失败
				}
				printk("UPLOAD_FILE_INDEX 3\n\n");
				sus_notify(sus_send_data,2);
			}
			else{
				sus_send_data[1]=0x00;
				sus_notify(sus_send_data,2);
				event_type_code_save(0xA0,0X0B);
			}
			break;
		case DELETE_FILE:
			if(len>6&&!processor->usb_card_plugin)
			{
				ret=delete_file_from_name(processor->record_file_toil,sus_rev_data+1,sus_rev_data[0]);
				if(ret>=0){
 					sus_send_data[1]=0x01;
					event_type_code_save(0xA0,0X0C);//文件删除
				}
				else{
					sus_send_data[1]=0x00;
					event_type_code_save(0xA0,0X0D);//文件删除失败	
					event_type_code_save(0xE0,ret);//错误码
				}
				sus_notify(sus_send_data,2);
			}
			else{
				sus_send_data[1]=0x00;
				sus_notify(sus_send_data,2);
			}
			break;
			 
		case MODIFY_FILE_NAME:
			if(!processor->usb_card_plugin){
				ret=modify_file_name(processor->record_file_toil,sus_rev_data[0],sus_rev_data+1);
				if(ret>=0) sus_send_data[1]=0x01;
				else sus_send_data[1]=0x00;
				sus_notify(sus_send_data,2);
			}
			else{
				sus_send_data[1]=0;
				sus_notify(sus_send_data,2);
			}
			break;
			
		case RECORD_SEND:
			if(len ==2){
				if(processor->record_state!=RECORD_IDLE){
					processor->pro_record_send_state=sus_rev_data[0];
					ret=nvram_config_set("record_send_state",&processor->pro_record_send_state,1);
					if(ret<0){sus_send_data[2]=0;}
					else{sus_send_data[2]=1;}
					sus_send_data[1]=processor->pro_record_send_state;
					processor->send_change_is_record_falg=1;
				}
				else{
					processor->record_send_state=sus_rev_data[0];
					ret=nvram_config_set("record_send_state",&processor->record_send_state,1);
					if(ret<0){sus_send_data[2]=0;}
					else{sus_send_data[2]=1;}
					sus_send_data[1]=processor->record_send_state;
					processor->send_change_is_record_falg=2;
				}
				sus_notify(sus_send_data,3);
			}
			break;

		case KEY_AI_MIC:
			processor->ai_key_state=msg->value;
			// if(processor->ai_key_state){
			// 	if(processor->record_state==RECORD_IDLE){
			// 		nc_start();
			// 	}
			// 	else if(processor->record_state!=RECORD_IDLE&&processor->record_state!=	RECORD_PRO_IDLE){
			// 		nc_stop();
		 	// 	}
			// }
			// 原本的AI——key逻辑修改了
			// printk("processor->record_state = %d\n", processor->record_state);
			// printk("processor->last_record_state = %d\n", processor->last_record_state);
			// if(processor->ai_key_state==1){//长按按下
			// 	processor->last_record_state=processor->record_state;
			// 	if(processor->last_record_state==RECORD_IDLE){
			// 		nc_start();
			// 	}
			// 	else if(processor->last_record_state==RECORD_PAUSE||processor->last_record_state==RECORD_ING){
			// 		nc_stop();
			// 		processor->ai_key_stop_pro_reocrd_state=1;
		 	// 	}
			// 	else if(processor->last_record_state==RECORD_PRO_IDLE){
			// 		// processor->ai_key_stop_pro_reocrd_state=1;
			// 	}
			// 	sus_send_data[1]=msg->value;
			// 	sus_notify(sus_send_data,2);
			// }
			// else if(processor->ai_key_state==0){//长按释放
			// 	nc_stop();
			// 	processor->ai_key_stop_pro_reocrd_state=2;
			// 	sus_send_data[1]=msg->value;
			// 	sus_notify(sus_send_data,2);
			// }
			// else if(processor->ai_key_state==2){//短按释放
			// 	if(processor->record_state==RECORD_IDLE){
			// 		nc_start();
			// 	}
			// 	else if(processor->record_state!=RECORD_IDLE&&processor->record_state!=	RECORD_PRO_IDLE){
			// 		nc_stop();
		 	// 	}
			// }
			//再次修改
			if(processor->ai_key_state==3){//长按按下
				// if(processor->record_state==RECORD_IDLE){
				// 	nc_start();
				// }
				// else if(processor->record_state!=RECORD_IDLE&&processor->record_state!=	RECORD_PRO_IDLE){
				// 	nc_stop();
		 		// }
			}
			else if(processor->ai_key_state==4){//长按释放
			}
			else if(processor->ai_key_state==5){//短按按下
				if(processor->record_state==RECORD_IDLE){
					processor->max_record_time=RECORD_MAX_TIME;//300;//18000;//5小时
					nc_start();
				}
				// send_ai_key_led_tc(app_binding_success_power_high);
			}
			else if(processor->ai_key_state==6){//短按释放
				if(processor->record_state!=RECORD_IDLE&&processor->record_state!=	RECORD_PRO_IDLE){
					nc_stop();
		 		}
			}
			// else if(processor->ai_key_state==0){
			// }
			// else if(processor->ai_key_state==2){//短按释放
			// }
			break;

		case SW_REBOOT:
				sus_send_data[1]=1;
				event_type_code_save(0xA0,0X0E);//重启
				sus_notify(sus_send_data,2);
				ret=log_write_surplus_data();
				printk("SW_REBOOT write surplus log data ret %d\n",ret);
				os_sleep(50);
				sys_pm_reboot(0xf0);
			break;
		case SEND_FILE_WAY:
		if(len==2&&sus_rev_data[0]==1){  // WiFi文件传输命令处理 - APP请求文件传输
			// 检查WiFi状态三重条件：WiFi未连接但电源已开启，并且正在进行文件传输
				if(processor->wifi_wifo_state==0&& processor->wifi_power_state==1&&processor->record_send_file_state==1){//打开wifi并且初始化成功过，并且正在传输
					processor->record_send_file_way=1;  // 设置传输方式为WiFi传输
					
					// 获取当前文件读取位置，用于断点续传
					processor->fs_send_file_tell_size=fs_tell(&processor->fs_send_file);
					
					/* 
					 * 调用WiFi文件传输核心函数
					 * 参数说明:
					 * &processor->fs_send_file: 要传输的音频文件句柄
					 * processor->fs_send_file_size: 文件总大小
					 * processor->fs_send_file_tell_size: 当前读取位置(支持断点续传)
					 * 
					 * 在音频流水线中的位置:
					 * 录音完成 -> Opus编码 -> 文件存储 -> WiFi传输 -> 云端/APP
					 */
					wifi_transfer_file(&processor->fs_send_file,processor->fs_send_file_size,processor->fs_send_file_tell_size);
					
					sus_send_data[1]=1;  // 传输状态: 开始传输
					sus_send_data[2]=1;  // 传输结果: 成功启动
					event_type_code_save(0xA0,0X0F);  // 记录事件: WiFi文件传输启动
					sus_notify(sus_send_data,3);   // 通知APP传输已启动
				}
				else{
					sus_send_data[1]=1;
					sus_send_data[2]=0;
					event_type_code_save(0xA0,0X10);
					sus_notify(sus_send_data,3);
				}
			}
			else{
				processor->record_send_file_way=0;
				sus_send_data[1]=0;
				sus_send_data[2]=1;
				event_type_code_save(0xA0,0X11);
				sus_notify(sus_send_data,3);
			}
			break;
		case BONGDING_DEV:

			if(len==2){
				processor->ble_mac_ctl[0]=sus_rev_data[0];
				ret=nvram_config_set("ble_mac_ctl",&processor->ble_mac_ctl,7);
				if(sus_rev_data[0]==1){
					if(processor->batt_level<=10){
						send_ai_key_led_tc(app_binding_success_power_low);
					}else{
						send_ai_key_led_tc(app_binding_success_power_high);
					}
					processor->record_mode_falg=0x01;
					sus_send_data[1]=sus_rev_data[0];
					sus_send_data[2]=0x01;//绑定成功通过蓝牙发送0x01
					event_type_code_save('U','E'); // 用户操作: 绑定成功
					sus_notify(sus_send_data,3);
				}
				else if(sus_rev_data[0]==0){
					if(processor->batt_level<=10){
						send_ai_key_led_tc(app_binding_low);
					}else{
						send_ai_key_led_tc(app_binding_wait);
					}
					sus_send_data[1]=sus_rev_data[0];
					sus_send_data[2]=0x01;//解绑成功通过蓝牙发送0x00
					event_type_code_save('U','F'); // 用户操作: 解绑成功
					sus_notify(sus_send_data,3);
				}
			}
			// if(len==8){
			// 	if(sus_rev_data[0]==0&&processor->ble_mac_ctl[0]==1){
			// 		if(strncmp(&processor->ble_mac_ctl[1], &sus_rev_data[1],6)==0){					//已绑定，解绑
			// 			memset(&processor->ble_mac_ctl,0,7);
			// 			ret=nvram_config_set("ble_mac_ctl",&processor->ble_mac_ctl,7);
			// 			if(ret<0){sus_send_data[2]=0;}
			// 			else{sus_send_data[2]=1;}
			// 			send_ai_key_led_tc(app_binding_wait);
			// 		}
			// 		else sus_send_data[2]=0;
			// 	}
			// 	else if(sus_rev_data[0]==1&&processor->ble_mac_ctl[0]==0){							//未绑定绑定，长连接
			// 		// ble_conected_hr_timer_stop();
			// 		strncpy(processor->ble_mac_ctl, sus_rev_data,7);
			// 		ret=nvram_config_set("ble_mac_ctl",&processor->ble_mac_ctl,7);
			// 		if(ret<0){
			// 			sus_send_data[2]=0;
			// 		} 
			// 		else{
			// 			sus_send_data[2]=1;
			// 			processor->MCU_202_Ver_state=1;
			// 			processor->TL8711_Ver_state=1;
			// 			ver_send();
			// 		} 
			// 		processor->batt_level = bt_bas_get_battery_level();
			// 		if(processor->batt_level<=10){
			// 			send_ai_key_led_tc(app_binding_success_power_low);
			// 		}else{
			// 			send_ai_key_led_tc(app_binding_success_power_high);
			// 		}
			// 	}
			// 	else if(sus_rev_data[0]==2&&processor->ble_mac_ctl[0]==1){							//已绑定，长连接
			// 		if(strncmp(&processor->ble_mac_ctl[1], &sus_rev_data[1],6)==0){
			// 			// ble_conected_hr_timer_stop();
			// 			sus_send_data[2]=1;
			// 			processor->batt_level = bt_bas_get_battery_level();
			// 			if(processor->batt_level<=10){
			// 				send_ai_key_led_tc(app_binding_success_power_low);
			// 			}else{
			// 				send_ai_key_led_tc(app_binding_success_power_high);
			// 			}
			// 		}
			// 		else sus_send_data[2]=0;
			// 	}
			// 	else sus_send_data[2]=0;
			// }
			// else{
			// 	sus_send_data[2]=0;
			// }
			// sus_send_data[1]=sus_rev_data[0];
			// sus_notify(sus_send_data,3);
			// // if(sus_send_data[2]==0||(processor->ble_mac_ctl[0]==0&&sus_send_data[2]==1)){
			// // 	bt_manager_ble_disconnect();
			// // 	processor->ble_conected=0;
			// // }
			break;
		case SET_DEV_MODE:
			if(len==2){
				if(processor->record_state!=RECORD_IDLE){
					processor->pro_record_mode_falg=sus_rev_data[0];
					// ret=nvram_config_set("record_mode_falg",&processor->pro_record_mode_falg,1);
					// if(ret<0){sus_send_data[2]=0;}
					// else{
						sus_send_data[2]=1;
					// }
					sus_send_data[1]=processor->pro_record_mode_falg;
					processor->record_mode_falg_is_change=1;
				}
				else{
					processor->record_mode_falg=sus_rev_data[0];
					// ret=nvram_config_set("record_mode_falg",&processor->record_mode_falg,1);
					// if(ret<0){sus_send_data[2]=0;}
					// else{
						sus_send_data[2]=1;
					// }
					sus_send_data[1]=processor->record_mode_falg;
					processor->record_mode_falg_is_change=2;
				}
				sus_notify(sus_send_data,3);
			}
			break;
		case GET_DEV_MODE:
			if(len==1){
				sus_send_data[1]=1;
				sus_send_data[2]=processor->record_mode_falg;
				sus_notify(sus_send_data,3);
			}
			else{
				sus_send_data[1]=0;
				sus_notify(sus_send_data,2);
			} 
			break;
		case SET_RECORD_GAIN:
			if(len==1){
				ret=nvram_config_get("record_gain",&processor->record_gain[0],2);
				sus_send_data[0]=SET_RECORD_GAIN;
				sus_send_data[1]=processor->record_gain[0];
				sus_send_data[2]=processor->record_gain[1];
				printk("get record_gain %d %d\n",processor->record_gain[0],processor->record_gain[1]);
				sus_notify(sus_send_data,3);
			}
			else if(len==3){//&&sus_rev_data[0]<=0x0f&&sus_rev_data[1]<=0x09
				memcpy(&processor->record_gain[0],&sus_rev_data[0],2);
				ret=nvram_config_set("record_gain",&processor->record_gain[0],2);
				if(ret<0){sus_send_data[1]=0;}
				else{sus_send_data[1]=1;}
				sus_send_data[0]=SET_RECORD_GAIN;
				if(sus_send_data[1]==1){//成功后写入参数
					//修改3085的录音增益
					sys_write32((sys_read32(0x4005C104 )&0xfffffff0)|(processor->record_gain[0]&0x0f),0x4005C104);
					sys_write32((sys_read32(0x4005C108 )&0xfffffff0)|(processor->record_gain[0]&0x0f),0x4005C108);
					//uart 发送录音增益
					if(processor->record_state==RECORD_IDLE){
						uart_send_poweron(&processor->record_gain[1],1,0,600);
					}else{
						uart_send_poweron(&processor->record_gain[1],1,1,2);
					}
				}
				event_type_code_save(0xA0,0X12);
				sus_notify(sus_send_data,2);
			}
			break;
		case GET_USB_CARD_PLUGIN://获取usb线插入状态
			sus_send_data[1] = processor->usb_card_plugin;
			event_type_code_save(0xA0,0X13);
			sus_notify(sus_send_data,2);
		break;
		case USB_STATE_IMP:
			processor->usb_state_imp=sus_rev_data[0];
			break;
		case LABEL_SEND:
			break;
		case STATUS_SYNC:
			printf("STATUS_SYNC\n");
			sus_send_data[1]=processor->wifi_power_state;
			sus_send_data[2]=processor->usb_safe_state;
			sus_send_data[3]=processor->record_state;
			processor->charge_state=get_state_power();
			processor->batt_level=bt_bas_get_battery_level();
			sus_send_data[4]=processor->batt_level;
			sus_send_data[5]=processor->charge_state;
			sus_send_data[6]=processor->record_gain[0];
			sus_send_data[7]=processor->record_gain[1];
			sus_send_data[8]='v';
#ifdef CONFIG_DJ_CUSTOMER
			sus_send_data[9]=processor->FW3085_Ver[1];
			sus_send_data[10]=processor->FW3085_Ver[3];
			sus_send_data[11]='.';
			sus_send_data[12]=processor->TL8711_Ver[1];
			sus_send_data[13]=processor->TL8711_Ver[3];
			sus_send_data[14]='.';
			sus_send_data[15]=processor->MCU_202_Ver[1];
			sus_send_data[16]=processor->MCU_202_Ver[3];
			processor->charge_last_state=processor->charge_state;
			if(!processor->usb_card_plugin){
				get_free_space();
				//DJV15原本发送18位数据，现在改为17位
				ret=sprintf(&sus_send_data[17],"%lu/%lu",processor->fs_info.used_space,processor->fs_info.total_space);
				printk("ret:%s\n\n",&sus_send_data[17]);
				event_type_code_save(0xA0,0X1D);
				sus_notify(sus_send_data,ret+17);
			}
			else{
				sus_notify(sus_send_data,17);
			}
#else
			sus_send_data[9]=processor->FW3085_Ver[1];
			sus_send_data[10]=processor->FW3085_Ver[2];
			sus_send_data[11]=processor->FW3085_Ver[3];
			sus_send_data[12]='.';
			sus_send_data[13]=processor->TL8711_Ver[1];
			sus_send_data[14]=processor->TL8711_Ver[3];
			sus_send_data[15]='.';
			sus_send_data[16]=processor->MCU_202_Ver[1];
			sus_send_data[17]=processor->MCU_202_Ver[3];
			processor->charge_last_state=processor->charge_state;
			if(!processor->usb_card_plugin){
				get_free_space();
				ret=sprintf(&sus_send_data[18],"%lu/%lu",processor->fs_info.used_space,processor->fs_info.total_space);
				printk("ret:%s\n\n",&sus_send_data[18]);
				event_type_code_save(0xA0,0X1D);
				sus_notify(sus_send_data,ret+18);
			}
			else{
				sus_notify(sus_send_data,18);
			}
#endif			

			//DJV15新增两个命令，可以开始或停止上传录音数据
		case UPLOAD_RECORD_DATA_START:
			// 只有在0x01模式下录音时才处理此命令

			if (processor->record_mode_falg == 0x01 && 
				(processor->record_state == RECORD_ING || processor->record_state == RECORD_PAUSE)) {
				// 检查蓝牙是否连接
				if (processor->ble_conected) {
					//DJV15保险起见，开启唤醒锁
#ifdef CONFIG_DJ_CUSTOMER
					if(processor->dj_record_lock_falg==0){
						sys_wake_lock(PARTIAL_WAKE_LOCK);
						processor->dj_record_lock_falg=1;
					}
#else
					sys_wake_lock(PARTIAL_WAKE_LOCK);
#endif
					processor->uploader_state = 1;  // 启用上传
					sus_send_data[1] = 1;           // 成功
				} else {
					sus_send_data[1] = 0;           // 失败：蓝牙未连接
				}
			} else {
				sus_send_data[1] = 0;               // 失败：不在正确的模式或状态
			}
			sus_notify(sus_send_data, 2);
			
			break;
		case UPLOAD_RECORD_DATA_STOP:
			// 只有在0x01模式下录音且正在上传时才处理此命令
			if (processor->record_mode_falg == 0x01 && 
				(processor->record_state == RECORD_ING || processor->record_state == RECORD_PAUSE) &&
				processor->uploader_state == 1) {
				processor->uploader_state = 0;      // 停止上传

#ifdef CONFIG_DJ_CUSTOMER
				if(processor->dj_record_lock_falg==1){
					sys_wake_unlock(PARTIAL_WAKE_LOCK);
					processor->dj_record_lock_falg=0;
				}
#else
				sys_wake_unlock(PARTIAL_WAKE_LOCK);
#endif

				sus_send_data[1] = 1;               // 成功
			} else {
				sus_send_data[1] = 0;               // 失败：不在正确的模式或状态
			}
			sus_notify(sus_send_data, 2);
			break;
		case KEEP_CONNECT:
			// ble_conected_hr_timer_stop();
			sus_send_data[1]=1;
			sus_notify(sus_send_data,2);
			break;
			
		case READ_BATT:
			processor->charge_state=get_state_power();
			processor->batt_level=bt_bas_get_battery_level();
			sus_send_data[1]=processor->batt_level;
			sus_send_data[2]=processor->charge_state;
			event_type_code_save(0xA0,0X14);
			sus_notify(sus_send_data,3);
			processor->charge_last_state=processor->charge_state;
			break;
			 
		case GET_SW:
			sus_send_data[0]=0xe3;
			sus_send_data[1]='v';
#ifdef CONFIG_DJ_CUSTOMER
			sus_send_data[2]=processor->FW3085_Ver[1];
			sus_send_data[3]=processor->FW3085_Ver[3];
			sus_send_data[4]='.';
			sus_send_data[5]=processor->TL8711_Ver[1];
			sus_send_data[6]=processor->TL8711_Ver[3];
			sus_send_data[7]='.';
			sus_send_data[8]=processor->MCU_202_Ver[1];
			sus_send_data[9]=processor->MCU_202_Ver[3];
			event_type_code_save(0xA0,0X15);
			sus_notify(sus_send_data,10);
#else
			sus_send_data[2]=processor->FW3085_Ver[1];
			sus_send_data[3]=processor->FW3085_Ver[2];
			sus_send_data[4]=processor->FW3085_Ver[3];
			sus_send_data[5]='.';
			sus_send_data[6]=processor->TL8711_Ver[1];
			sus_send_data[7]=processor->TL8711_Ver[3];
			sus_send_data[8]='.';
			sus_send_data[9]=processor->MCU_202_Ver[1];
			sus_send_data[10]=processor->MCU_202_Ver[3];
			event_type_code_save(0xA0,0X15);
			sus_notify(sus_send_data,11);
#endif
			break;
		case FLASH_READ_PROTECT:
			
		 	if(len==1){
				sus_send_data[1]=processor->usb_safe_state;
				event_type_code_save(0xA0,0X16);
			 	sus_notify(sus_send_data,2);
		 	}
			else if(len==2){
				processor->usb_safe_state=sus_rev_data[0];
				ret=nvram_config_set("usb_safe_state",&processor->usb_safe_state,1);
				if(ret<0){sus_send_data[1]=0;}
				else{sus_send_data[1]=1;}
				// sus_send_data[1]=1;
				if(processor->record_state!=RECORD_IDLE){
					sus_send_data[2]=0;
				}
				else{
					sus_send_data[2]=processor->usb_safe_state;
				}
				event_type_code_save(0xA0,0X17);
				sus_notify(sus_send_data,3);
				
				msgs.type= MSG_HOTPLUG_EVENT;
				msgs.cmd = HOTPLUG_USB_DEVICE;
				if(processor->usb_safe_state){
					msgs.value=hotplug_manager_get_state(HOTPLUG_USB_DEVICE);
					printk("value:%d",msgs.value);
				}
				else msgs.value=HOTPLUG_OUT;
				send_async_msg("main", &msgs);
			}
			break;
		case TIME_SYNC:
			time_s = (u32_t)sus_rev_data[0] << 24 | (u32_t)sus_rev_data[1] << 16 | (u32_t)sus_rev_data[2] << 8 | sus_rev_data[3];
			time_s+=0x7080;
			rtc_time_to_tm(time_s, &time);
			print_rtc_time(&time);
			rtc_set_time(rtc, &time);
			event_type_code_save(0xA0,0X18);//时间同步
			break;

		case DEV_OTA:
			if(len==2){
				processor->usb_safe_state=0;
				msgs.type= MSG_HOTPLUG_EVENT;
				msgs.cmd = HOTPLUG_USB_DEVICE;
				msgs.value=HOTPLUG_OUT;
				send_async_msg("main", &msgs);
				// if(!processor->usb_card_plugin){
					if(sus_rev_data[0]==1){
						event_type_code_save(0xA0,0X19);
						app_hr_timer_state(USER_HRTIMER_RE_START);
						ota_state_send(1);
					}
					else if(sus_rev_data[0]==2){
						// ota_state_send(0);
						event_type_code_save(0xA0,0X1A);
						app_hr_timer_state(USER_HRTIMER_RE_START);
						app_ota_send();
					}
					else if(sus_rev_data[0]==3){
						event_type_code_save(0xA0,0X1B);
						app_hr_timer_state(USER_HRTIMER_RE_START);
						RET_WIFI;
						wifi_func_stop();
						processor->wifi_power_state=1;
						ret=wifi_ota_func_start(16);
						if(ret==0){
							printk("wifi_ota_func_start\n");
						}
						else{
							WIFI_POWER_OFF;
							WIFI_RF_OFF();
							wifi_func_stop();
							processor->wifi_power_state=0;
							printk("wifi_ota_func_start get :%d\n",ret);
						}

						sys_wake_lock(FULL_WAKE_LOCK);
						k_delayed_work_submit(&processor->user_dwork[WIFI_OTA_WARIT],K_MSEC(500));
					}
				// }
				// else{
				// 	event_type_code_save(0xA0,0X1C);
				// 	sus_send_data[1]=0;
				// 	sus_notify(sus_send_data,2);
				// }
			}
			break;
		case REAL_TIME_MODE:
			if(len==1){
				sus_send_data[1]=processor->ta202_record_falg;
			 	sus_notify(sus_send_data,2);
		 	}
			else if(len==2){
				if(processor->record_state!=RECORD_IDLE){
					processor->pro_ta202_record_falg=sus_rev_data[0];
					ret=nvram_config_set("ta202_record_falg",&processor->pro_ta202_record_falg,1);
					if(ret<0){sus_send_data[2]=0;}
					else{sus_send_data[2]=1;}
					sus_send_data[1]=processor->pro_ta202_record_falg;
					processor->send_change_is_record_falg=1;
				}
				else{
					processor->ta202_record_falg=sus_rev_data[0];
					ret=nvram_config_set("ta202_record_falg",&processor->ta202_record_falg,1);
					if(ret<0){sus_send_data[2]=0;}
					else{sus_send_data[2]=1;}
					sus_send_data[1]=processor->ta202_record_falg;
					processor->send_change_is_record_falg=2;
				}
				sus_notify(sus_send_data,3);
			}
			break;

		case GET_FS_INFO:
			if(!processor->usb_card_plugin){
				get_free_space();
				ret=sprintf(&sus_send_data[3],"%lu/%lu",processor->fs_info.used_space,processor->fs_info.total_space);
				printk("ret:%s\n\n",&sus_send_data[3]);
				sus_send_data[1]=ret+1;
				sus_send_data[2]=processor->num_file;
				event_type_code_save(0xA0,0X1D);
				sus_notify(sus_send_data,sus_send_data[1]+2);
			}
			else{
				sus_send_data[1]=0;
				event_type_code_save(0xA0,0X1E);
				sus_notify(sus_send_data,2);
			}
		break;

		case CLEAR_DEV:
			if(len==2){
				if(!processor->usb_card_plugin){
					ret=nvram_config_set("batt_level",&processor->batt_level,1);
					printk("batt_level set %d !\r\n",ret);
					if(sus_rev_data[0]==0xff){
						delete_path();
						delete_record_file_txt();
						#if(1)
						ret=nvram_config_setmoren();
						#else
						ret=nvram_config_clear_all();
						#endif
						if(ret==0){sus_send_data[1]=1;}
						else{sus_send_data[1]=0;}
						event_type_code_save(0xA0,0X1F);
					}
					else if(sus_rev_data[0]==0x00){
						#if(1)
						ret=nvram_config_setmoren();
						#else
						ret=nvram_config_clear_all();
						#endif
						if(ret==0){sus_send_data[1]=1;}
						else{sus_send_data[1]=0;}
						event_type_code_save(0xA0,0X20);
					}else if(sus_rev_data[0]==0xAA){
						delete_path();
						delete_record_file_txt();
						event_type_code_save(0xA0,0X4B);
					}
					sus_notify(sus_send_data,2);
					os_sleep(50);
					ret=log_write_surplus_data();
					printk("CLEAR_DEV write surplus log data ret %d\n",ret);

					u8_t retry_times = 0;
					while(processor->ble_conected)
					{
						retry_times++;
						os_sleep(500);
						if(retry_times > 5 && processor->ble_conected == 1)
						{
							sys_pm_reboot(0x11);
						}
						bt_manager_ble_disconnect();
					}
					sys_pm_reboot(0xfe);
				}
				else{				
					sus_send_data[1]=0;
					sus_notify(sus_send_data,2);
				}
			}
		break;
		case SET_USER_ENCODE:
			if(len==2){
				if(sus_rev_data[0]<0||sus_rev_data[0]>2){
					sus_send_data[2]=0;
				}
				if(sus_rev_data[0]<=2){
					processor->user_encode=sus_rev_data[0];
					ret=nvram_config_set("user_encode",&processor->user_encode,1);
					if(ret<0){sus_send_data[2]=0;}
					else{sus_send_data[2]=1;}
				}
				sus_send_data[1]=processor->user_encode;
				sus_notify(sus_send_data,3);
			}
			break;
		case WIFI_SSID:
			strcpy(processor->wifi.ssid, &sus_rev_data[0]);
			sus_send_data[1]=1;
			sus_notify(sus_send_data,2);
			break;

		case WIFI_PASSWORD:
			strcpy(processor->wifi.password, &sus_rev_data[0]);
			sus_send_data[1]=1;
			sus_notify(sus_send_data,2);
			break;
			
		case WIFI_MODE:
			processor->wifi.mode=sus_rev_data[0];
			sus_send_data[1]=1;
			sus_notify(sus_send_data,2);
			break;
		case WIFI_ON_OFF:
			if(len==1){
				sus_send_data[1]=processor->wifi_power_state;
				event_type_code_save(0xA0,0X21);
				sus_notify(sus_send_data,2);
			}
			else if(len==2){
				sus_send_data[1]=sus_rev_data[0];
				extern void set_key_valid(char in);
				if(sus_rev_data[0]==1){
					if(processor->wifi_power_state==0){
						processor->record_send_file_way=1;
						sys_wake_lock(FULL_WAKE_LOCK);
						WIFI_POWER_ON;
						processor->wifi_power_state=1;
						processor->wifi_wifo_state = wifi_transfer_func_start(20,processor->factory_mode);
						if(processor->wifi_wifo_state==0){
							sus_send_data[2]=1;
							printk("wifi_powe start\n");
							printk("wifi on\n");
							event_type_code_save('U','9');//打开WIFI
						}
						else{
							sus_send_data[2]=0;
							processor->record_send_file_state=0;
							printk("processor->record_send_file_state =0,resion 3\n");
							processor->record_send_file_way=0;
							// processor->wifi_power_state=0;
							// sys_wake_unlock(FULL_WAKE_LOCK);
							// WIFI_POWER_OFF;
							// WIFI_RF_OFF();
							// wifi_func_stop();
							printk("wifi_powe fail:%d\n",processor->wifi_wifo_state);
							event_type_code_save('E','9');//打开WIFI失败
							event_type_code_save(0xE1,processor->wifi_wifo_state);
						}
						
					}else if(processor->wifi_power_state==1){
						if(processor->TL8711_Ver_state==3){
							processor->TL8711_Ver_state=0;
						}
						sus_send_data[2]=0;
						event_type_code_save(0xA0,0X22);
					}
				}
				else if(sus_rev_data[0]==0){
					processor->wifi_rf_state=0;
					if(processor->wifi_power_state==1){
						wifi_func_stop();
						WIFI_POWER_OFF;
						WIFI_RF_OFF();
						sus_send_data[2]=1;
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
						k_delayed_work_submit(&processor->user_dwork[STOP_TRANSMISSION], K_MSEC(RECORD_FILE_SEND_SLEEP));
						if(processor->user_dwork_flag[STOP_TRANSMISSION]==0){
							sys_wake_lock(FULL_WAKE_LOCK);
							processor->user_dwork_flag[STOP_TRANSMISSION]=1;
						}
						sys_wake_unlock(FULL_WAKE_LOCK);
						// sys_wake_unlock(FULL_WAKE_LOCK);
					}
					else if(processor->wifi_power_state==0){
						sus_send_data[2]=0;
						event_type_code_save('E','A');//关闭WIFI失败
					}
				}
				else{
					event_type_code_save(0xA0,0X23);
 					sus_send_data[2]=0;
				}
				sus_notify(sus_send_data,3);
			}

			break;
		case SEND_DIP_KEY:
			sus_send_data[1]=msg->value;
			event_type_code_save(0xA0,0X24);
			sus_notify(sus_send_data,2);
			break;
		case WRITE_OTA_FILE:
		if(!processor->usb_card_plugin){
			if(sus_rev_data[0]==0x00){//202的ota文件
				app_hr_timer_state(USER_HRTIMER_RE_START);
				ota_file_start();
				fs_destroy_stream(processor->ota_file_stream);
				processor->ota_file_stream=NULL;
				fs_unlink(OTA_202_SPI_FILE_PATH);
				// stream_destroy(processor->ota_file_stream);
				processor->ota_file_stream = file_stream_create(OTA_202_SPI_FILE_PATH);
				if (processor->ota_file_stream){
					ret = stream_open(processor->ota_file_stream, MODE_IN_OUT);
					if(ret) {
						stream_destroy(processor->ota_file_stream);
						printk("stream_open error\n");
						sus_send_data[1]=0;
						event_type_code_save(0xA0,0X25);
						event_type_code_save(0xE2,ret);
					}else{
						printk("stream_open ok md5:");
						show_reg(&sus_rev_data[1],16);
						printk("\n");
						sus_send_data[1]=1;
						processor->fs_ota_md5_flag=1;
						memcpy(&processor->fs_md5[0], &sus_rev_data[1],16);
						event_type_code_save('U','J');//202 ota文件下载
						sys_wake_lock(FULL_WAKE_LOCK);
					}
				}else{
					event_type_code_save(0xA0,0X26);
					sus_send_data[1]=0;
				}
				sus_notify(sus_send_data,2);
			}else if(sus_rev_data[0]==0x01){//3085的ota文件
				app_hr_timer_state(USER_HRTIMER_RE_START);
				ota_file_start();
				fs_destroy_stream(processor->ota_file_stream);
				processor->ota_file_stream=NULL;
				fs_unlink(OTA_3085_SPI_FILE_PATH);
				// stream_destroy(processor->ota_file_stream);
				processor->ota_file_stream = file_stream_create(OTA_3085_SPI_FILE_PATH);
				if (processor->ota_file_stream){
					ret = stream_open(processor->ota_file_stream, MODE_IN_OUT);
					if(ret) {
						stream_destroy(processor->ota_file_stream);
						printk("stream_open error\n");
						event_type_code_save(0xA0,0X25);
						event_type_code_save(0xE2,ret);
						sus_send_data[1]=0;
					}else{
						printk("stream_open ok md5:");
						show_reg(&sus_rev_data[1],16);
						printk("\n");
						sus_send_data[1]=1;
						processor->fs_ota_md5_flag=2;
						memcpy(&processor->fs_md5[0], &sus_rev_data[1],16);
						event_type_code_save('U','L');
						sys_wake_lock(FULL_WAKE_LOCK);
					}
				}else{
					event_type_code_save(0xA0,0X26);
					sus_send_data[1]=0;
				}
				sus_notify(sus_send_data,2);

			}else if(sus_rev_data[0]==0x03){//202的boot文件
				if(file_is_exist(OTA_202_BOOT_FILE_PATH)){
					sus_send_data[1]=3;
					event_type_code_save(0xA0,0X27);
				}
				else{
					event_type_code_save('U','K');
					app_hr_timer_state(USER_HRTIMER_RE_START);
					ota_file_start();
					fs_destroy_stream(processor->ota_file_stream);
					processor->ota_file_stream=NULL;
					fs_unlink(OTA_202_BOOT_FILE_PATH);
					// stream_destroy(processor->ota_file_stream);
					processor->ota_file_stream = file_stream_create(OTA_202_BOOT_FILE_PATH);
					if (processor->ota_file_stream){
						ret = stream_open(processor->ota_file_stream, MODE_IN_OUT);
						if(ret) {
							stream_destroy(processor->ota_file_stream);
							printk("stream_open error\n");
							sus_send_data[1]=0;
							event_type_code_save(0xA0,0X25);
							event_type_code_save(0xE2,ret);
						}else{
							printk("stream_open ok md5:");
							show_reg(&sus_rev_data[1],16);
							printk("\n");
							sus_send_data[1]=1;
							processor->fs_ota_md5_flag=3;
							memcpy(&processor->fs_md5[0], &sus_rev_data[1],16);
							event_type_code_save('U','K');
							sys_wake_lock(FULL_WAKE_LOCK);
						}
					}else{
					    event_type_code_save(0xA0,0X26);
						sus_send_data[1]=0;
					}
				}
				sus_notify(sus_send_data,2);
			}else if(sus_rev_data[0]==0x04){//wifi的ota文件下载
				app_hr_timer_state(USER_HRTIMER_RE_START);
				ota_file_start();
				fs_destroy_stream(processor->ota_file_stream);
				processor->ota_file_stream=NULL;
				fs_unlink(OTA_TRL_FILE_PATH);
				// stream_destroy(processor->ota_file_stream);
				processor->ota_file_stream = file_stream_create(OTA_TRL_FILE_PATH);
				if (processor->ota_file_stream){
					ret = stream_open(processor->ota_file_stream, MODE_IN_OUT);
					if(ret) {
						stream_destroy(processor->ota_file_stream);
						printk("stream_open error\n");
						sus_send_data[1]=0;
						event_type_code_save(0xA0,0X25);
						event_type_code_save(0xE2,ret);
					}else{
						printk("stream_open ok md5:");
						show_reg(&sus_rev_data[1],16);
						printk("\n");
						sus_send_data[1]=1;
						processor->fs_ota_md5_flag=4;
						memcpy(&processor->fs_md5[0], &sus_rev_data[1],16);
						event_type_code_save('U','M');
						sys_wake_lock(FULL_WAKE_LOCK);
					}
				}else{
					event_type_code_save(0xA0,0X26);
					sus_send_data[1]=0;
				}
				sus_notify(sus_send_data,2);
			}else if(sus_rev_data[0]==0x02){//文件结束
				event_type_code_save(0xA0,0X28);
				msgs.type = MSG_OTA_FILE_STOP;
				msgs.ptr = &processor->fs_md5;
				send_async_msg("user_otasrv", &msgs);
			}
		}
		else{				
			sus_send_data[1]=0;
			event_type_code_save(0xA0,0X29);
			sus_notify(sus_send_data,2);
		}
			break;
		case SET_USER_MODE:{
			if(processor->record_state==RECORD_IDLE){
				if(len==2){
					if(sus_rev_data[0]>2||sus_rev_data[0]<0){
						sus_send_data[1]=0x00;
					}
					else{
						processor->user_mode=sus_rev_data[0];
						ret=nvram_config_set("user_mode",&processor->user_mode,1);
						if(ret<0){printk("set user mode error\n");}
						else{printk("set user mode ok\n");}
						if(processor->user_mode==0){
							uart_send=101;
							event_type_code_save(0xA0,0X2A);
						}else if(processor->user_mode==1){
							uart_send=201;
							event_type_code_save(0xA0,0X2B);
						}else if(processor->user_mode==2){
							uart_send=202;
							event_type_code_save(0xA0,0X2C);
						}
						printk("uart_send_mode:%d \n",processor->user_mode);
						uart_send_poweron(&uart_send,1,0,600);
						sus_send_data[1]=0x01;
					}
				}else{
					sus_send_data[1]=0x00;
				}
			}else {
				sus_send_data[1]=0x00;
			}
			sus_notify(sus_send_data,2);
		}
			break;
		case LOG_EVENT_LOG:{ 
			if(len==3){
				sus_send_data[1]=sus_rev_data[0];
				if(sus_rev_data[0]==0){
					if(sus_rev_data[1]){
						event_type_code_save(0xA0,0X2E);
					}else{
						event_type_code_save(0xA0,0X2D);
					}
					log_write_surplus_data();//全部写入
					processor->log_onoff=sus_rev_data[1];
					ret=nvram_config_set("log_onoff",&processor->log_onoff,1);
					if(ret<0){sus_send_data[2]=0;printk("set user mode error\n");}
					else{sus_send_data[2]=1;printk("set user mode ok\n");}
				}
else if(sus_rev_data[0]==1&&sus_rev_data[1]==1&&processor->report_ble_test!=2&&processor->report_ble_test!=3&&processor->record_state==RECORD_IDLE){//获取日志
				// 检查是否有事件日志可上传，至少要有6字节的日志数据
				if(get_event_log_addr()>=EVENT_LOG_START_ADDR+6){//不在文件上传的时候
					event_type_code_save(0xA0,0X2F); // 记录：开始获取日志
					log_write_surplus_data();//全部写入
					processor->report_ble_test=2; // 状态标记：上传日志模式
						sus_send_data[2]=1;
						extern void set_submit(void);
						set_submit();
						k_delayed_work_submit(&processor->user_dwork[STOP_TRANSMISSION], K_MSEC(RECORD_FILE_SEND_SLEEP));
						if(processor->user_dwork_flag[STOP_TRANSMISSION]==0){
							sys_wake_lock(FULL_WAKE_LOCK);
							processor->user_dwork_flag[STOP_TRANSMISSION]=1;
						}

					}
					else sus_send_data[2]=0;
				}
				else if(sus_rev_data[0]==2&&sus_rev_data[1]==1&&processor->report_ble_test!=2&&processor->report_ble_test!=3){
					ret=user_coredump_flash_backend_cmd(0);
					if(ret==0){
						printk("coredump flash is no exist\n");
						event_type_code_save(0xA0,0X30);
						sus_send_data[2]=0;
					}
					else if(ret==1){
						printk("coredump flash is exist\n");
						event_type_code_save(0xA0,0X31);
						processor->report_ble_test=3;
						sus_send_data[2]=1;
					}
				}
				else sus_send_data[2]=0;
				sus_notify(sus_send_data,3);
				if(sus_send_data[2]==1&&sus_send_data[1]==2){
					ret=user_coredump_flash_backend_cmd(2);
					if(ret==0){
						printk("coredump end\n");
						processor->coredump_stream_ok=1;
						ret = user_coredump_flash_backend_cmd(3);
						if(ret==0){
							printk("coredump erase ok\n");
							ret = user_coredump_flash_backend_cmd(1);
							if(ret==0) printk("coredump reset err ok\n");
						}
					}
					else{
						printk("coredump err\n");
					}
				}
			}
		}
			break;
		case SEND_TYPE:{
			if(len==2){
				if(sus_rev_data[0]==0x01){
					sus_send_data[0]=SEND_TYPE;
					sus_send_data[1]=1;
					nvram_config_get_factory("dev_type",&processor->dev_type,16);
					memcpy(&sus_send_data[2],&processor->dev_type[0],16);
					printk("dev_type:%s\n",&processor->dev_type[0]);
					sus_notify(sus_send_data,18);
				}else if(sus_rev_data[0]==0x02){
					sus_send_data[0]=SEND_TYPE;
					sus_send_data[1]=2;
					nvram_config_get_factory("reserved_buff",&processor->reserved_buff,50);
					memcpy(&sus_send_data[2],&processor->reserved_buff[0],50);
					printk("reserved_buff:%s\n",&processor->reserved_buff[0]);
					sus_notify(sus_send_data,52);
				}
			}
		}
			break;
		//FCT测试指令
		case 0xfa:{//工厂区写入广播参数
			switch (sus_rev_data[0]){
				case 0xf0:
					if(len==26){//指令加上24位广播参数
						memcpy(&processor->manufacturer_data[0],&sus_rev_data[1],24);
						ret=nvram_config_set_factory("ad_manufacturer_data",&processor->manufacturer_data,24);
						if(ret<0){sus_send_data[2]=0;}
						else{sus_send_data[2]=1;}
						sus_send_data[0]=0xfa;
						sus_send_data[1]=0xf0;
						sus_notify(sus_send_data,3);
						if(sus_send_data[2]==1){
							sys_pm_reboot(0xfa);
						}
					}
					break;
				case 0xf1:
					sys_pm_reboot(0xa0);
					break;
				default:
					break;
			}
		}
			break;
		case 0xfb:{
			printk("gpio_94:%x\n", GET_GPIO_CTL(94));
			printk("gpio_95:%x\n", GET_GPIO_CTL(95));
			if(sus_rev_data[0]==0x94){
				if(sus_rev_data[1]==0x01){
					SET_GPIO_HIGH(94);
					printk("recv 1\n");
				}
				else if(sus_rev_data[1]==0x00){
					SET_GPIO_LOW(94);
					printk("recv 2\n");
				}
			}else if(sus_rev_data[0]==0x95){
				if(sus_rev_data[1]==0x01){
					SET_GPIO_HIGH(95);
					printk("recv 3\n");
				}
				else if(sus_rev_data[1]==0x00){
					SET_GPIO_LOW(95);
					printk("recv 4\n");
				}
			}
			printk("gpio_94:%x\n", GET_GPIO_CTL(94));
			printk("gpio_95:%x\n", GET_GPIO_CTL(95));
		}
			break;
		case 0xfc:{
			set_202_power_onoff(1);
		}
			break;
		case 0xfd:
			if(len==2){
				if(sus_rev_data[0]==0x01){//log init to u_disk file
					processor->log_to_disk_file_stream=open_file_stream("/SD:/log.bin", MODE_IN_OUT);
					if(processor->log_to_disk_file_stream!=NULL){
						printk("log init to u_disk file ok\n");
						stream_flush(processor->log_to_disk_file_stream);
						processor->log_to_disk_file_flag=1;
						log_write_send[0]=0xF8;log_write_send[1]=0x01;log_write_send[2]=0x01;
						send_data_to_app(log_write_send,3);
					}
					else{
						printk("log init to u_disk file fail\n");
					}
				}
				else if(sus_rev_data[0]==0x00){//log deinit to u_disk file
					if(processor->log_to_disk_file_stream){
						printk("Save to udisk OK\n");
						close_stream(processor->log_to_disk_file_stream);
						processor->log_to_disk_file_stream = NULL;
						processor->log_to_disk_file_flag=0;
					}
				}
				else if(sus_rev_data[0]==0x02){//log deinit to u_disk file
					processor->log_to_disk_file_stream=open_file_stream("/SD:/coredump.bin", MODE_IN_OUT);
					if(processor->log_to_disk_file_stream!=NULL){
						printk("coredump init to u_disk file ok\n");
						stream_flush(processor->log_to_disk_file_stream);
						processor->log_to_disk_file_flag=1;
						log_write_send[0]=0xF8;log_write_send[1]=0x02;log_write_send[2]=0x01;
						send_data_to_app(log_write_send,3);
					}
					else{
						printk("log init to u_disk file fail\n");
					}
				}
				else{
					sus_send_data[1]=0;
					sus_notify(sus_send_data,2);
				}
			}
			break;
		case 0xfe:{
			if(len==2){
				if(sus_rev_data[0]==1){//打开文件
					memset(processor->fs_send_file_path_name,0,50);
					sprintf(processor->fs_send_file_path_name,"/SD:/MODEL.txt");//目录存储文件
					ret = fs_close(&processor->fs_send_file);
					if (ret) {
						printk("wifi send file close failed\n");
					}
					ret = fs_open(&processor->fs_send_file, processor->fs_send_file_path_name, FS_O_READ);
					if (ret) {
						printk("ble send file open failed %s !!,%d\n", processor->fs_send_file_path_name,ret);
					}
					ret = fs_read(&processor->fs_send_file, &sus_send_data[0], 1);
					if(ret>0){
						printk("read file ok\n");
					}
					else{
						printk("read file err\n");
					}
				}else if(sus_rev_data[0]==0){//关闭文件
					ret = fs_close(&processor->fs_send_file);
					if (ret) {
						printk("wifi send file close failed\n");
					}
				}else if(sus_rev_data[0]==2){//读取文件
					ret = fs_read(&processor->fs_send_file, &sus_send_data[0], 1);
					if(ret>0){
						printk("pro read file ok\n");
					}
					else{
						printk("pro read file err\n");
					}
				}
			}
		}			
			break;
		case 0xff:
			processor->mic_gain=sus_rev_data[0];
			printk("mic gain:%x\n",sys_read32(0x4005C104 ));
			sys_write32((sys_read32(0x4005C104 )&0xfffffff0)|(processor->mic_gain&0x0f),0x4005C104);
			sys_write32((sys_read32(0x4005C108 )&0xfffffff0)|(processor->mic_gain&0x0f),0x4005C108);
			printk("mic gain:%x\n",sys_read32(0x4005C104 ));

			break;
		 default:
			 break;
	 }
	k_delayed_work_submit(&processor->user_dwork[STOP_BTSLEEP], K_MSEC(SLEEP_BT_TIME));
	if(processor->user_dwork_flag[STOP_BTSLEEP]==0){
		sys_wake_lock(PARTIAL_WAKE_LOCK);
		processor->user_dwork_flag[STOP_BTSLEEP]=1;
	}
	 sys_wake_unlock(FULL_WAKE_LOCK);

}

//#define APP_TEST 
#ifdef APP_TEST
struct k_delayed_work test_work;
extern k_tid_t zss;
extern k_tid_t au_upload_k_tid;
static void test_process(struct k_work *work)
{
	// t_media_processor *processor = get_processor_struct();
	// printk("wifi %d:%x\n",dev_wifi_sy1, GET_GPIO_CTL(dev_wifi_sy1));
	// printk("wifi %d:%x\n",dev_wifi_sy2, GET_GPIO_CTL(dev_wifi_sy2));

	// printk("wifi %d:%x\n",dev_wifi_clk, GET_GPIO_CTL(dev_wifi_clk));
	// printk("wifi %d:%x\n",dev_wifi_mosi, GET_GPIO_CTL(dev_wifi_mosi));
	// printk("wifi %d:%x\n",dev_wifi_miso, GET_GPIO_CTL(dev_wifi_miso));
	// printk("wifi %d:%x\n",dev_wifi_cs, GET_GPIO_CTL(dev_wifi_cs));
	printk("uart %d:%x\n",14, GET_GPIO_CTL(14));
	printk("uart %d:%x\n",15, GET_GPIO_CTL(15));
	// printk("uart %d:%x\n",dev_202_tx, GET_GPIO_CTL(dev_202_tx));
	// printk("uart %d:%x\n",dev_202_rx, GET_GPIO_CTL(dev_202_rx));
	// printk("key_%d:%x\n",20, GET_GPIO_CTL(20));
	// printk("key_%d:%x\n",21, GET_GPIO_CTL(21));
	k_delayed_work_submit(&test_work, K_MSEC(500));
	printk("\n");
}
#endif
void user_check_power_off(void)
{
	// if(gpio_pin_get(wio_dev, 0)==0){
	// 	printk("power not off!\n");
	// 	// k_delayed_work_submit(&wio_work, K_MSEC(500)); 
	// }
}
static void my_power_off_handle(struct thread_timer *ttimer, void *expiry_fn_arg){
	bool *out=(bool*)expiry_fn_arg;
	t_media_processor *processor = get_processor_struct();
	struct app_msg msg = {0};
	printk("power off 000!\n");
	if(processor->record_state==RECORD_IDLE){
		printk("power off 111!\n");
		thread_timer_stop(&processor->power_off);
		msg.type= MSG_POWER_OFF;
		send_async_msg("main", &msg);
		*out=goto_power_off_pro();
	}
}
static void _d_exit(void)
{
	app_manager_thread_exit(APP_ID_USERAPP);
	SYS_LOG_INF("exit finished\n");
}
static void userapp_loop(void *p1, void *p2, void *p3)
{
	struct app_msg msg = {0};
	bool terminaltion = false;
	int ret;
	char *wifi_ptr = NULL;
	const struct device * dev=NULL;
	t_media_processor *processor = get_processor_struct();
	SYS_LOG_INF(APP_ID_USERAPP " enter");
	SYS_LOG_INF("user_app ok");
	event_logger_init();
	userapp_init();
	printk("led start\n");
	user_system_init();
	buttons_init();
	ret= emmc_get_file(0);
	if(ret<0){
		printk("emmc_get_file false !\r\n");
	}
	processor->batt_level = bt_bas_get_battery_level();

#ifdef APP_TEST
	k_delayed_work_init(&test_work, test_process);
	k_delayed_work_submit(&test_work, K_MSEC(500));
#endif
	thread_timer_init(&processor->power_off, my_power_off_handle, &terminaltion);
	app_hr_timer_state(USER_HRTIMER_START);
	// factory_init();
	event_type_code_save('U','1');//开机
	event_type_code_save(0xE7,(uint8_t)processor->reboot_type);//开机
	event_type_code_save(0xE8,processor->reason);//开机
	while (!terminaltion){
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			SYS_LOG_INF("userapp type %d,cmd %d, value %x", msg.type, msg.cmd, msg.value);
			switch(msg.type)
			{
				case MSG_USERAPP_EVENT:
					record_cmd_proc(&msg);
					break;
				case MSG_USERAPP_BLE_EVENT:
					ble_cmd_proc(&msg);
					// printk("0x40004108 = %x\n",sys_read32(0x40004108));
					// printk("0x4000410c = %x\n",sys_read32(0x4000410c));
					// printk("0x40004110 = %x\n",sys_read32(0x40004110));
					// printk("0x40004114 = %x\n",sys_read32(0x40004114));
					break;
				case MSG_USEPAPP_WIO_EVENT:
					if(msg.value==1){
						// nc_start();
					}
					else if(msg.value==0){
						if(processor->record_state!=RECORD_IDLE&&processor->record_state!=RECORD_PRO_IDLE){
							nc_stop();
		 				}
						printk("power_state:%d,%d\n",processor->power_state,BAT_CHG_EVENT_DC5V_IN);
						if(processor->power_state!=BAT_CHG_EVENT_DC5V_IN){//hotplug_manager_get_state(HOTPLUG_USB_DEVICE)!=HOTPLUG_IN&&
							printk("ssssssssssssssssssssssssssssssss\n\n\n");
							bt_manager_ble_disconnect();
							sys_wake_lock(FULL_WAKE_LOCK);
							thread_timer_start(&processor->power_off,50, 50);//可能有问题
	//						terminaltion=0;
						}
					}
					break;
				case MSG_BAT_CHARGE_EVENT:
					processor->power_state=msg.cmd;
					if(processor->power_state==BAT_CHG_EVENT_DC5V_IN){
						event_type_code_save(0xA0,0X32);
						app_hr_timer_state(USER_HRTIMER_STOP);
						// userapp_view_send_event(USERAPP_EVENT_CHARGE_IN);
					}else if(processor->power_state==BAT_CHG_EVENT_DC5V_OUT){
						event_type_code_save(0xA0,0X33);
						app_hr_timer_state(USER_HRTIMER_RE_START);
						aging_led_close();
						// userapp_view_send_event(USERAPP_EVENT_CHARGE_OUT);
					}
					send_led_tc();
					// printk("power_state:%d",);
					break;
				// case MSG_HOTPLUG_EVENT:
				// 	// t_media_processor *processor = get_processor_struct();
				// 	if(processor->usb_safe_state&&processor->record_state==RECORD_IDLE){
				// 		if (msg.value == HOTPLUG_IN) {
				// 			printk("USB PLUG in\n");
				// 			card_reader_mode_check();
				// 		}
				// 	}
				// 	if (msg.value == HOTPLUG_OUT) {
				// 		printk("USB PLUG out\n");
				// 		user_check_power_off();
				// 		// ota_app_init_sdcard();
				// 	}
				// break;
				case MSG_SYS_EVENT:
					if (msg.cmd == SYS_EVENT_BATTERY_LOW) {
						printk("bat low \n\n\n\n");
						//system_create_low_power_view();
					}
					break;
				case MSG_BT_EVENT://蓝牙事件
					user_app_event_pro(msg);
					printk("bt event\n\n\n\n");
					break;
				case MSG_BT_MGR_EVENT:
					switch (msg.cmd) {
						case BT_MAP_SET_TIME_EVENT://设置时间
						{
							ret = ble_set_time((struct rtc_time *)msg.ptr);
							if (ret) {
								SYS_LOG_ERR("set time error ret=%d\n", ret);
							} 
							break;
						}
					}
					break;
				case MSG_EXIT_APP:
					SYS_LOG_INF("MSG_EXIT_APP\n");
					_d_exit();
					terminaltion = true;
					break;

				case MSG_USERAPP_LED_SET:
					cal_state_set_led(msg.cmd);
					break;

				case START_TA202_OTA_TASK_EVENT:
					if(msg.cmd==1&&processor->ota_state_falg==0){
						ret=get_file_exist("/SD:/ta202_ota","mcu_ota.bin");
						if(ret==0){
							event_type_code_save('U','Q');
							processor->MCU_202_Ver_state=0;
							// sys_write32(0x00003127,GPION_CTL(dev_202_tx));//手动配一次
							// sys_write32(0x00003127,GPION_CTL(dev_202_rx));//手动配一次
							dev = device_get_binding(CONFIG_UART_2_NAME);
							uart_config_get(dev,&processor->uart_202_cfg);
							processor->uart_202_cfg.baudrate=230400;
							uart_configure(dev,&processor->uart_202_cfg);
							// sys_write32(0x00003126,0x40068040);
							// sys_write32(0x00003126,0x40068044);
							set_202_power_onoff(1);//202供电
							// processor->delay_202_record_set_flag=OTA_S;
							// k_delayed_work_submit(&processor->delay_202_record_set, K_MSEC(TA202_START_TIME));
							processor->ota_state_falg=1;
							pro_start_ta202_ota_task_start();
							sys_wake_lock(FULL_WAKE_LOCK);
						}
						else{
							processor->MCU_202_Ver_state=0;
							set_202_power_onoff(0);//202供电
							// sys_write32(0x00000080,0x40068060);//配置成输入
							// sys_write32(0x00000080,0x40068064);//配置成输入
							// sys_write32(0x1000, GPION_CTL(dev_202_tx));//配置成高阻
							// sys_write32(0x1000, GPION_CTL(dev_202_rx));//配置成高阻
							printk("ota_file not exist error\n");
							// if(processor->factory_mode=='1'){
							// 	// factory_set2();
							// 	k_delayed_work_submit(&processor->user_dwork[FACTORY_SET], K_SECONDS(2));
							// }
						}
					}
					else if(msg.cmd==0&&processor->ota_state_falg==1){
					pro_stop_ta202_ota_task_stop();
					processor->ota_state_falg=0;
					set_202_power_onoff(0);//202供电
					// sys_write32(0x00000080,0x40068060);//配置成输入
					// sys_write32(0x00000080,0x40068064);//配置成输入
					// sys_write32(0x1000, GPION_CTL(dev_202_tx));//配置成高阻
					// sys_write32(0x1000, GPION_CTL(dev_202_rx));//配置成高阻
					sus_send_data[0]=0xe6;
					sus_send_data[1]=0x1;
					sus_send_data[2]=0x1;
					sus_notify(sus_send_data,3);

					processor->MCU_202_Ver_state=1;
					ver_send();
					sys_wake_unlock(FULL_WAKE_LOCK);
				}
					break;
				case MSG_USERAPP_WIFI_EVENT:
					strcpy(processor->wifi_uuid, msg.ptr);
					sus_send_data[0]=WIFI_INFO_SEND;
					sus_send_data[1]=48;
					strncpy(&sus_send_data[2], processor->wifi_uuid, 48);
					sus_notify(sus_send_data,50);
					event_type_code_save(0xAA,0x15);
					WIFI_RF_ON();
					wifi_ptr = strstr(processor->wifi_uuid,"ver:");
					if(wifi_ptr!=NULL){
						if(strncmp(&processor->TL8711_Ver[0], wifi_ptr+4, 4)!=0){//版本更新
							snprintf(&processor->TL8711_Ver[0], 5, "%s", (char*)wifi_ptr+4);
							printk("TL8711_Ver:%s\n",&processor->TL8711_Ver[0]);
							ret=nvram_config_set("TL8711_Ver",&processor->TL8711_Ver[0],4);
							if(ret<0){
								printk("nvram TL8711_Ver set error\n");
							}
							else{
								printk("nvram TL8711_Ver set ok\n");
							}
						}
						else{
							printk("TL8711_Ver is same:%s\n",&processor->TL8711_Ver[0]);
						}
						if(processor->TL8711_Ver_state==3){
							// tw_spimaster_thread_stop();
							wifi_func_stop();
							WIFI_POWER_OFF;
							WIFI_RF_OFF();
							event_type_code_save(0xA0,0x34);
							processor->TL8711_Ver_state=0;
							printk("TL8711_Ver stop\n");
							processor->wifi_power_state=0;
							k_delayed_work_cancel(&processor->user_dwork[WIFI_202_VERSION_TIMEOUT2]);
							sys_wake_unlock(FULL_WAKE_LOCK);
						}
					}
				break;
				case MSG_USERAPP_HRTIMER_POWEROFF:
					printk("poweroff:hrtimer\n");
					switch (msg.value)
					{
					case USER_HRTIMER_START:
						hrtimer_start(&processor->hrtimer_poweroff,TR_TIMER_TIME, TR_TIMER_TIME);
						event_type_code_save(0xA0,0x35);
						processor->poweroff_cnt=0;
						break;
					case USER_HRTIMER_STOP:
						if(hrtimer_is_running(&processor->hrtimer_poweroff)){
							printk("hrtimer_stop\n");
							hrtimer_stop(&processor->hrtimer_poweroff);
						}
						event_type_code_save(0xA0,0x36);
						processor->poweroff_cnt=0;
						break;
					case USER_HRTIMER_RE_START:
						if(hrtimer_is_running(&processor->hrtimer_poweroff)){
							printk("hrtimer_stop\n");
							hrtimer_stop(&processor->hrtimer_poweroff);
						}
						printk("hrtimer_start\n");
						hrtimer_start(&processor->hrtimer_poweroff,TR_TIMER_TIME, TR_TIMER_TIME);
						event_type_code_save(0xA0,0x37);
						processor->poweroff_cnt=0;
						break;
					default:
						break;
					}
				break;
				// case MSG_USERAPP_HRTIMER_RESETRECORD:
				// 	printk("reset record:hrtimer\n");
				// 	switch (msg.value)
				// 	{
				// 	case USER_HRTIMER_START:
				// 		printk("hrtimer record start\n");
				// 		hrtimer_start(&processor->hrtimer_setrecord,RECORD_MAX_TIME, RECORD_MAX_TIME);
				// 		break;
				// 	case USER_HRTIMER_STOP:
				// 		if(hrtimer_is_running(&processor->hrtimer_setrecord)){
				// 			printk("hrtimer record stop\n");
				// 			hrtimer_stop(&processor->hrtimer_setrecord);
				// 		}
				// 		break;
				// 	default:
				// 		break;
				// 	}
				// break;
				case MSG_DEV_VERSION_GET:
					switch (msg.cmd)
					{
						case 201://获取启动wifi,和202芯片获取版本号
							if(processor->MCU_202_Ver_state==1){
								sys_wake_lock(FULL_WAKE_LOCK);
								if(processor->record_state==RECORD_IDLE){
									uart_rev_ver_init();
								}
								processor->MCU_202_Ver_state=3;
								printk("202_Ver start\n");
								k_delayed_work_submit(&processor->user_dwork[WIFI_202_VERSION_TIMEOUT1], K_MSEC(2000));
							} 
							if(processor->TL8711_Ver_state==1){
								if(processor->wifi_power_state==0){
									sys_wake_lock(FULL_WAKE_LOCK);
									WIFI_POWER_ON;
									processor->wifi_power_state=1;
									processor->wifi_wifo_state = wifi_transfer_func_start(20,processor->factory_mode);
									if(processor->wifi_wifo_state==0){
										printk("ver wifi_power start\n");
									}
									else{
										// processor->wifi_power_state=0;
										// sys_wake_unlock(FULL_WAKE_LOCK);
										// WIFI_POWER_OFF;
										// WIFI_RF_OFF();
										// wifi_func_stop();
										printk("ver wifi_powe fail:%d\n",processor->wifi_wifo_state);
										// processor->TL8711_Ver_state=0;
									}
								}else if(processor->wifi_power_state==1){
									// processor->TL8711_Ver_state=0;
									printk("wifi is on\n");	
								}
								processor->TL8711_Ver_state=3;
								printk("ver TL8711_Ver start\n");
								k_delayed_work_submit(&processor->user_dwork[WIFI_202_VERSION_TIMEOUT2], K_MSEC(2000));
							}
						break;
						case 202://202芯片
							ret=nvram_config_set("MCU_202_Ver",&processor->MCU_202_Ver[0],4);
							if(ret<0){
								printk("nvram MCU_202_Ver set error\n");
							}
							else{
								printk("get MCU_202_Ver:%s\n",&processor->MCU_202_Ver[0]);
							}
							if(processor->MCU_202_Ver_state==3){
								// sys_write32(0x1000, GPION_CTL(dev_202_tx));//配置成高阻
								// sys_write32(0x1000, GPION_CTL(dev_202_rx));//配置成高阻
								set_202_power_onoff(0);//202低供电
								printk("202_Ver stop\n");
								processor->MCU_202_Ver_state=0;
								k_delayed_work_cancel(&processor->user_dwork[WIFI_202_VERSION_TIMEOUT1]);
								sys_wake_unlock(FULL_WAKE_LOCK);
							}
							// if(processor->factory_mode=='1'){
							// 	// factory_set2();
							// 	k_delayed_work_submit(&processor->user_dwork[FACTORY_SET], K_SECONDS(2));
							// }
							// if(bat_power_flag){
							// 	bat_power_flag=false;
							// 	printk("bat opwer off\n");
							// 	// os_sleep(100);
							// 	extern void sys_pm_factory_poweroff2(void);
							// 	sys_pm_factory_poweroff2();
							// }
						break;
					}
				break;
				case MSG_3085S4_OTA_EVENT:{
					sys_wake_lock(FULL_WAKE_LOCK);
					processor->usb_safe_state=0;
					extern void send_main_reset_card(void);
					send_main_reset_card();
					extern int ota_app_init_sdcard(void);
					if(ota_app_init_sdcard()==0){
						event_type_code_save('U','P');
						processor->dev_ota_state_falg=1;
						printk("set ota flag\n");
						ret=nvram_config_set("dev_ota_state_falg",&processor->dev_ota_state_falg,1);
						if(ret<0){
							printk("nvram MCU_202_Ver set error\n");
						}
					}
					else{
						sys_wake_unlock(FULL_WAKE_LOCK);
					}
				}
					break;
				case MSG_RESET_CHARGE:{
					extern void reset_battery_acts_init(void);
           	 		reset_battery_acts_init();
				}
					break;
				case MSG_USERAPP_HRTIMER_TIME_SET_BAT:
					sys_wake_lock(FULL_WAKE_LOCK);
					ret=nvram_config_set("batt_level",&processor->batt_level,1);
					printk("bat set nvram ret:%d level:%d!\r\n",ret,processor->batt_level);
					// t_factory_processor*fct_processor= get_factory_struct();
					// if(processor->record_state==RECORD_IDLE&&processor->power_state==2
					// 	&&processor->usb_card_plugin==0&&processor->wifi_power_state==0
					// 	&&processor->record_send_file_state==0&&fct_processor->mode==0
					// ){//无录音、充电、U盘激活、wifi打开、文件发送、每间隔1小时尝试休眠
					// 	printk("dev no act, 1 hour try sleep\n");
					// 	event_type_code_save(0xA0,0x49);
					// 	extern int8_t lock_cnt;
					// 	if(lock_cnt>=2){
					// 		sys_wake_unlock(FULL_WAKE_LOCK);
					// 	}
					// }
					sys_wake_unlock(FULL_WAKE_LOCK);
					break;
				case MSG_USERAPP_CHARGE_NTC_STATE:
					sys_wake_lock(FULL_WAKE_LOCK);
					processor->charge_ntc_state=msg.cmd;
					printk("charge_ntc_state:%d\n",processor->charge_ntc_state);
					send_led_tc();
					sys_wake_unlock(FULL_WAKE_LOCK);
					break;
				// case MSG_EARLY_SUSPEND_APP:
				// 	sys_wake_lock(FULL_WAKE_LOCK);
				// 	break;
				// case MSG_SUSPEND_APP:
				// 	sys_wake_unlock(FULL_WAKE_LOCK);
				// 	break;
				case MSG_RESUME_APP:
					if(processor->user_dwork_flag[RESUME_SYSTEM]==0){
						sys_wake_lock(PARTIAL_WAKE_LOCK);
						processor->user_dwork_flag[RESUME_SYSTEM]=1;
						k_delayed_work_submit(&processor->user_dwork[RESUME_SYSTEM], K_MSEC(100));
					}
					break;
				default:
					SYS_LOG_ERR("error: 0x%x!\n", msg.cmd);
					break;
			}
			if (msg.callback != NULL)
				msg.callback(&msg, 0, NULL);
		}
		thread_timer_handle_expired();
	}
	SYS_LOG_INF(APP_ID_USERAPP " exit");
}

//char share_stack_area[CONFIG_APP_STACKSIZE];

APP_DEFINE(userapp, share_stack_area, sizeof(share_stack_area),
		CONFIG_APP_PRIORITY,DEFAULT_APP| FOREGROUND_APP, NULL, NULL, NULL,
	   userapp_loop, NULL);
