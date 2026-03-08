#ifndef _T_FACTORY_PROCESSOR_
#define _T_FACTORY_PROCESSOR_

#include <stream.h>
#include <media_player.h>
#include <file_stream.h>
//#include <fs/fs_interface.h>
//#include <fs/fs.h>
#include <os_common_api.h>
#include <mem_manager.h>
#include "my_fs.h"
#include "wifi_con.h"
#include "kernel.h"
#include "drivers/hrtimer.h"
#include "mic_recorder.h"
#include "audio_record_t.h"
#include "fs/fs_interface.h"
#include "userapp.h"
#include "drivers/rtc.h"
#include "drivers/uart.h"
#include "sct_event_log.h"

enum USER_FCT_EVENT_TYPE {
	MSG_FCT_EVENT = MSG_APP_MESSAGE_START,
    MSG_FCT_CHARGR_MODE,
};

enum USER_FCT_EVENT_CMD {
    FCT_EVENT_LOCK = 0X10,
    FCT_EVENT_UNLOCK,
    FCT_EVENT_BT,
    FCT_EVENT_TEST,
    FCT_EVENT_FACTORY,
    FCT_EVENT_OPEN,
    FCT_EVENT_CLOSE,
    FCT_EVENT_GET,
    FCT_EVENT_POWEROFF,
    FCT_EVENT_AGING,
    FCT_EVENT_DIPKEY,
    FCT_EVENT_HW,
    FCT_EVENT_BAT,
    FCT_EVENT_DEL_FILES,
    FCT_EVENT_BLE_CMD,
};

enum USER_FCT_BT_EVENT_CMD { 
    FCT_BT_SENDOPEN=FCT_EVENT_BT,
    FCT_BT_SENDCLOSE,
    FCT_BT_SETMAC,
    FCT_BT_GETMAC,
    FCT_BT_SETNAME,
    FCT_BT_GETNAME,
    FCT_BT_SETLENAME,
    FCT_BT_GETLENAME,
};

enum USER_FCT_TEST_EVENT_CMD { 
    FCT_TEST_START=FCT_EVENT_TEST,
    FCT_TEST_STOP,
    FCT_TEST_DELETE,
    FCT_TEST_202SEND,
    FCT_TEST_202NOSEND,
    FCT_TEST_3085SEND,
    FCT_TEST_UDISKOPEN,
    FCT_TEST_UDISKCLOSE,
    FCT_TEST_WIFIOPEN,
    FCT_TEST_WIFICLOSE,
    FCT_TEST_GAIN,
    FCT_TEST_ANTEN_BLE_OPEN,
    FCT_TEST_ANTEN_WIFI_OPEN,
    FCT_TEST_UDISKCLEAR,
    FCT_TEST_GETANTEN,
};

enum USER_FCT_FACTORY_EVENT_CMD {
    FCT_FACTORY_CLIENTID_SN=FCT_EVENT_FACTORY,
    FCT_FACTORY_MODE,
    FCT_FACTORY_REBOOT,
    FCT_FACTORY_RESETFACTORY,
    FCT_FACTORY_BQB,
    FCT_FACTORY_DEV_TYPE,
    FCT_FACTORY_RESERVED_BUFF,
    FCT_FACTORY_BQB_BT,
};

enum USER_FCT_OPEN_EVENT_CMD {
    FCT_OPEN_LED=FCT_EVENT_OPEN,
    FCT_OPEN_RED,
    FCT_OPEN_GREEN,
    FCT_OPEN_BLUE,
    FCT_OPEN_MOTOR,
};

enum USER_FCT_CLOSE_EVENT_CMD {
    FCT_CLOSE_LED=FCT_EVENT_CLOSE,
    FCT_CLOSE_RED,
    FCT_CLOSE_GREEN,
    FCT_CLOSE_BLUE,
    FCT_CLOSE_MOTOR,
};

enum USER_FCT_GET_EVENT_CMD {
    FCT_GET_CLIENTID_SN=FCT_EVENT_GET,
    FCT_GET_MODE,
    FCT_GET_DEV_TYPE,
    FCT_GET_RESERVED_BUFF,
    FCT_GET_FWVERSION,
};

enum USER_FCT_AGING_EVENT_CMD {
    FCT_AGING_START=FCT_EVENT_AGING,
    FCT_AGING_STOP,
    FCT_AGING_GET,
    FCT_AGING_SUCCEED,
    FCT_AGING_FAIL,
    FCT_AGING_SETTING,
    FCT_AGING_CHARGE_SWITCH,
};
enum USER_FCT_HW_EVENT_CMD {
    FCT_HW_SET=FCT_EVENT_HW,
    FCT_HW_GET,
};

enum USER_FCT_BLE_CMD_CMD {
    FCT_BLE_CMD_03=0X03,
    FCT_BLE_CMD_04,
};
// #define FCT_CONTINUE_TIMES      (72)
#define FCT_RECORD_TIME         (6*60+30)*1000
#define FCT_LED_TIME            (1*60)*1000
#define FCT_MOTOR_TIME          (10)*1000
#define FCT_WIFI_TIM            (20)*1000
#define FCT_ANTEN_FRIST_TIM     (30*60)*1000
enum MSG_FCT_AGING {
    FCT_RECORD,
    FCT_LED_RED,
    FCT_LED_GREEN,
    FCT_LED_BLUE,
    FCT_MOTOR,
    FCT_WIFI,
    FCT_NUM,
};


typedef struct factory_processor {
	struct k_delayed_work aging_dwork;
    uint8_t aging_dwork_flag;
	uint16_t aging_dwork_cnt;
    uint16_t aging_dwork_loop_cnt;
    uint16_t aging_dwork_frist_start;
    uint8_t poweroff_flag;
    uint8_t mode;
    uint8_t aging_finsh;
    uint8_t fct_continue_times;
    uint8_t charge_switch;
} t_factory_processor;
struct factory_processor* get_factory_struct(void);
void recv_is_ok(uint8_t cmd,uint8_t sub_cmd,uint8_t is);
void factory_mode_start(void);
void factory_mode_stop(void);
void sus_recv_ble_factory(uint8_t *pValue, uint16_t len);
void send_aging_fail(void);
void aging_led_close(void);
#endif

