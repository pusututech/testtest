#include <app_defines.h>
#include "audio_app.h"
#include "sys_wakelock.h"
#include "system_app.h"

#include <drivers/rtc.h>
#include "stdio.h"
#include <bt_manager.h>
#include <alarm_manager.h>
#include <sys_event_type.h>

#ifdef CONFIG_BT_CALL_APP
#include "btcall.h"
#endif

void audio_app_bt_event_pro(struct app_msg *msg)
{
	switch (msg->cmd) {
#ifdef CONFIG_BT_CALL_APP
	case BT_HFP_CALL_STATE_START:
	case BT_HFP_CALL_STATE_EXIT:
		btcall_bt_event_proc(msg);
		return;
#endif

#ifdef CONFIG_BT_PLAYER
	case BT_A2DP_STREAM_SUSPEND_EVENT:
		bt_player_bt_event_proc(msg);
		return;
#endif

#ifdef CONFIG_BT_TRANSMIT
	case BT_TRS_A2DP_STREAM_CLOSE_EVENT:
		bt_transmit_bt_event_proc(msg);
		return;
#endif

	default:
		break;
	}

#ifdef CONFIG_BT_CALL_APP
		btcall_bt_event_proc(msg);
		return;
#endif

#ifdef CONFIG_BT_PLAYER
		bt_player_bt_event_proc(msg);
		return;
#endif
}

