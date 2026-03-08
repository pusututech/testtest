#include <os_common_api.h>
#include <ui_manager.h>
#include <app_ui.h>
#include <lvgl.h>
#include <sys_wakelock.h>
#include "userapp_view.h"

#define MAX_CALLBACKS 5

typedef struct {
	lvgl_res_scene_t scene;
	lv_img_dsc_t img_dsc[USERAPP_STATE_MAX];
	lv_point_t img_pos[USERAPP_STATE_MAX];
	lv_obj_t *img;
	enum userapp_view_state current_state;
	enum userapp_view_state pending_state;
	bool resources_loaded;
	userapp_state_change_callback_t callbacks[MAX_CALLBACKS];
	int callback_count;
} userapp_view_data_t;

static userapp_view_data_t *p_userapp_view_data = NULL;

static const uint32_t state_to_pic_id[USERAPP_STATE_MAX] = {
	[USERAPP_STATE_IDLE] = PIC_IDL,
	[USERAPP_STATE_RECORDING] = PIC_REC,
	[USERAPP_STATE_CONNECTING] = PIC_CNCTING,
	[USERAPP_STATE_CONNECTED] = PIC_CNCT,
	[USERAPP_STATE_DISCONNECTED] = PIC_IDL,
	[USERAPP_STATE_CHARGING] = PIC_CHARG,
	[USERAPP_STATE_CHARGE_DONE] = PIC_IDL,
};

static int _userapp_view_load_resource(userapp_view_data_t *data)
{
	int ret;
	uint32_t pic_ids[USERAPP_STATE_MAX];

	for (int i = 0; i < USERAPP_STATE_MAX; i++) {
		pic_ids[i] = state_to_pic_id[i];
	}

	ret = lvgl_res_load_scene(SCENE_LOGO, &data->scene, WELCOME_STY_FILE, WELCOME_RES_FILE, NULL);
	if (ret) {
		SYS_LOG_ERR("scene load failed");
		return ret;
	}

	ret = lvgl_res_load_pictures_from_scene(&data->scene, pic_ids, data->img_dsc, data->img_pos, USERAPP_STATE_MAX);
	if (ret) {
		SYS_LOG_ERR("pictures load failed");
		lvgl_res_unload_scene(&data->scene);
		return ret;
	}

	data->resources_loaded = true;
	return 0;
}

static void _userapp_view_unload_resource(userapp_view_data_t *data)
{
	if (data->resources_loaded) {
		lvgl_res_unload_pictures(data->img_dsc, USERAPP_STATE_MAX);
		lvgl_res_unload_scene(&data->scene);
		data->resources_loaded = false;
	}
}

static void _notify_state_change(enum userapp_view_state old_state, enum userapp_view_state new_state)
{
	for (int i = 0; i < p_userapp_view_data->callback_count; i++) {
		if (p_userapp_view_data->callbacks[i]) {
			p_userapp_view_data->callbacks[i](old_state, new_state);
		}
	}
}

static int _userapp_view_set_display(userapp_view_data_t *data, enum userapp_view_state state)
{
	if (!data || state >= USERAPP_STATE_MAX) {
		return -EINVAL;
	}

	if (!data->resources_loaded) {
		SYS_LOG_ERR("resources not loaded");
		return -ENOENT;
	}

	lv_img_set_src(data->img, &data->img_dsc[state]);
	lv_obj_set_pos(data->img, data->img_pos[state].x, data->img_pos[state].y);
	data->current_state = state;

	printk("[userapp_view] display state %d\n", state);
	return 0;
}

static int _userapp_view_layout(view_data_t *view_data)
{
	lv_obj_t *scr = lv_disp_get_scr_act(view_data->display);
	userapp_view_data_t *data = app_mem_malloc(sizeof(*data));
	if (!data) {
		return -ENOMEM;
	}

	memset(data, 0, sizeof(*data));
	view_data->user_data = data;
	p_userapp_view_data = data;

	if (_userapp_view_load_resource(data)) {
		SYS_LOG_ERR("resource load failed");
		app_mem_free(data);
		p_userapp_view_data = NULL;
		return -ENOENT;
	}

	lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(scr, data->scene.background, 0);

	data->img = lv_img_create(scr);
	data->current_state = USERAPP_STATE_IDLE;

	_userapp_view_set_display(data, USERAPP_STATE_IDLE);
	lv_refr_now(view_data->display);

	return 0;
}

static int _userapp_view_delete(view_data_t *view_data)
{
	userapp_view_data_t *data = view_data->user_data;

	if (data) {
		_userapp_view_unload_resource(data);
		app_mem_free(data);
		view_data->user_data = NULL;
	}
	p_userapp_view_data = NULL;
	lvgl_res_unload_scene_compact(SCENE_LOGO);
	return 0;
}

static int _userapp_view_handler(uint16_t view_id, uint8_t msg_id, void *msg_data)
{
	view_data_t *view_data = msg_data;

	switch (msg_id) {
	case MSG_VIEW_PRELOAD:
		return ui_view_layout(view_id);
	case MSG_VIEW_LAYOUT:
		return _userapp_view_layout(view_data);
	case MSG_VIEW_DELETE:
		return _userapp_view_delete(view_data);
	default:
		return 0;
	}
}

VIEW_DEFINE(userapp, _userapp_view_handler, NULL, NULL, USERAPP_VIEW_ID, HIGHEST_ORDER, UI_VIEW_LVGL, DEF_UI_VIEW_WIDTH, DEF_UI_VIEW_HEIGHT);

int userapp_view_init(void)
{
	return ui_view_create(USERAPP_VIEW_ID, NULL, UI_CREATE_FLAG_SHOW);
}

int userapp_view_update_state(enum userapp_view_state state)
{
	int ret;

	if (!p_userapp_view_data) {
		printk("[userapp_view] view not initialized\n");
		return -EINVAL;
	}

	if (state >= USERAPP_STATE_MAX) {
		printk("[userapp_view] invalid state %d\n", state);
		return -EINVAL;
	}

	printk("[userapp_view] update state %d\n", state);

	sys_wake_lock(FULL_WAKE_LOCK);

	view_data_t *view_data = view_get_data(USERAPP_VIEW_ID);
	if (view_data == NULL) {
		printk("[userapp_view] view not exist, create it\n");
		ret = userapp_view_init();
		if (ret < 0) {
			printk("[userapp_view] create failed: %d\n", ret);
			sys_wake_unlock(FULL_WAKE_LOCK);
			return ret;
		}
	}

	ret = ui_view_show(USERAPP_VIEW_ID);
	printk("[userapp_view] ui_view_show ret=%d\n", ret);

	enum userapp_view_state old_state = p_userapp_view_data->current_state;
	ret = _userapp_view_set_display(p_userapp_view_data, state);

	if (ret == 0 && old_state != state) {
		_notify_state_change(old_state, state);
	}

	sys_wake_unlock(FULL_WAKE_LOCK);

	return ret;
}

int userapp_view_send_event(enum userapp_view_event event)
{
	enum userapp_view_state new_state;
	enum userapp_view_state current_state;

	if (!p_userapp_view_data) {
		printk("[userapp_view] view not initialized\n");
		return -EINVAL;
	}

	current_state = p_userapp_view_data->current_state;

	switch (event) {
	case USERAPP_EVENT_RECORD_START:
		new_state = USERAPP_STATE_RECORDING;
		break;
	case USERAPP_EVENT_RECORD_STOP:
		new_state = USERAPP_STATE_IDLE;
		break;
	case USERAPP_EVENT_BT_CONNECTING:
		new_state = USERAPP_STATE_CONNECTING;
		break;
	case USERAPP_EVENT_BT_CONNECTED:
		new_state = USERAPP_STATE_CONNECTED;
		break;
	case USERAPP_EVENT_BT_DISCONNECTED:
		new_state = USERAPP_STATE_DISCONNECTED;
		break;
	case USERAPP_EVENT_CHARGE_IN:
		new_state = USERAPP_STATE_CHARGING;
		break;
	case USERAPP_EVENT_CHARGE_OUT:
		new_state = USERAPP_STATE_CHARGE_DONE;
		break;
	case USERAPP_EVENT_KEY_PRESS:
		return 0;
	case USERAPP_EVENT_KEY_RELEASE:
		if (current_state == USERAPP_STATE_RECORDING) {
			printk("[userapp_view] key release ignored during recording\n");
			return 0;
		}
		new_state = USERAPP_STATE_IDLE;
		break;
	default:
		printk("[userapp_view] unknown event %d\n", event);
		return -EINVAL;
	}

	if (current_state == new_state) {
		printk("[userapp_view] already in state %d\n", new_state);
		return 0;
	}

	if (current_state == USERAPP_STATE_CHARGING && new_state != USERAPP_STATE_CHARGE_DONE) {
		printk("[userapp_view] charging state, ignore event %d\n", event);
		return 0;
	}

	if (current_state == USERAPP_STATE_RECORDING && new_state != USERAPP_STATE_IDLE) {
		printk("[userapp_view] recording state, ignore event %d\n", event);
		return 0;
	}

	printk("[userapp_view] event %d -> state %d\n", event, new_state);
	return userapp_view_update_state(new_state);
}

int userapp_view_register_callback(userapp_state_change_callback_t callback)
{
	if (!p_userapp_view_data) {
		printk("[userapp_view] view not initialized\n");
		return -EINVAL;
	}

	if (!callback) {
		printk("[userapp_view] callback is NULL\n");
		return -EINVAL;
	}

	if (p_userapp_view_data->callback_count >= MAX_CALLBACKS) {
		printk("[userapp_view] callback list full\n");
		return -ENOMEM;
	}

	for (int i = 0; i < p_userapp_view_data->callback_count; i++) {
		if (p_userapp_view_data->callbacks[i] == callback) {
			printk("[userapp_view] callback already registered\n");
			return -EEXIST;
		}
	}

	p_userapp_view_data->callbacks[p_userapp_view_data->callback_count++] = callback;
	printk("[userapp_view] callback registered, total %d\n", p_userapp_view_data->callback_count);
	return 0;
}

int userapp_view_unregister_callback(userapp_state_change_callback_t callback)
{
	if (!p_userapp_view_data) {
		printk("[userapp_view] view not initialized\n");
		return -EINVAL;
	}

	if (!callback) {
		printk("[userapp_view] callback is NULL\n");
		return -EINVAL;
	}

	for (int i = 0; i < p_userapp_view_data->callback_count; i++) {
		if (p_userapp_view_data->callbacks[i] == callback) {
			for (int j = i; j < p_userapp_view_data->callback_count - 1; j++) {
				p_userapp_view_data->callbacks[j] = p_userapp_view_data->callbacks[j + 1];
			}
			p_userapp_view_data->callback_count--;
			printk("[userapp_view] callback unregistered, total %d\n", p_userapp_view_data->callback_count);
			return 0;
		}
	}

	printk("[userapp_view] callback not found\n");
	return -ENOENT;
}

int userapp_view_delete(void)
{
	return ui_view_delete(USERAPP_VIEW_ID);
}
