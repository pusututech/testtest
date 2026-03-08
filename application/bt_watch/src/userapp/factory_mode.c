/** @file
 *  @brief serial uart Service 
 */

/*
 * Copyright (c) 2018 Smartcores (Jiaxing) Technology Co., Ltd.
 *
 * 
 */

#include <zephyr/types.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <zephyr.h>
#include <init.h>
#include <sys/__assert.h>
#include <stdbool.h>
#include <acts_bluetooth/bluetooth.h>
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/gatt.h>
#include <acts_bluetooth/uuid.h>
#include <acts_bluetooth/services/bas.h>
#include <stream.h>
#include "sus.h"
#include <drivers/nvram_config.h>
#include <hotplug_manager.h>
#include "userapp.h"
#include "app_defines.h"
#include "bt_manager_ble.h"
#include "bt_manager.h"
#include "drivers/hrtimer.h"
#include "sys_wakelock.h"
#include "noise_cancel.h"
#include "factory_mode.h"
#include "sct_misc.h"
#include <stdio.h>
extern void send_data_to_app(uint8_t *data, uint16_t length);
extern int nvram_config_set_factory(const char *name, const void *data, int len);
extern int nvram_config_get_factory(const char *name, void *data, int max_len);
extern int nvram_config_set(const char *name, const void *data, int len);
extern void led_test(uint8_t color,uint8_t mode);
extern void ver_send(void);
extern void uart_test(uint8_t *buf, int len);
extern int delete_path(void);
extern int delete_record_file_txt(void);
extern uint8_t get_state_power(void);
extern void set_charge_mode(uint8_t state);
static uint8_t uart_cmd[11];
static uint8_t bt_mac[12+1];
static uint8_t bt_name[32+1];
static uint8_t _type_buff[16+1];
static uint8_t _reserved_buff[50+1];
static uint8_t rf_flag=0xff;
static uint8_t bat_temp[3];
static uint8_t factory_send_data[SUS_DATA_LEN];//最大为24*255+2
// static uint8_t bqb_falg;
struct factory_processor nc_fct_processor;
struct factory_processor* get_factory_struct(void)
{
	return &nc_fct_processor;
}
void factory_poweroff(void){

	struct app_msg msg = {0};
	msg.type= MSG_POWER_OFF;
	send_async_msg("main", &msg);
}
static uint8_t send_data_string[50];
static uint8_t send_data_bool[3];
void recv_is_ok(uint8_t cmd,uint8_t sub_cmd,uint8_t is){
	send_data_bool[0]=cmd;
	send_data_bool[1]=sub_cmd;
	send_data_bool[2]=is;
	sus_send_factory_notify(send_data_bool,3);
}
static void send_string(uint8_t cmd,uint8_t sub_cmd,uint8_t *data,uint8_t len){
	send_data_string[0]=cmd;
	send_data_string[1]=sub_cmd;
    // Copy the data payload
    if (data != NULL && len > 0) {
        memcpy(&send_data_string[2], data, len);  // Copy data after header
    }
	sus_send_factory_notify(send_data_string,len+2);
}
static uint8_t send_to_srv_data1[3],send_to_srv_data2[3],send_to_srv_data3[3],send_to_srv_data4[3];
void send_aging_fail(void){
	t_factory_processor*fct_processor= get_factory_struct();
	if(fct_processor->mode){
		send_to_srv_data4[0]=FCT_EVENT_AGING;
		send_to_srv_data4[1]=FCT_AGING_FAIL;
		sus_recv_ble_factory(send_to_srv_data4,2);
		printk("factory_modesrv: aging fail\n");
	}
}
void aging_led_close(void){
	t_factory_processor*fct_processor= get_factory_struct();
	t_media_processor *processor = get_processor_struct();
	if(fct_processor->mode&&fct_processor->aging_finsh&&fct_processor->aging_dwork_flag==0){
		processor->led_test = 0;
		led_test(4, 0);// 关闭所有灯
		set_charge_mode(fct_processor->aging_dwork_flag);
	}
}
void aging_set_charge_mode(void){
	struct app_msg msg = {0};
	msg.type = MSG_FCT_CHARGR_MODE;
	send_async_msg("factory_modesrv", &msg);
}
static void aging_dwork_cb(struct k_work *work){
	t_factory_processor*fct_processor= get_factory_struct();
	if(fct_processor->aging_dwork_frist_start){
		fct_processor->aging_dwork_frist_start=0;
		send_to_srv_data2[0]=FCT_EVENT_CLOSE;
		send_to_srv_data2[1]=FCT_CLOSE_LED;
		sus_recv_ble_factory(send_to_srv_data2,2);
		k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_ANTEN_FRIST_TIM));
		return;
	}
	switch (fct_processor->aging_dwork_cnt)
	{
	case FCT_RECORD:
		if(fct_processor->aging_dwork_loop_cnt>=fct_processor->fct_continue_times){
			send_to_srv_data1[0]=FCT_EVENT_AGING;
			send_to_srv_data1[1]=FCT_AGING_SUCCEED;
			sus_recv_ble_factory(send_to_srv_data1,2);
		}
		else{
			if(fct_processor->aging_dwork_loop_cnt!=0){
				send_to_srv_data1[0]=FCT_EVENT_TEST;
				send_to_srv_data1[1]=FCT_TEST_WIFICLOSE;
				sus_recv_ble_factory(send_to_srv_data1,2);
			}
			send_to_srv_data2[0]=FCT_EVENT_TEST;
			send_to_srv_data2[1]=FCT_TEST_START;
			sus_recv_ble_factory(send_to_srv_data2,2);
			k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_RECORD_TIME));
		}
		break;
	case FCT_LED_RED:
		send_to_srv_data1[0]=FCT_EVENT_TEST;
		send_to_srv_data1[1]=FCT_TEST_STOP;
		sus_recv_ble_factory(send_to_srv_data1,2);
		send_to_srv_data2[0]=FCT_EVENT_OPEN;
		send_to_srv_data2[1]=FCT_OPEN_LED;
		sus_recv_ble_factory(send_to_srv_data2,2);
		send_to_srv_data3[0]=FCT_EVENT_OPEN;
		send_to_srv_data3[1]=FCT_OPEN_RED;
		sus_recv_ble_factory(send_to_srv_data3,2);
		k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_LED_TIME));
		break;
	case FCT_LED_GREEN:
		send_to_srv_data1[0]=FCT_EVENT_CLOSE;
		send_to_srv_data1[1]=FCT_CLOSE_RED;
		sus_recv_ble_factory(send_to_srv_data1,2);
		send_to_srv_data2[0]=FCT_EVENT_OPEN;
		send_to_srv_data2[1]=FCT_OPEN_GREEN;
		sus_recv_ble_factory(send_to_srv_data2,2);
		k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_LED_TIME));
		break;
	case FCT_LED_BLUE:
		send_to_srv_data1[0]=FCT_EVENT_CLOSE;
		send_to_srv_data1[1]=FCT_CLOSE_GREEN;
		sus_recv_ble_factory(send_to_srv_data1,2);
		send_to_srv_data2[0]=FCT_EVENT_OPEN;
		send_to_srv_data2[1]=FCT_OPEN_BLUE;
		sus_recv_ble_factory(send_to_srv_data2,2);
		k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_LED_TIME));
		break;
	case FCT_MOTOR:
		send_to_srv_data1[0]=FCT_EVENT_CLOSE;
		send_to_srv_data1[1]=FCT_CLOSE_BLUE;
		sus_recv_ble_factory(send_to_srv_data1,2);
		send_to_srv_data2[0]=FCT_EVENT_CLOSE;
		send_to_srv_data2[1]=FCT_CLOSE_LED;
		sus_recv_ble_factory(send_to_srv_data2,2);
		send_to_srv_data3[0]=FCT_EVENT_OPEN;
		send_to_srv_data3[1]=FCT_OPEN_MOTOR;
		sus_recv_ble_factory(send_to_srv_data3,2);
		k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_MOTOR_TIME));
		break;
	case FCT_WIFI:
		send_to_srv_data1[0]=FCT_EVENT_CLOSE;
		send_to_srv_data1[1]=FCT_CLOSE_MOTOR;
		sus_recv_ble_factory(send_to_srv_data1,2);
		send_to_srv_data2[0]=FCT_EVENT_TEST;
		send_to_srv_data2[1]=FCT_TEST_WIFIOPEN;
		sus_recv_ble_factory(send_to_srv_data2,2);
		k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(FCT_WIFI_TIM));
		break;
	default:
		break;
	}
	fct_processor->aging_dwork_cnt++;
	if(fct_processor->aging_dwork_cnt>=FCT_NUM){
		fct_processor->aging_dwork_cnt=0;
		fct_processor->aging_dwork_loop_cnt++;
	}

}
static void factory_ble_mode_process(uint8_t cmd,uint8_t *pValue, uint16_t len)
{
	t_media_processor *processor = get_processor_struct();
	t_factory_processor*fct_processor= get_factory_struct();
	int ret=-1,num_send_file_num=0;
	uint8_t sub_cmd=pValue[0];
	uint8_t *data_ptr=pValue+1;
	switch(cmd) {
	case FCT_EVENT_LOCK:
		sys_wake_lock(FULL_WAKE_LOCK);
		recv_is_ok(cmd,cmd,1);
		break;
	case FCT_EVENT_UNLOCK:
		sys_wake_unlock(FULL_WAKE_LOCK);
		recv_is_ok(cmd,cmd,1);
		break;
	case FCT_EVENT_BT:
		switch(sub_cmd) {
			case FCT_BT_SENDOPEN:
				processor->report_ble_test = 1;
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_BT_SENDCLOSE:
				processor->report_ble_test = 0;
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_BT_SETMAC:
				memset(bt_mac, 0, 13);
				memcpy(bt_mac, &data_ptr[0], len-2);
				printk("app userapp set mac %s\n", bt_mac);
				nvram_config_set_factory("BT_MAC", bt_mac, 12);
				memset(bt_name, 0, 33);
				// sprintf(bt_name, "ARP301_%s", bt_mac);
				sprintf(bt_name, "AI Note-%s", &bt_mac[8]);
				printk("app userapp set lename %s\n", bt_name);
				nvram_config_set_factory("BT_LE_NAME", bt_name, 32);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_BT_GETMAC:
				nvram_config_get_factory("BT_MAC", bt_mac, 12);
				printk("app userapp get mac %s\n", bt_mac);
				nvram_config_get_factory("BT_LE_NAME", bt_name, 32);
				printk("app userapp get lename %s\n", bt_name);
				recv_is_ok(cmd,sub_cmd,1);
				send_string(cmd,sub_cmd,(char *)bt_mac,strlen((char *)bt_mac));
				break;
			case FCT_BT_SETNAME:
				memset(bt_name, 0, 33);
				memcpy(bt_name, &data_ptr[0], len-2);
				printk("app userapp set name %s\n", bt_name);
				nvram_config_set_factory("BT_NAME", bt_name, 32);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_BT_GETNAME:
				nvram_config_get_factory("BT_NAME", bt_name, 32);
				printk("app userapp get name %s\n", bt_name);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_BT_SETLENAME:
				memset(bt_name, 0, 33);
				memcpy(bt_name, &data_ptr[0], len-2);
				printk("app userapp set lename %s\n", bt_name);
				nvram_config_set_factory("BT_LE_NAME", bt_name, 32);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_BT_GETLENAME:
				nvram_config_get_factory("BT_LE_NAME", bt_name, 32);
				printk("app userapp get lename %s\n", bt_name);
				recv_is_ok(cmd,sub_cmd,1);
				break;
		}
		break;
	case FCT_EVENT_TEST:
		switch(sub_cmd) {
			case FCT_TEST_START:
				uart_cmd[0] = 0x01; uart_cmd[1] = 0x46; uart_cmd[2] = 0x50; // 5小时
				processor->user_mode = 2;
				send_data_to_app(uart_cmd, 3);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_STOP:
				uart_cmd[0] = 0x02; uart_cmd[1] = 0x00;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_DELETE:
				if(delete_file(processor->record_file_toil, processor->num_file-1)==0){
					recv_is_ok(cmd,sub_cmd,1);
				}else recv_is_ok(cmd,sub_cmd,0);
				
				break;
			case FCT_TEST_202SEND:
				uart_cmd[0] = 0x0d; uart_cmd[1] = 0x10;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_202NOSEND:
				uart_cmd[0] = 0x0d; uart_cmd[1] = 0x01;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_3085SEND:
				uart_cmd[0] = 0x0d; uart_cmd[1] = 0x11;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_UDISKOPEN:
				uart_cmd[0] = 0xe4; uart_cmd[1] = 0x01;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_UDISKCLOSE:
				uart_cmd[0] = 0xe4; uart_cmd[1] = 0x00;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_WIFIOPEN:
				uart_cmd[0] = 0xf3; uart_cmd[1] = 0x01;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_WIFICLOSE:
				uart_cmd[0] = 0xf3; uart_cmd[1] = 0x00;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_GAIN:
				// Empty case as original code had no implementation
				break;
			case FCT_TEST_ANTEN_BLE_OPEN:
				// WIFI_RF_OFF();
				// do {SET_GPIO_HIGH(dev_rf_sw);} while (0);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_ANTEN_WIFI_OPEN:
				// WIFI_RF_ON();
				// do {SET_GPIO_LOW(dev_rf_sw);} while (0);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_UDISKCLEAR:
				uart_cmd[0] = 0xe9; uart_cmd[1] = 0xff;
				send_data_to_app(uart_cmd, 2);
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_TEST_GETANTEN:
				// do {rf_flag=GET_GPIO_STATE(dev_rf_sw);} while (0);
				send_string(cmd,sub_cmd,&rf_flag,1);
				break;
		}
		break;
	case FCT_EVENT_FACTORY:
		switch(sub_cmd) {
			case FCT_FACTORY_CLIENTID_SN:
				memcpy(&processor->manufacturer_data[0], &data_ptr[0], 24);
				ret = nvram_config_set_factory("ad_manufacturer_data", &processor->manufacturer_data, 24);
				if(ret < 0) {
					printk("app userapp set factory clientID&SN fail\n");
					recv_is_ok(cmd,sub_cmd,0);
				}
				else recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_FACTORY_MODE:
				processor->factory_mode = (uint8_t)(data_ptr[0]);
				ret = nvram_config_set_factory("factory_mode", &processor->factory_mode, 1);
				if(ret < 0) {
					printk("app userapp set factory mode fail\n");
					recv_is_ok(cmd,sub_cmd,0);
				}
				else recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_FACTORY_REBOOT:
				recv_is_ok(cmd,sub_cmd,1);
				os_sleep(100);
				sys_pm_reboot(0xfa);
				break;
			case FCT_FACTORY_RESETFACTORY:
				delete_path();
				delete_record_file_txt();
				printk("app userapp reset factory ok\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_FACTORY_BQB:
				// bqb_falg='2';
				// ret = nvram_config_set("BT_BQB_MODE", &bqb_falg,  1);
				// if(ret < 0 ){
				// 	printk("nvram set: BT_BQB_MODE=%c fail\n",  bqb_falg);
				// 	recv_is_ok(cmd,sub_cmd,0);
				// }else{
					// printk("nvram set: BT_BQB_MODE=%c ok\n", bqb_falg);
					recv_is_ok(cmd,sub_cmd,1);
					os_sleep(50);
					sys_pm_reboot(0xa0);
				// }
				break;
			case FCT_FACTORY_DEV_TYPE:
				memset(_type_buff, 0, 17);
				memcpy(&_type_buff[0], &data_ptr[0], len-2);
				memcpy(&processor->dev_type[0], &_type_buff[0], 17);
				ret = nvram_config_set_factory("dev_type", &processor->dev_type, 16);
				if(ret < 0) {
					printk("app userapp set dev_type fail\n");
					recv_is_ok(cmd,sub_cmd,0);
				}
				else recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_FACTORY_RESERVED_BUFF:
				memset(_reserved_buff, 0, 51);
				memcpy(&_reserved_buff[0], &data_ptr[0], len-2);
				memcpy(&processor->reserved_buff[0], &_reserved_buff[0], 51);
				ret = nvram_config_set_factory("reserved_buff", &processor->reserved_buff, 50);
				if(ret < 0) {
					printk("app userapp set reserved_buff fail\n");
					recv_is_ok(cmd,sub_cmd,0);
				}
				else recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_FACTORY_BQB_BT:
				// bqb_falg='1';
				// ret = nvram_config_set("BT_BQB_MODE", &bqb_falg,  1);
				// if(ret < 0 ){
				// 	printk("nvram set: BT_BQB_MODE=%c fail\n",  bqb_falg);
				// 	recv_is_ok(cmd,sub_cmd,0);
				// }else{
				// 	printk("nvram set: BT_BQB_MODE=%c ok\n", bqb_falg);
					recv_is_ok(cmd,sub_cmd,1);
					os_sleep(50);
					sys_pm_reboot(0xa1);
				// }
				break;
		}
		break;
	case FCT_EVENT_OPEN:
		switch(sub_cmd) {
			case FCT_OPEN_LED:
				processor->led_test = 1;
				led_test(4, 1);
				printk("led open\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_OPEN_RED:
				led_test(0, 1);
				printk("red open\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_OPEN_GREEN:
				led_test(1, 1);
				printk("green open\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_OPEN_BLUE:
				led_test(2, 1);
				printk("blue open\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_OPEN_MOTOR:
				SET_GPIO_HIGH(dev_motor);
				printk("motor open\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
		}
		break;
	case FCT_EVENT_CLOSE:
		switch(sub_cmd) {
			case FCT_CLOSE_LED:
				processor->led_test = 0;
				led_test(4, 0);
				printk("led close\n");
				recv_is_ok(cmd,sub_cmd,1);
				send_led_tc();
				break;
			case FCT_CLOSE_RED:
				led_test(0, 0);
				printk("red close\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_CLOSE_GREEN:
				led_test(1, 0);
				printk("green close\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_CLOSE_BLUE:
				led_test(2, 0);
				printk("blue close\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
			case FCT_CLOSE_MOTOR:
				SET_GPIO_LOW(dev_motor);
				printk("motor close\n");
				recv_is_ok(cmd,sub_cmd,1);
				break;
		}
		break;
	case FCT_EVENT_GET:
		switch(sub_cmd) {
			case FCT_GET_CLIENTID_SN:
				nvram_config_get_factory("ad_manufacturer_data", &processor->manufacturer_data, 24);
				printk("get factory clientID&SN %s\n", processor->manufacturer_data);
				send_string(cmd,sub_cmd,(char *)processor->manufacturer_data,strlen((char *)processor->manufacturer_data));
				break;
			case FCT_GET_MODE:
				nvram_config_get_factory("factory_mode", &processor->factory_mode, 1);
				printk("app factory mode %c\n", processor->factory_mode);
				send_string(cmd,sub_cmd,(char *)&processor->factory_mode,1);
				break;
			case FCT_GET_DEV_TYPE:
				nvram_config_get_factory("dev_type", &processor->dev_type, 16);
				printk("get factory dev_type %s\n", processor->dev_type);
				send_string(cmd,sub_cmd, (char *)processor->dev_type,strlen((char *)processor->dev_type));
				break;
			case FCT_GET_RESERVED_BUFF:
				nvram_config_get_factory("reserved_buff", &processor->reserved_buff[0], 50);
				printk("get factory reserved_buff %s\n", processor->reserved_buff);
				send_string(cmd,sub_cmd,(char *)processor->reserved_buff,strlen((char *)processor->reserved_buff));
				break;
			case FCT_GET_FWVERSION:
				uart_cmd[0] = 'V';
				uart_cmd[1] = processor->FW3085_Ver[1];
				uart_cmd[2] = processor->FW3085_Ver[2];
				uart_cmd[3] = processor->FW3085_Ver[3];
				uart_cmd[4] = '.';
				uart_cmd[5] = processor->TL8711_Ver[1];
				uart_cmd[6] = processor->TL8711_Ver[3];
				uart_cmd[7] = '.';
				uart_cmd[8] = processor->MCU_202_Ver[1];
				uart_cmd[9] = processor->MCU_202_Ver[3];
				printk("get FWversion: %s\n", uart_cmd);
				send_string(cmd,sub_cmd,(char *)uart_cmd,10);
				break;
		}
		break;
	case FCT_EVENT_POWEROFF:
		recv_is_ok(cmd,cmd,1);
		os_sleep(100);
		fct_processor->poweroff_flag=1;
		factory_poweroff();
		break;
	case FCT_EVENT_AGING:
		switch(sub_cmd) {
			case FCT_AGING_START:
				if(fct_processor->aging_dwork_flag==0){
					sys_wake_lock(FULL_WAKE_LOCK);
					fct_processor->aging_dwork_cnt=0;
					fct_processor->aging_dwork_loop_cnt=0;
					k_delayed_work_init(&fct_processor->aging_dwork, aging_dwork_cb);
					k_delayed_work_submit(&fct_processor->aging_dwork, K_MSEC(10*1000));
					processor->led_test = 1;
					led_test(2, 1);
					printk("blue open\n");
					fct_processor->aging_dwork_frist_start=1;
					fct_processor->aging_dwork_flag=1;
					recv_is_ok(cmd,sub_cmd,1);
					fct_processor->aging_finsh=0;
					ret=nvram_config_set_factory("aging_finsh",&fct_processor->aging_finsh,1);
					if(ret<0){
						printk("aging_finsh set fail !\r\n");
					}
					aging_set_charge_mode();
				}
				else recv_is_ok(cmd,sub_cmd,0);
				break;
			case FCT_AGING_STOP:
				if(fct_processor->aging_dwork_flag==1){
					sys_wake_unlock(FULL_WAKE_LOCK);
					k_delayed_work_cancel(&fct_processor->aging_dwork);
					fct_processor->aging_dwork_cnt=0;
					fct_processor->aging_dwork_loop_cnt=0;
					fct_processor->aging_dwork_flag=0;
					recv_is_ok(cmd,sub_cmd,1);
				}
				else recv_is_ok(cmd,sub_cmd,0);
				break;
			case FCT_AGING_GET:{
				uint8_t temp=fct_processor->aging_finsh;
				ret=nvram_config_get_factory("aging_finsh",&fct_processor->aging_finsh,1);
				if(ret<0){
					printk("aging_finsh get fail !\r\n");
					fct_processor->aging_finsh = temp;
				}
				recv_is_ok(cmd,sub_cmd,fct_processor->aging_finsh);
				break;
			}
			case FCT_AGING_SUCCEED:
				if(fct_processor->aging_dwork_flag==1){
					sys_wake_unlock(FULL_WAKE_LOCK);
					k_delayed_work_cancel(&fct_processor->aging_dwork);
					fct_processor->aging_dwork_cnt=0;
					fct_processor->aging_dwork_loop_cnt=0;
					fct_processor->aging_dwork_flag=0;
				}
				fct_processor->aging_finsh=1;
				ret=nvram_config_set_factory("aging_finsh",&fct_processor->aging_finsh,1);
				if(ret<0){
					printk("aging_finsh set fail !\r\n");
				}
				processor->charge_state=get_state_power();
				if(processor->charge_state!=2){//充电中
					processor->led_test = 1;
					led_test(4, 1);// 白灯常亮
				}else{
					processor->led_test = 0;
					led_test(4, 0);// 关闭所有灯
				}
				break;
			case FCT_AGING_FAIL:
				fct_processor->aging_finsh=0;
				ret=nvram_config_set_factory("aging_finsh",&fct_processor->aging_finsh,1);
				if(ret<0){
					printk("aging_finsh set fail !\r\n");
				}
				processor->charge_state=get_state_power();
				if(processor->charge_state==1){//充电中
					processor->led_test = 1;
					led_test(3, 1);// 橙灯常亮
				}else{
					processor->led_test = 0;
					led_test(4, 0);// 关闭所有灯
				}
				break;
			case FCT_AGING_SETTING:
				fct_processor->fct_continue_times=(uint8_t)(data_ptr[0]);
				recv_is_ok(cmd,sub_cmd,fct_processor->fct_continue_times);
				break;
			case FCT_AGING_CHARGE_SWITCH:
				fct_processor->charge_switch=0;
				set_charge_mode(0);
				recv_is_ok(cmd,sub_cmd,1);
				printk("charge_switch %d\n",fct_processor->charge_switch);
				break;
		}
		break;
	case FCT_EVENT_DIPKEY://无操作
		break;
	case FCT_EVENT_HW:
		switch(sub_cmd) {
			case FCT_HW_SET:
				processor->hw_dev= (uint8_t)(data_ptr[0]);
				nvram_config_set_factory("hw_dev",&processor->hw_dev,1);
				if(ret<0){
					printk("set hw_dev fail\n");
					recv_is_ok(cmd,sub_cmd,0);
				}
				else{
					printk("set hw_dev %c\n",processor->hw_dev);
					recv_is_ok(cmd,sub_cmd,1);
				}
				break;
			case FCT_HW_GET:
				nvram_config_get_factory("hw_dev",&processor->hw_dev,1);
				printk("get hw_dev %c\n",processor->hw_dev);
				send_string(cmd,sub_cmd,(char *)&processor->hw_dev,1);
				break;
		}
		break;
	case FCT_EVENT_BAT:
		processor->charge_state=get_state_power();
		processor->batt_level=bt_bas_get_battery_level();
		bat_temp[0]=processor->batt_level;
		bat_temp[1]=processor->charge_state;
		event_type_code_save(0xA0,0X14);
		send_string(cmd,sub_cmd,bat_temp,2);
		processor->charge_last_state=processor->charge_state;
		break;
	case FCT_EVENT_DEL_FILES:
		delete_record_file_txt();
		ret = delete_path();
		if(ret<0){
			printk("delete_path fail !\r\n");
			recv_is_ok(cmd,sub_cmd,0);
			break;
		}else{
			recv_is_ok(cmd,sub_cmd,1);
			printk("delete_path success !\r\n");
		}
		break;
	case FCT_EVENT_BLE_CMD:
		factory_send_data[0]=FCT_EVENT_BLE_CMD;
		factory_send_data[1]=sub_cmd;
		switch(sub_cmd){
			case FCT_BLE_CMD_03:
			if(!processor->usb_card_plugin){
				printk("len:%d\n\n\n",len);
				if(len==1){
					while(1){
						check_record_file_();
						printk("send1:%d\n\n",processor->num_file);
						ret=send_file_data(processor->record_file_toil,processor->num_file,(uint8_t*)&factory_send_data[2])+3;
						sus_send_factory_notify(factory_send_data,ret);
						num_send_file_num+=factory_send_data[2];
						printk("send2:%d,%d\n\n",num_send_file_num,factory_send_data[2]);
						if(factory_send_data[2]<0x0d){
							break;
						}
						else if(factory_send_data[2]==0x0d&&processor->num_file==num_send_file_num){
							break;
						}
					}
					event_type_code_save(0xA0,0X08);
					event_type_code_save(0xE3,processor->num_file);
				}
				else if(len==2&&data_ptr[0]<processor->num_file&&data_ptr[0]>=0){
					printk("send2\n\n");
					ret=send_one_file_data(processor->record_file_toil,data_ptr[0],(uint8_t*)&factory_send_data[1]);
					sus_send_factory_notify(factory_send_data,ret+2);
					event_type_code_save(0xA0,0X09);
				}
				else{
					printk("send3\n\n");
					factory_send_data[2]=0;
					sus_send_factory_notify(factory_send_data,3);
					event_type_code_save(0xA0,0X0A);
				}
			}
			else{
				factory_send_data[2]=0;
				sus_send_factory_notify(factory_send_data,3);
				event_type_code_save(0xA0,0X0A);
			}
			break;
			case FCT_BLE_CMD_04:
				if(len>6&&!processor->usb_card_plugin){
					ret=open_file_send_from_name(data_ptr+1,data_ptr[0]);
					if(ret){
						factory_send_data[2]=1;
						sys_wake_lock(FULL_WAKE_LOCK);
						event_type_code_save('U','7');//文件上传
					}
					else{
						factory_send_data[2]=0;
						event_type_code_save('E','7');//文件上传请求失败
					}
					printk("UPLOAD_FILE_INDEX 3\n\n");
					sus_send_factory_notify(factory_send_data,3);
				}
				else{
					factory_send_data[2]=0x00;
					sus_send_factory_notify(factory_send_data,3);
					event_type_code_save(0xA0,0X0B);
				}
			break;
		}
		break;
	}
}

#define FACTORY_MODE_STACK_SIZE		2048*4
#define FACTORY_MODE_PRIORITY 		11
void factory_mode_start(void){
	t_factory_processor*fct_processor= get_factory_struct();
	if (!srv_manager_check_service_is_actived("factory_modesrv")) {
		if (srv_manager_active_service("factory_modesrv")) {
			printk("factory service start ok");
			fct_processor->mode=1;
		} else {
			printk("factory service start failed");
			// fct_processor->mode=0;
		}
	}
}
void factory_mode_stop(void){ 
	struct app_msg msgs={0};
	msgs.type = MSG_EXIT_APP;
	send_async_msg("factory_modesrv", &msgs);
	// srv_manager_exit_service("factory_modesrv");
}
void sus_recv_ble_factory(uint8_t *pValue, uint16_t len){
	struct app_msg msg = {0};
	msg.type = MSG_FCT_EVENT;
	msg.cmd = pValue[0];
	msg.ptr = &pValue[1];
	msg.sender=len;
	send_async_msg("factory_modesrv", &msg);
	if(len>0){
		printk("\r\nble factory recv :");
		show_reg(pValue,len);
	}
}
static void factory_modesrv_main(void *p1, void *p2, void *p3)
{
	struct app_msg msg;
	int result = 0;
	t_media_processor *processor = get_processor_struct();
	t_factory_processor*fct_processor= get_factory_struct();
	fct_processor->fct_continue_times=72;//默认72次
	printk("factory_modesrv enter\n");
	fct_processor->mode=1;
	fct_processor->charge_switch=1;
	while (fct_processor->mode) {
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			printk("factory_modesrv: type %d\n", msg.type);
			switch (msg.type) {
			case MSG_FCT_EVENT:
				sys_wake_lock(FULL_WAKE_LOCK);
				factory_ble_mode_process(msg.cmd,msg.ptr,msg.sender);
				k_delayed_work_submit(&processor->user_dwork[STOP_BTSLEEP], K_MSEC(SLEEP_BT_TIME));
				if(processor->user_dwork_flag[STOP_BTSLEEP]==0){
					sys_wake_lock(PARTIAL_WAKE_LOCK);
					processor->user_dwork_flag[STOP_BTSLEEP]=1;
				}
				sys_wake_unlock(FULL_WAKE_LOCK);
				break;
			case MSG_FCT_CHARGR_MODE:
				sys_wake_lock(FULL_WAKE_LOCK);
				// if(fct_processor->aging_finsh==1||fct_processor->aging_dwork_flag==1){
				if(fct_processor->charge_switch==1){
					set_charge_mode(1);
				}
				// }
				sys_wake_unlock(FULL_WAKE_LOCK);
				break;
			case MSG_EXIT_APP:
				fct_processor->mode=0;
				break;
			
			default:
				break;
			}
			if (msg.callback) {
				msg.callback(&msg, result, NULL);
			}
		}
		if(fct_processor->mode){
			thread_timer_handle_expired();
		}
	}
	printk("factory_modesrv quit\n");
	srv_manager_exit_service("factory_modesrv");
}



static char __aligned(ARCH_STACK_PTR_ALIGN) factory_modesrv_stack[FACTORY_MODE_STACK_SIZE];
SERVICE_DEFINE(factory_modesrv, factory_modesrv_stack, FACTORY_MODE_STACK_SIZE,
		FACTORY_MODE_PRIORITY, BACKGROUND_APP, NULL, NULL, NULL,
		factory_modesrv_main);
