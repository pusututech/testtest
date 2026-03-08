#ifndef __USER_APP_H__
#define __USER_APP_H__
#include <msg_manager.h>
#include <noise_cancel.h>
#include <input_manager_type.h>
#include "sus.h"
//#define record_from_audio   1
#define record_from_media	1
#define TR_TIMER_TIME (30*1000*1000*60)//(1*1000*1000*10)//

enum USERAPP_EVENT_TYPE {
    /* test player message */
	MSG_OTA_FILE_STOP = 197,
	MSG_OTA_FLIE = 198,
	MSG_3085S4_OTA_EVENT = 198,//ota_app_init_sdcard();
	MSG_DEV_VERSION_GET = 199,
	MSG_USERAPP_EVENT = MSG_APP_MESSAGE_START,
	MSG_USERAPP_BLE_EVENT,
	MSG_USEPAPP_WIO_EVENT,
	START_TA202_OTA_TASK_EVENT,
	MSG_USERAPP_WIFI_EVENT,
	MSG_USERAPP_HRTIMER_POWEROFF,
	MSG_USERAPP_HRTIMER_RESETRECORD,
	MSG_RESET_CHARGE,
	MSG_USERAPP_HRTIMER_TIME_SET_BAT,
	MSG_USERAPP_CHARGE_NTC_STATE,
};
	
enum USERAPP_CMD {
	MSG_USERAPP_KEY_EVENT = MSG_APP_MESSAGE_START,
	NC_START,
	NC_PAUSE,
	NC_RESUME,
	NC_STOP,
	NC_GET_VAD,
};

enum USER_TRTIMER {
	USER_HRTIMER_START=1,
	USER_HRTIMER_STOP,
	USER_HRTIMER_RE_START,
};

extern char record_file[124+13];
uint8_t check_rtc_time_file(void);

void nc_start(void);
void nc_stop(void);
void nc_resume(void);
void nc_pause(void);
void send_led_tc(void);
void send_ai_key_led_tc(uint8_t event);
void nc_get_vad(void);
void ai_key_send(int key_value);
void wio_key_send(int key_value);
void dip_state_send(int in);
void user_no_power_send(void);

void card_read_cheak_send(struct app_msg *msg);
void record_state_send(void);
void ota_state_send(uint8_t state);
void send_main_reset_card(void);
#endif

