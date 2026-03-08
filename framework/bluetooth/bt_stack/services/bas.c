/** @file
 *  @brief GATT Battery Service
 */

/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <init.h>
#include <sys/__assert.h>
#include <stdbool.h>
#include <zephyr/types.h>

#include <acts_bluetooth/bluetooth.h>
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/gatt.h>
#include <acts_bluetooth/uuid.h>
#include <acts_bluetooth/services/bas.h>
#include "power_manager.h"
#define LOG_LEVEL CONFIG_BT_BAS_LOG_LEVEL
#include <logging/log.h>
#include "hotplug_manager.h"
#include "drivers/power_supply.h"
LOG_MODULE_REGISTER(bas);

static uint8_t battery_level = 100U;
bool notif_enabled=false;
static void blvl_ccc_cfg_changed(const struct bt_gatt_attr *attr,
				       uint16_t value)
{
	ARG_UNUSED(attr);

	notif_enabled = (value == BT_GATT_CCC_NOTIFY);

	LOG_INF("BAS Notifications %s", notif_enabled ? "enabled" : "disabled");
}

static ssize_t read_blvl(struct bt_conn *conn,
			       const struct bt_gatt_attr *attr, void *buf,
			       uint16_t len, uint16_t offset)
{
	uint8_t lvl8 = battery_level;

	return bt_gatt_attr_read(conn, attr, buf, len, offset, &lvl8,
				 sizeof(lvl8));
}

BT_GATT_SERVICE_DEFINE(bas,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_BAS),
	BT_GATT_CHARACTERISTIC(BT_UUID_BAS_BATTERY_LEVEL,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_blvl, NULL,
			       &battery_level),
	BT_GATT_CCC(blvl_ccc_cfg_changed,
		    BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

int bas_init(void)
{
	return 0;
}
extern int get_bat_vol(void);
extern bool battery_is_not_full_and_normal(void);
uint8_t bt_bas_get_battery_level(void)
{
	uint8_t bat;
	if(1){
		// return battery_level;get_battery_percent()
		bat=power_manager_get_battery_capacity();
		// if(bat==100){
		// 	printk("bat_charge->:%d\n",battery_is_not_full_and_normal());
		// 	if(battery_is_not_full_and_normal()){
		// 		bat=99;
		// 	}
		// }
		return bat;
	}
	else{
		
		return (uint8_t)get_bat_vol();
	}
}

int bt_bas_set_battery_level(uint8_t level)
{
	int rc;

	if (level > 100U) {
		return -EINVAL;
	}

	battery_level = level;
	// printk("battery_level = %d\n", battery_level);
	if(notif_enabled==true){
		rc = bt_gatt_notify(NULL, &bas.attrs[1], &level, sizeof(level));
		return rc == -ENOTCONN ? 0 : rc;
	}
	return 1;
}

