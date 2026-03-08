/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef USERAPP_VIEW_H
#define USERAPP_VIEW_H

#include <ui_manager.h>
#include <os_common_api.h>

#define USERAPP_VIEW_ID USERAPP_VIEW

enum userapp_view_state {
	USERAPP_STATE_IDLE = 0,
	USERAPP_STATE_RECORDING,
	USERAPP_STATE_CONNECTING,
	USERAPP_STATE_CONNECTED,
	USERAPP_STATE_DISCONNECTED,
	USERAPP_STATE_CHARGING,
	USERAPP_STATE_CHARGE_DONE,
	USERAPP_STATE_MAX,
};

enum userapp_view_event {
	USERAPP_EVENT_NONE = 0,
	USERAPP_EVENT_RECORD_START,
	USERAPP_EVENT_RECORD_STOP,
	USERAPP_EVENT_BT_CONNECTING,
	USERAPP_EVENT_BT_CONNECTED,
	USERAPP_EVENT_BT_DISCONNECTED,
	USERAPP_EVENT_CHARGE_IN,
	USERAPP_EVENT_CHARGE_OUT,
	USERAPP_EVENT_KEY_PRESS,
	USERAPP_EVENT_KEY_RELEASE,
	USERAPP_EVENT_MAX,
};

typedef void (*userapp_state_change_callback_t)(enum userapp_view_state old_state, enum userapp_view_state new_state);

int userapp_view_init(void);

int userapp_view_update_state(enum userapp_view_state state);

int userapp_view_send_event(enum userapp_view_event event);

int userapp_view_register_callback(userapp_state_change_callback_t callback);

int userapp_view_unregister_callback(userapp_state_change_callback_t callback);

int userapp_view_delete(void);

#endif
