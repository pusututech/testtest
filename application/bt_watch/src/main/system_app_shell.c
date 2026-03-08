/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief system app shell.
 */
#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <shell/shell.h>
#include <stdlib.h>
#include "system_app.h"
#include "sys_wakelock.h"
	
#ifdef CONFIG_USERAPP
#include <userapp.h>
#include "noise_cancel.h"
#include "sus.h"
#include "factory_mode.h"
#endif
#ifdef CONFIG_AUDIO_APP
#include "audio_app.h"
#ifdef CONFIG_BT_CALL_APP
#include "btcall.h"
#endif

#endif
#ifdef CONFIG_PROPERTY
#include <property_manager.h>
#endif
#ifdef CONFIG_PLAYTTS
#include "tts_manager.h"
#endif
#ifdef CONFIG_BT_MANAGER
#include "bt_manager.h"
#endif

#ifdef CONFIG_MONKEY_TEST
#include<system_monkey_test.h>
#endif

#ifdef CONFIG_SHELL
static int shell_input_key_event(const struct shell *shell, size_t argc, char *argv[])
{
	if (argv[1] != NULL) {
		uint32_t key_event;
		key_event = strtoul(argv[1], (char **) NULL, 0);
		sys_event_report_input(key_event);
	}
	return 0;
}
#ifdef CONFIG_MONKEY_TEST
static int shell_monkey_event(const struct shell *shell, size_t argc, char *argv[])
{
	int len = strlen(argv[1]);

	if (!strncmp(argv[1], "start", len)) {
		if (argv[2] != NULL) {
			system_monkey_test_start(strtoul(argv[2], (char **) NULL, 0));
		} else {
			system_monkey_test_start(100);
		}
	} else if(!strncmp(argv[1], "stop", len)){
		system_monkey_test_stop();
	}

	return 0;
}
#endif
static int shell_set_config(const struct shell *shell, size_t argc, char *argv[])
{
#ifdef CONFIG_PROPERTY
	int ret = 0;

	if (argc < 2) {
		ret = property_set(argv[1], argv[1], 0);
	} else {
		ret = property_set(argv[1], argv[2], strlen(argv[2]));
	}

	if (ret < 0) {
		ret = -1;
	} else {
		property_flush(NULL);
	}
#endif

	SYS_LOG_INF("set config %s : %s ok\n", argv[1], argv[2]);
	return 0;
}

static int shell_dump_bt_info(const struct shell *shell, size_t argc, char *argv[])
{
#ifdef CONFIG_BT_MANAGER
	bt_manager_dump_info();
#endif
	return 0;
}

#ifdef CONFIG_RECORD_APP
extern void recorder_sample_rate_set(uint8_t sample_rate_kh);
static int shell_set_record_sample_rate(const struct shell *shell, size_t argc, char *argv[])
{
	if (argv[1] != NULL) {
		recorder_sample_rate_set(atoi(argv[1]));
	}
	return 0;
}
#endif
#ifdef CONFIG_UI_MANAGER
	static int shell_dump_uistack(const struct shell *shell, size_t argc, char *argv[])
	{
		//app_ui_stack_dump();
		return 0;
	}
#endif /*CONFIG_UI_MANAGER*/
#ifdef CONFIG_USERAPP
#include "user_app_led.h"
extern void send_data_to_app(uint8_t *data, uint16_t length);
extern int nvram_config_set_factory(const char *name, const void *data, int len);
extern int nvram_config_get_factory(const char *name, void *data, int max_len);
extern int nvram_config_set(const char *name, const void *data, int len);
extern void led_test(uint8_t color,uint8_t mode);
extern void ver_send(void);
extern void uart_test(uint8_t *buf, int len);
extern int delete_path(void);
extern int delete_record_file_txt(void);
extern void factory_poweroff(void);
extern void WIFI_RF_OFF(void);
extern void WIFI_RF_ON(void);
extern void set_202_power_onoff(char in);
extern struct factory_processor* get_factory_struct(void);
static uint8_t uart_cmd[11];
static uint8_t bt_mac[12+1];
static uint8_t bt_name[32+1];
static uint8_t _type_buff[16+1];
static uint8_t _reserved_buff[50+1];
// static uint8_t bqb_falg;
#include <spi/spi_context.h>
static struct spi_config spi_send_config={
    .frequency = 3000000,
    .operation = SPI_WORD_SET(8)|SPI_OP_MODE_MASTER|SPI_HOLD_ON_CS|SPI_MODE_CPHA|SPI_MODE_CPOL,//SPI_MODE_CPOL=0,SPI_MODE_CPOA=0,SPI_LINES_SINGLE不需要去修改
    .slave = 0,
    .cs = NULL,
};
static struct spi_dt_spec spi_send_spec={0};
static char test_spi_buffer[1024];//SPIbuffer数据暂存区
static struct spi_buf spi_send_buf[1]={
    // .buf = &ta202_record_spi_buffer,
    // .len = TA202_RECORD_SPI_BUF_LEN,
    {
        .buf = &test_spi_buffer,
        .len = sizeof(test_spi_buffer),
    },
};
static struct spi_buf_set spi_send_buf_set={
    .buffers = &spi_send_buf[0],
    .count = 1,
};

static int ret=-1;
	static int shell_nc(const struct shell *shell, size_t argc, char *argv[])
	{
		t_media_processor *processor = get_processor_struct();
		t_factory_processor*fct_processor= get_factory_struct();
		if(!strcmp(argv[1], "lock")){
			sys_wake_lock(FULL_WAKE_LOCK);
		}else if(!strcmp(argv[1], "unlock")){
			sys_wake_unlock(FULL_WAKE_LOCK);
		}else if(!strcmp(argv[1], "bt")){
			if(!strcmp(argv[2], "sendopen")) {//测试长发送55AA
				processor->report_ble_test=1;
			}else if (!strcmp(argv[2], "sendclose")){
				processor->report_ble_test=0;
			}else if (!strcmp(argv[2], "setmac:")){
				memset(bt_mac,0,13);
				memcpy(bt_mac,&argv[3][0],strlen(argv[3]));
				printk("app userapp set mac %s\n",bt_mac);
				nvram_config_set_factory("BT_MAC",bt_mac,12);
				memset(bt_name,0,33);
				// sprintf(bt_name, "ARP301_%s",bt_mac);
				//#ifdef CONFIG_DJ_CUSTOMER
				//sprintf(bt_name, "Leadeep-%s",&bt_mac[8]);
				//#else
				sprintf(bt_name, "AI Note-%s",&bt_mac[8]);
				//#endif
				printk("app userapp set lename %s\n",bt_name);
				nvram_config_set_factory("BT_LE_NAME",bt_name,32);

			}else if (!strcmp(argv[2], "getmac")){
				nvram_config_get_factory("BT_MAC",bt_mac,12);
				printk("app userapp get mac %s\n",bt_mac);
				
				nvram_config_get_factory("BT_LE_NAME",bt_name,32);
				printk("app userapp get lename %s\n",bt_name);
			}else if (!strcmp(argv[2], "setname:")){
				memset(bt_name,0,33);
				memcpy(bt_name,&argv[3][0],strlen(argv[3]));
				printk("app userapp set name %s\n",bt_name);
				nvram_config_set_factory("BT_NAME",bt_name,32);
			}else if (!strcmp(argv[2], "getname")){
				nvram_config_get_factory("BT_NAME",bt_name,32);
				printk("app userapp get name %s\n",bt_name);
			}else if (!strcmp(argv[2], "setlename:")){
				memset(bt_name,0,33);
				memcpy(bt_name,&argv[3][0],strlen(argv[3]));
				printk("app userapp set lename %s\n",bt_name);
				nvram_config_set_factory("BT_LE_NAME",bt_name,32);
			}else if (!strcmp(argv[2], "getlename")){
				nvram_config_get_factory("BT_LE_NAME",bt_name,32);
				printk("app userapp get lename %s\n",bt_name);
			}else if (!strcmp(argv[2], "closeadv")){
				printk("app userapp close adv\n");
				bt_manager_ble_adv_stop();
			}else if (!strcmp(argv[2], "openadv")){
				printk("app userapp open adv\n");
				bt_manager_ble_adv_start();
			}
		}else if(!strcmp(argv[1], "test")){
			if(!strcmp(argv[2], "start")) {
				// fs_unlink("/SD:/record/factory_test.asr");
				// fs_unlink("/SD:/record/factory_test.txt");
				uart_cmd[0]=0x01;uart_cmd[1]=0x46;uart_cmd[2]=0x50;//5小时
				processor->user_mode=2;
				send_data_to_app(uart_cmd,3);
			}else if (!strcmp(argv[2], "stop")){
				uart_cmd[0]=0x02;uart_cmd[1]=0x00;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "delete")){
				delete_file(processor->record_file_toil,processor->num_file-1);
			}else if (!strcmp(argv[2], "202send")){
				uart_cmd[0]=0x0d;uart_cmd[1]=0x10;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "202nosend")){
				uart_cmd[0]=0x0d;uart_cmd[1]=0x01;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "3085send")){
				uart_cmd[0]=0x0d;uart_cmd[1]=0x11;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "udiskopen")){
				uart_cmd[0]=0xe4;uart_cmd[1]=0x01;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "udiskclose")){
				uart_cmd[0]=0xe4;uart_cmd[1]=0x00;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "wifiopen")){
				uart_cmd[0]=0xf3;uart_cmd[1]=0x01;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "wificlose")){
				uart_cmd[0]=0xf3;uart_cmd[1]=0x00;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "gain")){
			}else if (!strcmp(argv[2], "anten_ble_open")){
				// SET_GPIO_HIGH(dev_rf_sw);
				// WIFI_RF_OFF();
				// do {SET_GPIO_HIGH(dev_rf_sw);} while (0);
				// printk("app userapp set anten_ble_open\n");
			}else if (!strcmp(argv[2], "anten_wifi_open")){
				// SET_GPIO_LOW(dev_rf_sw);
				// WIFI_RF_ON();
				// do {SET_GPIO_LOW(dev_rf_sw);} while (0);
				// printk("app userapp set anten_wifi_open\n");
			}else if (!strcmp(argv[2], "udiskclear")){
				uart_cmd[0]=0xe9;uart_cmd[1]=0xff;
				send_data_to_app(uart_cmd,2);
			}else if (!strcmp(argv[2], "getanten")){
				do {ret=GET_GPIO_STATE(21);} while (0);
				printk("app userapp get anten:%d\n", ret);
			}
		}else if(!strcmp(argv[1], "factory")){
			if(!strcmp(argv[2], "clientID&SN:")) {
				memcpy(&processor->manufacturer_data[0],&argv[3][0],24);
				ret=nvram_config_set_factory("ad_manufacturer_data",&processor->manufacturer_data,24);
				if(ret<0){
					printk("app userapp set factory clientID&SN fail\n");
				}
			}else if (!strcmp(argv[2], "mode:")){
				processor->factory_mode=(uint8_t)(argv[3][0]);
				ret=nvram_config_set_factory("factory_mode",&processor->factory_mode,1);
				if(ret<0){
					printk("app userapp set factory mode fail\n");
				}
				// if(processor->factory_mode=='1'){
				// 	factory_set();
				// }
			}else if (!strcmp(argv[2], "reboot")){
				sys_pm_reboot(0xfa);
			}else if (!strcmp(argv[2], "resetfactory")){
				delete_path();
				delete_record_file_txt();
				printk("app userapp reset factory ok\n");
			}else if (!strcmp(argv[2], "bqb")){
				// bqb_falg='2';
				// ret = nvram_config_set("BT_BQB_MODE", &bqb_falg,  1);
				// if(ret < 0 ){
				// 	shell_print(shell, "nvram set: BT_BQB_MODE=%c fail\n",  bqb_falg);
				// }else{
				// 	shell_print(shell, "nvram set: BT_BQB_MODE=%c ok\n", bqb_falg);
				// }
				sys_pm_reboot(0xa0);
			}else if (!strcmp(argv[2], "dev_type")){
				memset(_type_buff,0,17);
				memcpy(&_type_buff[0],&argv[3][0],strlen(argv[3]));
				memcpy(&processor->dev_type[0],&_type_buff[0],17);
				ret=nvram_config_set_factory("dev_type",&processor->dev_type,16);
				if(ret<0){
					printk("app userapp set dev_type fail\n");
				}
			}else if (!strcmp(argv[2], "reserved_buff")){
				memset(_reserved_buff,0,51);
				memcpy(&_reserved_buff[0],&argv[3][0],strlen(argv[3]));
				memcpy(&processor->reserved_buff[0],&_reserved_buff[0],51);
				ret=nvram_config_set_factory("reserved_buff",&processor->reserved_buff,50);
				if(ret<0){
					printk("app userapp set reserved_buff fail\n");
				}
			}else if (!strcmp(argv[2], "bqb_br")){
				// bqb_falg='1';
				// ret = nvram_config_set("BT_BQB_MODE", &bqb_falg,  1);
				// if(ret < 0 ){
				// 	shell_print(shell, "nvram set: BT_BQB_MODE=%c fail\n",  bqb_falg);
				// }else{
				// 	shell_print(shell, "nvram set: BT_BQB_MODE=%c ok\n", bqb_falg);
				// }
				sys_pm_reboot(0xa1);
			}
		}else if(!strcmp(argv[1], "open")){
			if(!strcmp(argv[2], "led")) {
				processor->led_test=1;
				led_test(4,1);
				printk("led open\n");
			}else if (!strcmp(argv[2], "red")){
				led_test(0,1);
				printk("red open\n");
			}else if (!strcmp(argv[2], "green")){
				led_test(1,1);
				printk("green open\n");
			}else if (!strcmp(argv[2], "blue")){
				led_test(2,1);
				printk("blue open\n");
			}else if (!strcmp(argv[2], "motor")){
				SET_GPIO_HIGH(dev_motor);
				printk("motor open\n");
			}else if (!strcmp(argv[2], "white")){

				// WHITE_set(atoi(argv[3]),atoi(argv[4]),atoi(argv[5]));
				// printk("white set %d ,%d ,%d\n",atoi(argv[3]),atoi(argv[4]),atoi(argv[5]));
			}else if (!strcmp(argv[2], "spiclk")){
				printk("argc=%d\n",argc);
				if(argc>=4){
					spi_send_config.frequency=1000000*atoi(argv[3]);
				}else{
					spi_send_config.frequency=3000000;
				}
				for(int i=0;i<sizeof(test_spi_buffer);i++){
					test_spi_buffer[i]=i;
				}
				spi_send_spec.bus=device_get_binding(CONFIG_SPI_3_NAME);
				spi_send_spec.config=spi_send_config;
				spi_transceive_dt(&spi_send_spec,&spi_send_buf_set,NULL);
			}else if (!strcmp(argv[2], "206power")){
				printk("argc=%d\n",argc);
				if(argc>=4){
					set_202_power_onoff(atoi(argv[3]));
				}
			}
		}else if(!strcmp(argv[1], "close")){
			if(!strcmp(argv[2], "led")) {
				processor->led_test=0;
				led_test(4,0);
				printk("led close\n");
			}else if (!strcmp(argv[2], "red")){
				led_test(0,0);
				printk("red close\n");
			}else if (!strcmp(argv[2], "green")){
				led_test(1,0);
				printk("green close\n");
			}else if (!strcmp(argv[2], "blue")){
				led_test(2,0);
				printk("blue close\n");
			}else if (!strcmp(argv[2], "motor")){
				SET_GPIO_LOW(dev_motor);
				printk("motor close\n");
			}
		}else if(!strcmp(argv[1], "get")){
			if(!strcmp(argv[2], "clientID&SN")) {
				nvram_config_get_factory("ad_manufacturer_data",&processor->manufacturer_data,24);
				printk("get factory clientID&SN %s\n",processor->manufacturer_data);
			}else if(!strcmp(argv[2], "mode")) {
				nvram_config_get_factory("factory_mode",&processor->factory_mode,1);
				printk("app factory mode %c\n",processor->factory_mode);
			}else if(!strcmp(argv[2], "dev_type")) {
				nvram_config_get_factory("dev_type",&processor->dev_type,16);
				printk("get factory dev_type %s\n",processor->dev_type);
			}else if(!strcmp(argv[2], "reserved_buff")) {
				nvram_config_get_factory("reserved_buff",&processor->reserved_buff[0],50);
				printk("get factory reserved_buff %s\n",processor->reserved_buff);
			}else if(!strcmp(argv[2], "FWversion")) {//获取版本号
				uart_cmd[0]='V';
				uart_cmd[1]=processor->FW3085_Ver[1];
				uart_cmd[2]=processor->FW3085_Ver[2];
				uart_cmd[3]=processor->FW3085_Ver[3];
				uart_cmd[4]='.';
				uart_cmd[5]=processor->TL8711_Ver[1];
				uart_cmd[6]=processor->TL8711_Ver[3];
				uart_cmd[7]='.';
				uart_cmd[8]=processor->MCU_202_Ver[1];
				uart_cmd[9]=processor->MCU_202_Ver[3];
				printk("get FWversion: %s\n",uart_cmd);
			}
		}else if(!strcmp(argv[1], "poweroff")){
			printk("power off factory\n");
			os_sleep(100);
			fct_processor->poweroff_flag=1;
			factory_poweroff();
		}else if(!strcmp(argv[1], "hw")){
			if(!strcmp(argv[2], "devset")) {
				processor->hw_dev=(uint8_t)(argv[3][0]);
				ret=nvram_config_set_factory("hw_dev",&processor->hw_dev,1);
				if(ret<0){
					printk("set hw_dev fail\n");
				}
				else{
					printk("set hw_dev %c\n",processor->hw_dev);
				}
			}else if(!strcmp(argv[2], "devget")) {
				nvram_config_get_factory("hw_dev",&processor->hw_dev,1);
				printk("get hw_dev %c\n",processor->hw_dev);
			}
		}else if(!strcmp(argv[1], "3089test")){
			printk("argc=%d\n",argc);
			if(argc>=4){
				if(!strcmp(argv[3], "1")){
					SET_GPIO_HIGH(atoi(argv[2]));
				}else if(!strcmp(argv[3], "0")){
					SET_GPIO_LOW(atoi(argv[2]));
				}
			}
			
		}
		return 0;
	}
#endif

#ifdef CONFIG_AUDIO_APP
	void test_function(void);
	static int shell_audio_test(const struct shell *shell, size_t argc, char *argv[])
	{
		if (!strcmp(argv[1], "record")) {
			if (!strcmp(argv[2], "start")) {
				record_start();
				printk("pcm_recorder_start\n");
			} else if (!strcmp(argv[2], "stop")) {
				record_stop();
				printk("pcm_recorder_stop\n");
			} else if (!strcmp(argv[2], "resume")) {
				record_resume();
				printk("pcm_recorder_resume\n");
			} else if (!strcmp(argv[2], "close")) {
				record_close();
				printk("pcm_recorder_close\n");
			}
			
		} else if (!strcmp(argv[1], "play")) {
			if (!strcmp(argv[2], "start")) {
				play_start();
				printk("pcm_player_play\n");
			} else if (!strcmp(argv[2], "stop")) {
				play_stop();
				printk("pcm_player_stop\n");
			}
		} else if (!strcmp(argv[1], "micbypass")) {
			if (!strcmp(argv[2], "start")) {
				mic_bypass_start();
				printk("mic_bypass_start\n");
			} else if (!strcmp(argv[2], "stop")) {
				mic_bypass_stop();
				printk("mic_bypass_stop\n");
			}
		}else if (!strcmp(argv[1], "system")) {
			if (!strcmp(argv[2], "btclose")) {
				bt_manager_deinit();
	
			} else if (!strcmp(argv[2], "btopen")) {
				bt_manager_init();
	
			} else if (!strcmp(argv[2], "lock")) {
				sys_wake_lock(PARTIAL_WAKE_LOCK);
				printk("lock ok\r\n");
	
			} else if (!strcmp(argv[2], "unlock")) {
				sys_wake_unlock(PARTIAL_WAKE_LOCK);
				printk("unlock ok\r\n");
			}
		}
		
		return 0;
	}
#endif
SHELL_STATIC_SUBCMD_SET_CREATE(acts_app_cmds,
	SHELL_CMD(set_config, NULL, "set system config", shell_set_config),
	SHELL_CMD(input, NULL, "input key event", shell_input_key_event),
#ifdef CONFIG_MONKEY_TEST
	SHELL_CMD(monkey, NULL, "monkey test ", shell_monkey_event),
#endif
	SHELL_CMD(btinfo, NULL, "dump bt info", shell_dump_bt_info),
#ifdef CONFIG_UI_MANAGER
		SHELL_CMD(uistack, NULL, "dump ui stack", shell_dump_uistack),
#endif
#ifdef CONFIG_USERAPP
		SHELL_CMD(userapp, NULL, "noise cancel cmd", shell_nc),
#endif
#ifdef CONFIG_AUDIO_APP
		SHELL_CMD(audio_app, NULL, "audio app cmd", shell_audio_test),
#endif
	SHELL_SUBCMD_SET_END
);

static int cmd_acts_app(const struct shell *shell, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_help(shell);
		return SHELL_CMD_HELP_PRINTED;
	}

	shell_error(shell, "%s unknown parameter: %s", argv[0], argv[1]);

	return -EINVAL;
}

SHELL_CMD_REGISTER(app, &acts_app_cmds, "Application shell commands", cmd_acts_app);
#endif
