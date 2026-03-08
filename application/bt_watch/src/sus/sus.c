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
//#include <misc/byteorder.h>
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

//#include "my_fs.h"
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

static struct bt_uuid_128 sus_uuid = BT_UUID_INIT_128( //6E400001-B5A3-F393-E0A9-E50E24DCCA9E, service
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e);

#if 1
static struct bt_uuid_128 sus_trans_file_uuid = BT_UUID_INIT_128( //6E400002-B5A3-F393-E0A9-E50E24DCCA9E, voice
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x02, 0x00, 0x40, 0x6e);
#endif

static struct bt_uuid_128 sus_tx_uuid = BT_UUID_INIT_128( //6E400004-B5A3-F393-E0A9-E50E24DCCA9E, tx, notify
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x04, 0x00, 0x40, 0x6e);


static struct bt_uuid_128 sus_rx_uuid = BT_UUID_INIT_128( //6E400003-B5A3-F393-E0A9-E50E24DCCA9E, rx, write, write without response
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x03, 0x00, 0x40, 0x6e);

static struct bt_uuid_128 sus_trans_file2_uuid = BT_UUID_INIT_128( //6E400006-B5A3-F393-E0A9-E50E24DCCA9E, rx, write, write without response
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x06, 0x00, 0x40, 0x6e);

static struct bt_uuid_128 sus_recv_ota_uuid = BT_UUID_INIT_128( //6E400005-B5A3-F393-E0A9-E50E24DCCA9E, rx, write, write without response
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x05, 0x00, 0x40, 0x6e);

static struct bt_uuid_128 sus_send_log_uuid = BT_UUID_INIT_128( //6E400007-B5A3-F393-E0A9-E50E24DCCA9E, rx, write, write without response
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x07, 0x00, 0x40, 0x6e);

static struct bt_uuid_128 sus_factory_recv_uuid = BT_UUID_INIT_128( //6E400008-B5A3-F393-E0A9-E50E24DCCA9E, rx, write, write without response
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x08, 0x00, 0x40, 0x6e);

static struct bt_uuid_128 sus_factory_send_uuid = BT_UUID_INIT_128( //6E400009-B5A3-F393-E0A9-E50E24DCCA9E, rx, write, write without response
	0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
	0x93, 0xf3, 0xa3, 0xb5, 0x09, 0x00, 0x40, 0x6e);
//__attribute__((unused)) static struct bt_gatt_ccc_cfg  sus_tx_ccc_cfg[BT_GATT_CCC_MAX] = {};
//__attribute__((unused)) static struct bt_gatt_ccc_cfg  sus_trans_ccc_cfg[BT_GATT_CCC_MAX] = {};

static u8_t tx_notify_flag;
static u8_t trans_file_notify_flag;
static u8_t trans_file2_notify_flag;
static u8_t send_log_notify_flag;
u8_t factory_send_notify_flag;
//u8_t sus_data[SUS_DATA_LEN];

#define OS_RECORD_READ_TIMEOUT (60*1000) //60s by read timeout
static void sus_tx_ccc_cfg_changed(const struct bt_gatt_attr *attr,u16_t value)
{
	ARG_UNUSED(attr);
	printk("sus_trans_ntf Notifications %s", (value == BT_GATT_CCC_NOTIFY) ? "enabled" : "disabled");
	tx_notify_flag = (value == BT_GATT_CCC_NOTIFY) ? true : false;
	if(tx_notify_flag==1&&trans_file_notify_flag==1&&trans_file2_notify_flag==1){
		record_state_send();
	}
}

static void sus_trans_ccc_cfg_changed(const struct bt_gatt_attr *attr,u16_t value)
{
	ARG_UNUSED(attr);
	printk("sus_trans_ntf Notifications %s", (value == BT_GATT_CCC_NOTIFY) ? "enabled" : "disabled");
	trans_file_notify_flag = (value == BT_GATT_CCC_NOTIFY) ? true : false;
	if(tx_notify_flag==1&&trans_file_notify_flag==1&&trans_file2_notify_flag==1){
		record_state_send();
	}
}
static void sus_trans2_ccc_cfg_changed(const struct bt_gatt_attr *attr,u16_t value)
{
	ARG_UNUSED(attr);

	printk("sus_trans2_ntf Notifications %s", (value == BT_GATT_CCC_NOTIFY) ? "enabled" : "disabled");
	trans_file2_notify_flag = (value == BT_GATT_CCC_NOTIFY) ? true : false;
	if(tx_notify_flag==1&&trans_file_notify_flag==1&&trans_file2_notify_flag==1){
		record_state_send();
	}
}
static void sus_send_log_ccc_cfg_changed(const struct bt_gatt_attr *attr,u16_t value)
{
	ARG_UNUSED(attr);
	printk("send_log_notify_flag Notifications %s", (value == BT_GATT_CCC_NOTIFY) ? "enabled" : "disabled");
	send_log_notify_flag = (value == BT_GATT_CCC_NOTIFY) ? true : false;

}

static void sus_factory_send_ccc_cfg_changed(const struct bt_gatt_attr *attr,u16_t value)
{
	ARG_UNUSED(attr);
	printk("sus_factory_send_ntf Notifications %s", (value == BT_GATT_CCC_NOTIFY) ? "enabled" : "disabled");
	factory_send_notify_flag = (value == BT_GATT_CCC_NOTIFY) ? true : false;
	if(factory_send_notify_flag==1){
		factory_mode_start();
	}else if(factory_send_notify_flag==0){
		// factory_mode_stop();
	}
}
attsWriteCback_t p_suswriteCb;
attsWriteCback_t p_susrecvotaCb;
attsWriteCback_t p_susrecvfactoryCb;
static ssize_t write_sus(struct bt_conn *conn,
		 const struct bt_gatt_attr *attr,
		 const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	//  u8_t attr_id = attr-attrs;
	if (offset + len > (bt_gatt_get_mtu(conn) - 3)) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	if (p_suswriteCb) {
		p_suswriteCb((uint8_t *)buf,len);
	}else {
		printk("\t\tsus write cb not exist\n");
	}
	return len;
}

static ssize_t recv_ota_sus(struct bt_conn *conn,
	const struct bt_gatt_attr *attr,
	const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	//  u8_t attr_id = attr-attrs;
	if (offset + len > (bt_gatt_get_mtu(conn) - 3)) {
	return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	if (p_susrecvotaCb) {
		p_susrecvotaCb((uint8_t *)buf,len);
	}else {
	printk("\t\tsus recv_ota cb not exist\n");
	}
	return len;
}
static ssize_t recv_factory_sus(struct bt_conn *conn,
	const struct bt_gatt_attr *attr,
	const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	//  u8_t attr_id = attr-attrs;
	if (offset + len > (bt_gatt_get_mtu(conn) - 3)) {
	return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	if (p_susrecvfactoryCb&&factory_send_notify_flag) {
		p_susrecvfactoryCb((uint8_t *)buf,len);
	}else {
	printk("\t\tsus recv_factory cb not exist\n");
	}
	return len;
}
// BT_GATT_SERVICE_DEFINE(sus_svc,

// 	BT_GATT_PRIMARY_SERVICE(&sus_uuid),
// 	BT_GATT_CHARACTERISTIC(&sus_tx_uuid.uuid, BT_GATT_CHRC_NOTIFY,
// 		BT_GATT_PERM_READ, NULL, NULL, NULL),
// 	BT_GATT_CCC(sus_tx_ccc_cfg_changed,
// 		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

// 	BT_GATT_CHARACTERISTIC(&sus_rx_uuid.uuid,
// 		BT_GATT_CHRC_WRITE|BT_GATT_CHRC_WRITE_WITHOUT_RESP,
// 		BT_GATT_PERM_WRITE, NULL, write_sus, NULL),

// 	BT_GATT_CHARACTERISTIC(&sus_trans_file_uuid.uuid, BT_GATT_CHRC_NOTIFY,
// 		BT_GATT_PERM_READ, NULL, NULL, NULL),
// 		BT_GATT_CCC(sus_trans_ccc_cfg_changed,
// 		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	
// 	BT_GATT_CHARACTERISTIC(&sus_recv_ota_uuid.uuid,
// 		BT_GATT_CHRC_WRITE|BT_GATT_CHRC_WRITE_WITHOUT_RESP,
// 		BT_GATT_PERM_WRITE, NULL, recv_ota_sus, NULL),

// 	BT_GATT_CHARACTERISTIC(&sus_trans_file2_uuid.uuid, BT_GATT_CHRC_NOTIFY,
// 			BT_GATT_PERM_READ, NULL, NULL, NULL),
// 	BT_GATT_CCC(sus_trans2_ccc_cfg_changed,
// 			BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

// 	BT_GATT_CHARACTERISTIC(&sus_send_log_uuid.uuid, BT_GATT_CHRC_NOTIFY,
// 			BT_GATT_PERM_READ, NULL, NULL, NULL),
// 	BT_GATT_CCC(sus_send_log_ccc_cfg_changed,
// 			BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
// );
static struct bt_gatt_attr attr_sus_svc[] = {
	BT_GATT_PRIMARY_SERVICE(&sus_uuid),
	BT_GATT_CHARACTERISTIC(&sus_tx_uuid.uuid, BT_GATT_CHRC_NOTIFY,
		BT_GATT_PERM_READ, NULL, NULL, NULL),
	BT_GATT_CCC(sus_tx_ccc_cfg_changed,
		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	BT_GATT_CHARACTERISTIC(&sus_rx_uuid.uuid,
		BT_GATT_CHRC_WRITE|BT_GATT_CHRC_WRITE_WITHOUT_RESP,
		BT_GATT_PERM_WRITE, NULL, write_sus, NULL),

	BT_GATT_CHARACTERISTIC(&sus_trans_file_uuid.uuid, BT_GATT_CHRC_NOTIFY,
		BT_GATT_PERM_READ, NULL, NULL, NULL),
	BT_GATT_CCC(sus_trans_ccc_cfg_changed,
		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	
	BT_GATT_CHARACTERISTIC(&sus_recv_ota_uuid.uuid,
		BT_GATT_CHRC_WRITE|BT_GATT_CHRC_WRITE_WITHOUT_RESP,
		BT_GATT_PERM_WRITE, NULL, recv_ota_sus, NULL),

	BT_GATT_CHARACTERISTIC(&sus_trans_file2_uuid.uuid, BT_GATT_CHRC_NOTIFY,
			BT_GATT_PERM_READ, NULL, NULL, NULL),
	BT_GATT_CCC(sus_trans2_ccc_cfg_changed,
			BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	BT_GATT_CHARACTERISTIC(&sus_send_log_uuid.uuid, BT_GATT_CHRC_NOTIFY,
			BT_GATT_PERM_READ, NULL, NULL, NULL),
	BT_GATT_CCC(sus_send_log_ccc_cfg_changed,
			BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	BT_GATT_CHARACTERISTIC(&sus_factory_recv_uuid.uuid,
		BT_GATT_CHRC_WRITE|BT_GATT_CHRC_WRITE_WITHOUT_RESP,
		BT_GATT_PERM_WRITE, NULL, recv_factory_sus, NULL),

	BT_GATT_CHARACTERISTIC(&sus_factory_send_uuid.uuid, BT_GATT_CHRC_NOTIFY,
		BT_GATT_PERM_READ, NULL, NULL, NULL),
	BT_GATT_CCC(sus_factory_send_ccc_cfg_changed,
		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
};
//BT_GATT_PERM_READ | BT_GATT_PERM_WRITE

 void show_reg(u8_t *data, u16_t length) {
	 if(length == 0)
		 return;
	 for (u16_t i = 0; i < length; ++i) {
		 printk("0x%02X ", data[i]);
 
	 }
	 if (length % 16 != 0) {
		 printk("\n");
	 }
 }
/*
 * send_data_to_app - BLE数据传输调度器（双模传输路由）
 *
 * @data: 要传输的数据缓冲区
 * @length: 数据长度
 *
 * 在完整传输架构中的角色：
 * 应用层数据 -> send_data_to_app -> 路由判断 -> [WiFi传输 或 BLE传输]
 *                                                           ↑
 *                                           APP数据发送的统一入口
 *
 * 双模传输机制：
 * - 当WiFi模块激活时：数据通过消息机制分发到WiFi传输路径
 * - 当BLE模式激活时：数据通过消息机制分发到BLE传输路径
 * - 模式选择依据：processor->wifi_rf_state 状态标志
 *
 * 消息分发：
 * 数据通过异步消息发送到用户应用，由userapp.c中的对应处理函数
 * 决定最终使用哪种传输方式（sus_notify用于BLE，或其他方式用于WiFi）
 *
 * 设计优势：
 * - 统一的APP数据接口
 * - 自动适应不同传输模式
 * - 支持优先级调度
 */
void send_data_to_app(uint8_t *data, uint16_t length){
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_BLE_EVENT;     // 消息类型：BLE事件
	msg.cmd = data[0];                   // 命令类型：数据第一个字节
	msg.ptr = &data[1];                  // 数据指针：指向实际数据内容
	msg.sender=length;                   // 数据长度：用于接收方解析
	send_async_msg(APP_ID_USERAPP, &msg); // 异步发送到用户应用主循环
}
u8_t sus_writeCB(uint8_t *pValue, uint16_t len)
 {
	struct app_msg msg = {0};
	msg.type= MSG_USERAPP_BLE_EVENT;
	msg.cmd = pValue[0];
	msg.ptr = &pValue[1];
	msg.sender=len;
	send_async_msg(APP_ID_USERAPP, &msg);
	if(len>0){
		// event_type_code_save('R',pValue[0]);
		printk("\r\nBLE recv :");
		show_reg(pValue,len);
		if(len>=2){
			switch(pValue[0]){
				case 0xf3:
					if(pValue[1]==0x01){
						event_type_code_save(0xA0,0X3B);
					}else if(pValue[1]==0x00){
						event_type_code_save(0xA0,0X3C);
					}
				break;
				case 0x01:
					event_type_code_save(0xA0,0X3E);
				break;
				case 0x02:
					if(pValue[1]==00) event_type_code_save(0xA0,0X3F);
				break;
			}
		}
	}
	return 0;
}

u8_t sus_recv_ota(uint8_t *pValue, uint16_t len){
	struct app_msg msg = {0};
	msg.type= MSG_OTA_FLIE;
	msg.ptr = &pValue[0];
	msg.sender=len;
	send_async_msg("user_otasrv", &msg);
	if(len>0){
		printk("\r\nota recv :");
		show_reg(pValue,len);
	}
	return 0;
}
u8_t sus_recv_factory(uint8_t *pValue, uint16_t len){
	struct app_msg msg = {0};
	msg.type= MSG_FCT_EVENT;
	msg.cmd=pValue[0];
	msg.ptr = &pValue[1];
	msg.sender=len;
	send_async_msg("factory_modesrv", &msg);
	if(len>0){
		printk("\r\nfactory recv :");
		show_reg(pValue,len);
	}
	return 0;
}
static void sus_setWriteCback(attsWriteCback_t susCB)
{
	if(susCB){p_suswriteCb = susCB;}
}
static void sus_setRecvOtaCback(attsWriteCback_t susCB)
{
	if(susCB){p_susrecvotaCb = susCB;}
}
static void sus_setRecvFctCback(attsWriteCback_t susCB)
{
	if(susCB){p_susrecvfactoryCb = susCB;}
}
struct bt_gatt_service gatt_svc;
void sus_init(void)
{
	gatt_svc.attrs = attr_sus_svc;
	gatt_svc.attr_count = ARRAY_SIZE(attr_sus_svc);
	bt_gatt_service_register(&gatt_svc);
	sus_setWriteCback(sus_writeCB);
	sus_setRecvOtaCback(sus_recv_ota);
	sus_setRecvFctCback(sus_recv_factory);
}

void sus_notify(uint8_t *data, uint16_t len)
{
	t_media_processor *processor = get_processor_struct();
	if (!tx_notify_flag) {
		return;
	}
	printk("send 1 start\n");
	if(len>0){
		// event_type_code_save('S',data[0]);
		printk("BLE send :");
		show_reg(data,len);
		printk("\r\n");
	}
	int ret=-1;
	ret = bt_manager_ble_send_data(&attr_sus_svc[6], &attr_sus_svc[7], data, len);
	if(!processor->wifi_rf_state){
		while(tx_notify_flag&&ret<0){
			os_sleep(2);
			ret = bt_manager_ble_send_data(&attr_sus_svc[6], &attr_sus_svc[7], data, len);
		}
	}

	// bt_gatt_notify(NULL, &attr_sus_svc[7], data, len);
	printk("send 1 end\n");
}

void sus_trans_notify(uint8_t *data, uint16_t len)
{
//	printk("sus_transn\n");
	t_media_processor *processor = get_processor_struct();
	if (!trans_file_notify_flag) {
		return;
	}
	printk("send 2 start\n");
	//SYS_LOG_INF("TX:%d\n", len);
	int ret=-1;
	ret = bt_manager_ble_send_data(&attr_sus_svc[1], &attr_sus_svc[2], data, len);
	if(!processor->wifi_rf_state){
		while(trans_file_notify_flag&&ret<0){
			os_sleep(2);
			ret = bt_manager_ble_send_data(&attr_sus_svc[1], &attr_sus_svc[2], data, len);
		}
	}
	// bt_gatt_notify(NULL, &attr_sus_svc[2], data, len);
	printk("send 2 end\n");
}

void sus_trans2_notify(uint8_t *data, uint32_t len)
{
	t_media_processor *processor = get_processor_struct();
//	printk("sus_transn\n");
	if (!trans_file2_notify_flag) {
		return;
	}
	printk("send 3 start\n");
	//SYS_LOG_INF("TX:%d\n", len);
	int ret=0;
	uint8_t *data_ptr=data;
	uint32_t sum_len =len;
	uint16_t send_len=0;
	while(trans_file2_notify_flag&&sum_len>0){
		data_ptr+=ret;
		send_len=(uint16_t)(sum_len>480?480:sum_len);
		ret = bt_manager_ble_send_data(&attr_sus_svc[11], &attr_sus_svc[12], data_ptr, send_len);
		if(!processor->wifi_rf_state){
			while(trans_file2_notify_flag&&ret<0){
				os_sleep(2);
				ret = bt_manager_ble_send_data(&attr_sus_svc[11], &attr_sus_svc[12], data_ptr, send_len);
			}
		}
		else{	
			ret = send_len;
		}
		sum_len-=ret;
		os_sleep(1);
	}
	
	printk("send 3 end\n");
	// bt_gatt_notify(NULL, &attr_sus_svc[12], data, len);
}
void sus_send_log_notify(uint8_t *data, uint16_t len)
{
	t_media_processor *processor = get_processor_struct();
//	printk("sus_transn\n");
	if (!send_log_notify_flag) {
		return;
	}
	printk("send 4 start\n");
	//SYS_LOG_INF("TX:%d\n", len);
	int ret=-1;
	ret = bt_manager_ble_send_data(&attr_sus_svc[14], &attr_sus_svc[15], data, len);
	if(!processor->wifi_rf_state){
		while(send_log_notify_flag&&ret<0){
			printk("retry4:%d\n", ret);
			os_sleep(2);
			ret = bt_manager_ble_send_data(&attr_sus_svc[14], &attr_sus_svc[15], data, len);
		}
	}
	// bt_gatt_notify(NULL, &attr_sus_svc[14], data, len);
	printk("send 4 end\n");
}
void sus_send_factory_notify(uint8_t *data, uint16_t len)
{
	if (!factory_send_notify_flag) {
		return;
	}
	printk("send 5 start\n");
	int ret=-1;
	ret = bt_manager_ble_send_data(&attr_sus_svc[19], &attr_sus_svc[20], data, len);
	while(factory_send_notify_flag&&ret<0){
		printk("retry5:%d\n", ret);
		os_sleep(2);
		ret = bt_manager_ble_send_data(&attr_sus_svc[19], &attr_sus_svc[20], data, len);
	}
	printk("send 5 end\n");
}
uint8_t factory_buf[250];
static int fatory_send_data(uint8_t *data, uint16_t len){
	factory_buf[0]=0xff;
	factory_buf[1]=0xaa;
	factory_buf[2]=len&0xff;
	factory_buf[3]=(len>>8)&0xff;
	memcpy(&factory_buf[4],data,len);
	return bt_manager_ble_send_data(&attr_sus_svc[11], &attr_sus_svc[12], factory_buf, len+4)-4;
}

void sus_send_factory_file_notify(uint8_t *data, uint32_t len)
{
	t_media_processor *processor = get_processor_struct();
//	printk("sus_transn\n");
	if (!factory_send_notify_flag) {
		return;
	}
	printk("send 6 end\n");
	//SYS_LOG_INF("TX:%d\n", len);
	int ret=0;
	uint8_t *data_ptr=data;
	uint32_t sum_len =len;
	uint16_t send_len=0;
	while(factory_send_notify_flag&&sum_len>0){
		data_ptr+=ret;
		send_len=(uint16_t)(sum_len>480?480:sum_len);
		ret = fatory_send_data(data_ptr, send_len);
		if(!processor->wifi_rf_state){
			while(factory_send_notify_flag&&ret<0){
				os_sleep(2);
				ret = fatory_send_data(data_ptr, send_len);
			}
		}
		else{	
			ret = send_len;
		}
		sum_len-=ret;
		os_sleep(1);
	}
	printk("send 6 end\n");
	// bt_gatt_notify(NULL, &attr_sus_svc[12], data, len);
}

//struct hrtimer ble_conected_hrtimer;
struct k_delayed_work ble_conected_work;
static void ble_conected_work_handler(struct k_work *work){
	t_media_processor *processor = get_processor_struct();
	bt_manager_ble_disconnect();
	processor->ble_conected=0;
	// ble_conected_hr_timer_stop();
}
void ble_conected_hr_timer_init(void){
	k_delayed_work_init(&ble_conected_work, ble_conected_work_handler);
}
void ble_conected_hr_timer_start(void){
	k_delayed_work_submit(&ble_conected_work, K_MSEC(30000));
}
void ble_conected_hr_timer_stop(void){
	k_delayed_work_cancel(&ble_conected_work);
}
#define OTA_FILE_STACK_SIZE		2048*4
#define OTA_FILE_PRIORITY 		18
void ota_file_start(void){
	t_media_processor *processor = get_processor_struct();
	if (!srv_manager_check_service_is_actived("user_otasrv")) {
		if (srv_manager_active_service("user_otasrv")) {
			SYS_LOG_DBG("ota service start ok");
			processor->quit_mode=0;
		} else {
			SYS_LOG_ERR("ota service start failed");
			processor->quit_mode=1;
		}
	}
}
void ota_file_stop(void){ 
	struct app_msg msgs={0};
	msgs.type = MSG_EXIT_APP;
	send_async_msg("user_otasrv", &msgs);
	// srv_manager_exit_service("user_otasrv");
}
extern 	void close_stream(io_stream_t stream);
extern int calculate_file_md5(const char *filename, uint8_t result[16]);
static void user_otasrv_main(void *p1, void *p2, void *p3)
{
	t_media_processor *processor = get_processor_struct();
	struct app_msg msg;
	int ret=0;
	uint8_t susdata[2];
	uint8_t md5[16];
	printk("user_otasrv enter\n");
	while (!processor->quit_mode) {
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			int result = 0;
			switch (msg.type) {
			case MSG_OTA_FLIE://ota接受

				if(processor->ota_file_stream!=NULL)
				{
					ret = stream_write(processor->ota_file_stream, msg.ptr, msg.sender);
					if(ret  <= 0){
						os_sleep(1);
					}
					else if(ret>0){
						// printk("ota:%d\n",ret);
					}
				}
				break;
			case MSG_OTA_FILE_STOP:
				printk("recv md5 :");
				show_reg(msg.ptr,16);
				printk("\n");
				if(processor->ota_file_stream){
					close_stream(processor->ota_file_stream);
					printk("ota file stop\n");
					processor->ota_file_stream=NULL;
				}
				printk("fs_ota_md5_flag:%d\n",processor->fs_ota_md5_flag);
				if(processor->fs_ota_md5_flag==1){
					ret=calculate_file_md5(OTA_202_SPI_FILE_PATH,md5);
					processor->fs_ota_md5_flag=0;
				}else if(processor->fs_ota_md5_flag==2){
					ret=calculate_file_md5(OTA_3085_SPI_FILE_PATH,md5);
					processor->fs_ota_md5_flag=0;
				}else if(processor->fs_ota_md5_flag==3){
					ret=calculate_file_md5(OTA_202_BOOT_FILE_PATH,md5);
					processor->fs_ota_md5_flag=0;
				}else if(processor->fs_ota_md5_flag==4){
					ret=calculate_file_md5(OTA_TRL_FILE_PATH,md5);
					processor->fs_ota_md5_flag=0;
				}
				else susdata[1]=3;//效验失败
				printk("calculate md5 :");
				show_reg(md5,16);
				printk("\n");
				if(ret==0){
					if(strncmp(&md5[0],msg.ptr, 16)==0){//效验成功
						susdata[1]=2;
					}else{
						susdata[1]=3;
					}
				}
				else{
					susdata[1]=3;//效验失败
				}
				susdata[0]=WRITE_OTA_FILE;
				if(susdata[1]==2){
					event_type_code_save('U','O');
				}
				else if(susdata[1]==3){
					event_type_code_save('E','O');
				}
				sus_notify(susdata,2);
				// ota_file_stop();
				sys_wake_unlock(FULL_WAKE_LOCK);
				break;
			case MSG_EXIT_APP:
				// srv_manager_thread_exit("user_otasrv");
				processor->quit_mode=1;
			default:
				break;
			}
			if (msg.callback) {
				msg.callback(&msg, result, NULL);
			}
		}
		if(!processor->quit_mode){
			thread_timer_handle_expired();
		}
	}
	printk("user_otasrv quit\n");
	srv_manager_exit_service("user_otasrv");
}



static char __aligned(ARCH_STACK_PTR_ALIGN) user_otasrv_stack[OTA_FILE_STACK_SIZE];
SERVICE_DEFINE(user_otasrv, user_otasrv_stack, OTA_FILE_STACK_SIZE,
		OTA_FILE_PRIORITY, BACKGROUND_APP, NULL, NULL, NULL,
		user_otasrv_main);
