/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system app main
 */
#include <mem_manager.h>
#include <msg_manager.h>
#include <fw_version.h>
#include <sys_event.h>
#include "app_switch.h"
#include "app_ui.h"
#include <hotplug_manager.h>
#include <input_manager.h>
#include <thread_timer.h>
#include <stream.h>
#include <property_manager.h>
#include <fs_manager.h>
#include <usb/usb_device.h>
#include <usb/class/usb_msc.h>
#include <soc.h>
#ifdef CONFIG_UI_MANAGER
#include <ui_manager.h>
#endif
#include <sys_wakelock.h>
#include <drivers/usb/usb_phy.h>

#ifdef CONFIG_DVFS
#include <dvfs.h>
#endif

#ifdef CONFIG_PLAYTTS
#include "tts_manager.h"
#endif

#ifdef CONFIG_TOOL
#include "tool_app.h"
#endif

#ifdef CONFIG_BLUETOOTH
#include <bt_manager.h>
#endif

#include "card_reader.h"
#ifdef CONFIG_USERAPP
#include <noise_cancel.h>
#include "drivers/power_supply.h"
#endif

struct cardreader_app_t {
	struct thread_timer monitor_timer;
	u32_t card_plugin:1;
	u32_t card_write_flag:1;
	u32_t card_state_change_cnt:8;
};
static bool card_read_init_ok;

static void card_reader_moditor_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct cardreader_app_t *card_reader = (struct cardreader_app_t *)expiry_fn_arg;
	/**stub mode */
	if (usb_mass_storage_stub_mode()) {
		struct app_msg  msg = {0};
		msg.type = MSG_HOTPLUG_EVENT;
		msg.cmd = HOTPLUG_USB_STUB;
		msg.value = HOTPLUG_IN;
		send_async_msg("main", &msg);
	}

	if (!usb_hotplug_device_mode() || usb_mass_storage_ejected()) {
		struct app_msg  msg = {0};
		msg.type = MSG_HOTPLUG_EVENT;
		msg.cmd = HOTPLUG_USB_DEVICE;
		msg.value = HOTPLUG_OUT;
		send_async_msg("main", &msg);
	}

	if (usb_mass_storage_working()) {
		card_reader->card_write_flag = 1;
		card_reader->card_state_change_cnt = 0;
#ifdef CONFIG_UI_MANAGER
		card_reader_show_storage_working();
#endif
	} else {
		card_reader->card_state_change_cnt ++;
		if(card_reader->card_state_change_cnt >= 5) {
			card_reader->card_state_change_cnt = 0;
			card_reader->card_write_flag = 0;
			if(card_reader->card_plugin) {
#ifdef CONFIG_UI_MANAGER
				card_reader_show_card_plugin();
#endif
			}
		}
	}
}

int card_reader_init(void);
struct cardreader_app_t *card_reader_monitor = NULL;

static void card_reader_init_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	if(usb_hotplug_get_otgstate()==OTG_STATE_B_PERIPHERAL) {
#ifdef CONFIG_UI_MANAGER
		card_reader_view_init();
#endif
		if (!card_reader_init()) {
			card_reader_monitor = app_mem_malloc(sizeof(struct cardreader_app_t));
			if (!card_reader_monitor) {
				return ;
			}
			card_read_init_ok = true;
#ifdef CONFIG_THREAD_TIMER
			thread_timer_init(&card_reader_monitor->monitor_timer, card_reader_moditor_handle, card_reader_monitor);
			thread_timer_start(&card_reader_monitor->monitor_timer, 400, 400);
#endif
		}
	} else {
		struct app_msg  msg = {0};
		msg.type = MSG_HOTPLUG_EVENT;
		msg.cmd = HOTPLUG_USB_DEVICE;
		msg.value = HOTPLUG_OUT;
		send_async_msg("main", &msg);
	}
}

#ifdef CONFIG_USB_MASS_STORAGE
#define PAGE_SIZE	CONFIG_MASS_STORAGE_BUF_SIZE
static u8_t data_buf[PAGE_SIZE*2] __aligned(4) ;
#endif

int card_reader_init(void)
{
#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
	dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "card_reader");
#endif

#ifdef CONFIG_FS_MANAGER
	fs_manager_disk_uninit(CONFIG_APP_FAT_DISK);
#endif

#ifdef CONFIG_HOTPLUG
#ifdef CONFIG_USB_MASS_STORAGE
	usb_disable();
	usb_phy_enter_b_idle();
	usb_phy_init();
	usb_mass_storage_init(NULL, data_buf, PAGE_SIZE*2);
#endif

#ifdef CONFIG_FS_MANAGER
	fs_manager_sdcard_enter_high_speed();
#endif
#endif
	return 0;
}

int card_reader_deinit(void)
{
#ifdef CONFIG_USB_MASS_STORAGE
	usb_mass_storage_exit();
#endif

#ifdef CONFIG_FS_MANAGER
	fs_manager_disk_init(CONFIG_APP_FAT_DISK);
#endif

#ifdef CONFIG_FS_MANAGER
	fs_manager_sdcard_exit_high_speed();
#endif

#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
	dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "card_reader");
#endif
	return 0;
}
uint8_t card_reader_send[2];
void card_reader_view_send(uint8_t in)
{
	card_reader_send[0] = 0x21;
	card_reader_send[1] = in;
	sus_notify(card_reader_send,2);
}

int card_reader_mode_check(void)
{
	struct app_msg msg = {0};
	int result = 0;
	int res = 0;
	bool terminaltion = false;
	bool exit_by_stub = false;
	struct cardreader_app_t *card_reader = NULL;

	if (!usb_hotplug_device_mode()) {
		return 0;
	}

	card_reader = app_mem_malloc(sizeof(struct cardreader_app_t));
	if (!card_reader) {
		return -ENOMEM;
	}
	if (usb_hotplug_get_otgstate()==OTG_STATE_B_PERIPHERAL) {
#ifdef CONFIG_UI_MANAGER
		card_reader_view_init();
#endif
		if (!card_reader_init()) {
			card_read_init_ok = true;
		}
#ifdef CONFIG_THREAD_TIMER
		thread_timer_init(&card_reader->monitor_timer, card_reader_moditor_handle, card_reader);
		thread_timer_start(&card_reader->monitor_timer, 400, 400);
#endif
	} else if (usb_hotplug_get_otgstate()==OTG_STATE_B_WAIT_ACON){
#ifdef CONFIG_THREAD_TIMER
		thread_timer_init(&card_reader->monitor_timer, card_reader_init_handle, card_reader);
		thread_timer_start(&card_reader->monitor_timer, 1000, 0);
#endif
	}

#ifdef CONFIG_SYS_WAKELOCK
	sys_wake_lock(FULL_WAKE_LOCK);
#endif

#ifdef CONFIG_HOTPLUG
	if (hotplug_manager_get_state(HOTPLUG_SDCARD) == HOTPLUG_IN) {
		card_reader->card_plugin = 1;
	}
#endif
#ifdef CONFIG_USERAPP
	t_media_processor *processor = get_processor_struct();
	printk("userapp card_reader_init\n");
#endif

	while (!terminaltion) {
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			printk("card_reader_mode_check receive_msg: %d,%d\r\n",msg.type,msg.value);
			switch (msg.type) {
            case MSG_KEY_INPUT:{
				struct app_msg msg_s={0};
				msg_s.type= MSG_APP_MESSAGE_START,
				msg_s.cmd = MSG_APP_MESSAGE_START,
				msg_s.value = msg.value;
				send_async_msg("userapp", &msg_s);
			}
				// if (msg.value == (KEY_POWER | KEY_TYPE_SHORT_UP)
				// 	|| msg.value == (KEY_MENU | KEY_TYPE_SHORT_UP)) {
				// 	if (!card_reader_monitor->card_write_flag) {
				// 		terminaltion = true;
				// 	}
				// }
				break;
			case MSG_BAT_CHARGE_EVENT:
			{
				if ((msg.cmd == BAT_CHG_EVENT_DC5V_IN)
					|| (msg.cmd == BAT_CHG_EVENT_DC5V_OUT)) {
					send_async_msg(APP_ID_USERAPP, &msg);
				}
			}
		#ifdef CONFIG_UI_MANAGER
			case MSG_UI_EVENT:
				//ui_message_dispatch(msg.sender, msg.cmd, msg.value);
               	break;
		#endif
		#ifdef CONFIG_PLAYTTS
			case MSG_TTS_EVENT:
				if (msg.cmd == TTS_EVENT_START_PLAY) {
					tts_manager_play_process();
				}
				break;
		#endif
			case MSG_HOTPLUG_EVENT:
				if (msg.value == HOTPLUG_OUT) {
					switch (msg.cmd) {
						case HOTPLUG_USB_DEVICE:
							terminaltion = true;
							break;
						case HOTPLUG_SDCARD:
						#ifdef CONFIG_USB_MASS_STORAGE
                           usb_mass_storage_remove_lun();
                  		#endif
						#ifdef CONFIG_SEG_LED_MANAGER
							if (card_read_init_ok) {
								seg_led_display_icon(SLED_SD, false);
							}
						#endif
							card_reader->card_plugin = 0;
							break;
					}
				} else if (msg.value == HOTPLUG_IN) {
					if (msg.cmd == HOTPLUG_SDCARD) {
					#ifdef CONFIG_SEG_LED_MANAGER
						if (card_read_init_ok) {
							seg_led_display_icon(SLED_SD, true);
						}
					#endif
					#ifdef CONFIG_USB_MASS_STORAGE
						usb_mass_storage_add_lun(MSC_DISK_SD);
					#endif
						card_reader->card_plugin = 1;
					} else if (msg.cmd == HOTPLUG_USB_STUB) {
						terminaltion = true;
						app_switch_remove_app(APP_ID_USOUND);
						exit_by_stub = true;
					}
				}
				break;
			default:
				SYS_LOG_ERR("error type: 0x%x! \n", msg.type);
				continue;
			}
			if (msg.callback != NULL)
				msg.callback(&msg, result, NULL);
		}
		thread_timer_handle_expired();
	}

	if (card_read_init_ok) {
		card_reader_deinit();
	}

	thread_timer_stop(&card_reader->monitor_timer);
	if (card_reader_monitor) {
		thread_timer_stop(&card_reader_monitor->monitor_timer);
	}
#ifdef CONFIG_UI_MANAGER
	card_reader_view_deinit();
#endif

	app_mem_free(card_reader);


#if defined(CONFIG_TOOL) && defined(CONFIG_STUB_USB)
	/* not init bt manager when connected att */
	if (exit_by_stub && tool_init() == STUB_PC_TOOL_ATT_MODE) {
		res = NO_NEED_INIT_BT;
	}
#endif
#ifdef CONFIG_USERAPP
	processor->usb_card_plugin=0;
	printk("userapp card_reader_deinit\n");
	card_reader_view_send(processor->usb_card_plugin);
#endif
#ifdef CONFIG_SYS_WAKELOCK
	sys_wake_unlock(FULL_WAKE_LOCK);
#endif

	return res;

}

// #define OTA_FILE_STACK_SIZE		2048
// #define OTA_FILE_PRIORITY 		11
// void card_read_start(void){
// 	t_media_processor *processor = get_processor_struct();
// 	if (!srv_manager_check_service_is_actived("user_otasrv")) {
// 		if (srv_manager_active_service("user_otasrv")) {
// 			SYS_LOG_DBG("ota service start ok");
// 			processor->quit_mode=0;
// 		} else {
// 			SYS_LOG_ERR("ota service start failed");
// 			processor->quit_mode=1;
// 		}
// 	}
// }
// void ota_file_stop(void){ 
// 	struct app_msg msgs={0};
// 	msgs.type = MSG_EXIT_APP;
// 	send_async_msg("user_otasrv", &msgs);
// 	// srv_manager_exit_service("user_otasrv");
// }
// extern 	void close_stream(io_stream_t stream);
// extern int calculate_file_md5(const char *filename, uint8_t result[16]);
// static void user_otasrv_main(void *p1, void *p2, void *p3)
// {
// 	t_media_processor *processor = get_processor_struct();
// 	struct app_msg msg;
// 	int ret=0;
// 	uint8_t susdata[2];
// 	uint8_t md5[16];
// 	printk("user_otasrv enter\n");
// 	while (!processor->quit_mode) {
// 		if (receive_msg(&msg, thread_timer_next_timeout())) {
// 			int result = 0;
// 			switch (msg.type) {
// 			case MSG_OTA_FLIE://ota接受

// 				if(processor->ota_file_stream!=NULL)
// 				{
// 					ret = stream_write(processor->ota_file_stream, msg.ptr, msg.sender);
// 					if(ret  <= 0){
// 						os_sleep(1);
// 					}
// 					else if(ret>0){
// 						// printk("ota:%d\n",ret);
// 					}
// 				}
// 				break;
// 			case MSG_OTA_FILE_STOP:
// 				printk("recv md5 :");
// 				show_reg(msg.ptr,16);
// 				printk("\n");
// 				if(processor->ota_file_stream){
// 					close_stream(processor->ota_file_stream);
// 					printk("ota file stop\n");
// 					processor->ota_file_stream=NULL;
// 				}
// 				printk("fs_ota_md5_flag:%d\n",processor->fs_ota_md5_flag);
// 				if(processor->fs_ota_md5_flag==1){
// 					ret=calculate_file_md5(OTA_202_SPI_FILE_PATH,md5);
// 					processor->fs_ota_md5_flag=0;
// 				}else if(processor->fs_ota_md5_flag==2){
// 					ret=calculate_file_md5(OTA_3085_SPI_FILE_PATH,md5);
// 					processor->fs_ota_md5_flag=0;
// 				}else if(processor->fs_ota_md5_flag==3){
// 					ret=calculate_file_md5(OTA_202_BOOT_FILE_PATH,md5);
// 					processor->fs_ota_md5_flag=0;
// 				}else if(processor->fs_ota_md5_flag==4){
// 					ret=calculate_file_md5(OTA_TRL_FILE_PATH,md5);
// 					processor->fs_ota_md5_flag=0;
// 				}
// 				else susdata[1]=3;//效验失败
// 				printk("calculate md5 :");
// 				show_reg(md5,16);
// 				printk("\n");
// 				if(ret==0){
// 					if(strncmp(&md5[0],msg.ptr, 16)==0){//效验成功
// 						susdata[1]=2;
// 					}else{
// 						susdata[1]=3;
// 					}
// 				}
// 				else{
// 					susdata[1]=3;//效验失败
// 				}
// 				susdata[0]=WRITE_OTA_FILE;
// 				if(susdata[1]==2){
// 					event_type_code_save('U','O');
// 				}
// 				else if(susdata[1]==3){
// 					event_type_code_save('E','O');
// 				}
// 				sus_notify(susdata,2);
// 				// ota_file_stop();
// 				sys_wake_unlock(FULL_WAKE_LOCK);
// 				break;
// 			case MSG_EXIT_APP:
// 				// srv_manager_thread_exit("user_otasrv");
// 				processor->quit_mode=1;
// 			default:
// 				break;
// 			}
// 			if (msg.callback) {
// 				msg.callback(&msg, result, NULL);
// 			}
// 		}
// 		if(!processor->quit_mode){
// 			thread_timer_handle_expired();
// 		}
// 	}
// 	printk("user_otasrv quit\n");
// 	srv_manager_exit_service("user_otasrv");
// }



// static char __aligned(ARCH_STACK_PTR_ALIGN) user_card_read_stack[OTA_FILE_STACK_SIZE];
// SERVICE_DEFINE(user_otasrv, user_otasrv_stack, OTA_FILE_STACK_SIZE,
// 		OTA_FILE_PRIORITY, BACKGROUND_APP, NULL, NULL, NULL,
// 		user_otasrv_main);

