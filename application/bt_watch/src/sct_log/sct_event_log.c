
/*
 * ==============================================================================
 * 系统事件日志代码说明 - 录音卡事件追踪系统
 * ==============================================================================
 *
 * 功能说明:
 * event_type_code_save(char type, uint8_t code) 用于记录系统运行状态和关键操作
 * 这些日志对于调试、故障排查和系统监控非常重要
 *
 * 事件类型分类:
 *
 * ============== 'U' (User Operations - 用户操作) ==============
 * 'U','3'  : 录音开始
 * 'U','4'  : 录音结束
 * 'U','5'  : 录音暂停
 * 'U','6'  : 录音恢复
 * 'U','7'  : 文件上传
 * 'U','8'  : 文件列表查询
 * 'U','9'  : WiFi打开
 * 'U','A'  : WiFi关闭
 * 'U','B'  : WiFi状态查询
 * 'U','C'  : 绑定操作
 * 'U','D'  : 解绑操作
 * 'U','E'  : 绑定成功
 * 'U','F'  : 解绑成功
 *
 * ============== 'E' (Error Events - 错误事件) ==============
 * 'E','3'  : 录音开始失败
 * 'E','4'  : 录音结束失败
 * 'E','7'  : 文件上传失败
 * 'E','A'  : WiFi关闭失败
 *
 * ============== 0xA0 (System Operations - 系统操作) ==============
 * 0xA0,0x01: 录音启动信号接收到
 * 0xA0,0x04: 录音文件查询开始
 * 0xA0,0x05: 录音文件查询成功
 * 0xA0,0x06: 录音文件查询失败
 * 0xA0,0x07: 录音文件传输开始
 * 0xA0,0x08: 录音文件传输结束
 * 0xA0,0x09: 录音文件删除开始
 * 0xA0,0x0A: 录音文件删除成功
 * 0xA0,0x0B: 录音文件上传成功
 * 0xA0,0x0C: 录音文件删除完成
 * 0xA0,0x0D: 录音文件删除失败
 * 0xA0,0x0E: 系统重启事件
 * 0xA0,0x0F: WiFi文件传输启动
 * 0xA0,0x10: WiFi文件传输成功
 * 0xA0,0x11: WiFi文件传输失败
 * 0xA0,0x12: WiFi SSID设置开始
 * 0xA0,0x13: WiFi SSID设置完成
 * 0xA0,0x14: WiFi密码设置开始
 * 0xA0,0x15: WiFi密码设置完成
 * 0xA0,0x16: WiFi模式设置开始
 * 0xA0,0x17: WiFi模式设置完成
 * 0xA0,0x18: 时间同步开始
 * 0xA0,0x19: RTC时间设置开始
 * 0xA0,0x1A: RTC时间设置完成
 * 0xA0,0x1B: RTC时间配置开始
 * 0xA0,0x1C: RTC时间配置完成
 * 0xA0,0x1D: 文件传输配置
 * 0xA0,0x1E: 音频增益设置
 * 0xA0,0x1F: 设备模式切换
 * 0xA0,0x45: 数据重传开始
 * 0xA0,0x46: 录音传输启动
 * 0xA0,0x4A: 特殊功能触发
 *
 * ============== 0xE0+ (Debug Events - 调试事件) ==============
 * 0xE0,code: 系统错误码记录 (code为具体错误码)
 * 0xE3,num: 文件数量记录 (num为文件数量)
 *
 * ============== Recording Control - 录音控制相关 ==============
 * (已在noise_cancel.c中使用的事件)
 * 0xA0,0x46: 录音启动控制 (AAC206/TA202)
 * 0xAA,0x0c: AAC206录音停止
 * 0xAA,0x0d: ATS3089直采录音停止
 */

#include <zephyr/types.h>
#include <stddef.h>
#include <string.h>
#include <sys/printk.h>
#include <zephyr.h>

#include <drivers/nvram_config.h>
#include <drivers/flash.h>
#include <soc.h>

#include "sct_misc.h"
#include <drivers/rtc.h>

#include "sct_event_log.h"
#include "sus.h"
#include <stream.h>
#include "ringbuff_stream.h"
// #include "noise_cancel.h"
static uint32_t event_log_address;
static uint32_t data_read_offset=0;
const struct device * dev_nvram;
static uint8_t BLE_data[3];
//extern int snprintf_rom(char * , size_t , const char *, ...) ;
extern int snprintf(char * , int , const char *, ...) ;


uint32_t get_event_log_addr(void)
{
	return event_log_address;
}

inline static uint32_t search_event_log_addr(void)
{
	uint32_t i;
	uint8_t value[3];
	//NVRAM_Init();
	for(i=EVENT_LOG_START_ADDR;i<EVENT_LOG_END_ADDR;i++)
	{
		flash_read(dev_nvram,i,&value[0],3);
		if(value[0]==0xff&&value[1]==0xff&&value[2]==0xff&&i==EVENT_LOG_START_ADDR){
			return EVENT_LOG_START_ADDR;
		}
		else if(value[0]==0xfe&&value[1]==0xff&&value[2]==0xff){
			return i+1;
		}
	}
	return EVENT_LOG_START_ADDR;
}

#if EN_EVENT_PRINT
void print_event_log(void)
{
	uint32_t i;
	uint8_t value;
	//NVRAM_Init();
	for(i=EVENT_LOG_START_ADDR;i<EVENT_LOG_END_ADDR;i++)
	{
		flash_read(dev_nvram,i,&value,1);
		if(value==0xff) break;
		else printk("%c",value);
	}
	
}
#endif

void event_logger_init(void)
{	
	if(dev_nvram==NULL){
		dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
	}

	event_log_address = search_event_log_addr();
	printk("event begin %x\n",event_log_address);
}
/**
 *  @brief  Erase event log flash memory
	#define EVENT_LOG_START_ADDR 		0x76000
	#define EVENT_LOG_END_ADDR 			0x79FFF
 *  @return  0 on success, negative errno code on fail.
 */
 void event_logger_reset(void)
{
	if(dev_nvram==NULL){
		dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
	}
	myPrint("Erase events\n");
	flash_erase(dev_nvram, EVENT_LOG_START_ADDR, EVENT_LOG_END_ADDR-EVENT_LOG_START_ADDR);
	
	event_log_address = EVENT_LOG_START_ADDR;
	data_read_offset=0;
}
#if(USERAPP_USELOG==0)
void event_save(void *data, uint8_t len)
{
	uint32_t now;

	if((event_log_address+9+len>EVENT_LOG_END_ADDR)||(event_log_address<EVENT_LOG_START_ADDR)){
		myPrint("event overange@0x%x\n",event_log_address);
		//event_log_address+=len;	
		return;
	}
	
	now =  cct_rtc_read();//RTC_GetTime();
	unsigned char source[]={now>>24,now>>16,now>>8,now};

	char bufString[9];

	ByteToHexStr(source, bufString,4); //8 char
	bufString[8]=':';
	myFlash_write(dev_nvram, event_log_address, bufString, 9); 
	
	event_log_address+=9;//"time:"saved
	myFlash_write(dev_nvram, event_log_address, data, len); 
	event_log_address+=len;	
}
#else
uint64_t get_u64_time(void ){
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	uint32_t time;	struct rtc_time times={0};
	rtc_get_time(rtc, &times);
	rtc_tm_to_time( &times,&time);
    return (uint64_t)((uint64_t)(time-28800)*1000+times.tm_ms);
}
void event_save(void *data, uint8_t len)
{
	uint64_t now;
	t_media_processor *processor = get_processor_struct();
	if(dev_nvram==NULL){
		dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
	}
	if((event_log_address+5+len>EVENT_LOG_END_ADDR)||(event_log_address<EVENT_LOG_START_ADDR)){
		//event_log_address+=len;	
		printk("event overange@0x%x\n",event_log_address);
		BLE_data[0]=0xf8;BLE_data[1]=0x03;//日志已经满了。
		sus_notify(BLE_data,2);
		return;
	}
	now =  get_u64_time();//cct_rtc_read();//RTC_GetTime();
	unsigned char source[5]={now>>32,now>>24,now>>16,now>>8,now};
	// for( int i=0; i<5; i++ ){//转换一下不要时间与结束符0xfe冲突
	// 	if(source[i]==0xfe){
	// 		source[i]=0xfd;
	// 	}
	// }

	// show_reg(source,5);
	// myFlash_write(dev_nvram, event_log_address, source, 5); 
	
	// event_log_address+=5;//"time:"saved
	// myFlash_write(dev_nvram, event_log_address, data, len); 
	// event_log_address+=len;	
	stream_write(processor->log_write_stream, source, 5);
	stream_write(processor->log_write_stream, data, len);

}
#endif


/*
 * 事件日志读取函数 - 从存储中读取记录的事件
 *
 * @param offset: 读取偏移地址(相对EVENT_LOG_START_ADDR)
 * @param events: 数据缓冲区
 * @param nBytes: 读取字节数
 *
 * 在完整流程中的角色:
 * 保存事件 -> NVRAM存储 -> 读取事件 -> 传输到APP/调试工具
 *
 * 使用场景:
 * 1. 故障排查时读取历史事件
 * 2. 生产测试收集设备状态
 * 3. 用户技术支持时获取设备日志
 */
void event_read(uint32_t offset,void *events, uint8_t nBytes)
{
	if(dev_nvram==NULL){
		dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
	}
	flash_read(dev_nvram,EVENT_LOG_START_ADDR+offset,events,nBytes);
}


//#define EVENT_MES_ERR(code)		event_err_code_save('M',code)
#if(USERAPP_USELOG==0)
void event_err_code_save(char type,uint8_t code)

{	char evt_str[]="EFF\n";	
	snprintf(evt_str, sizeof(evt_str), "%c%02X\n", type,code);
	
	event_save(evt_str,4);
}

void event_code_save(char type,uint8_t *data, uint8_t len)

{
	char evt_str[10],tmp[4];	

	evt_str[0]=type;
	SwapByte((uint8_t*)tmp, data, len);
	ByteToHexStr((uint8_t*)tmp, evt_str+1, len*2);
	evt_str[len*2+1]='\n';
	event_save(evt_str,len*2+2);
}
#else
/*
 * ==============================================================================
 * 事件类型代码保存函数 - 实现详解
 * ==============================================================================
 *
 * 函数功能:
 * 将事件类型和代码保存到非易失性存储中，用于系统调试和故障追踪
 *
 * 参数定义原理:
 * - type (char): 事件类型标识符
 *   * 字符类型(A-Z): 表示不同功能域的操作
 *   * 数值类型(0xA0等): 表示高8位的系统级操作
 * - code (uint8_t): 事件代码
 *   * 低8位编码，支持256种不同的事件
 *
 * 为什么使用这种设计:
 * 1. 紧凑存储: 每个事件只占4字节(type+code+endmark)
 * 2. 快速查找: 按类型分类便于查询过滤
 * 3. 扩展性好: 支持不同前缀的事件分类
 * 4. 容错性高: 有明确的结束标记(0xFE)
 *
 * 数据格式:
 * [type][code][0xFE][0xFE] -> 写入NVRAM持久化存储
 *
 * 设计来源:
 * - 基于项目长期开发和调试积累的经验
 * - 标准化的事件分类有助于问题快速定位
 * - 二进制格式便于嵌入式环境高效存储
 */
void event_type_code_save(char type,uint8_t code)
{	
	t_media_processor *processor = get_processor_struct();
	if(processor->log_onoff){
		printk("event log start\n");
		char evt_str[]="EFF\n";
		evt_str[0]=type;
		evt_str[1]=code;
		evt_str[2]=0xFE;
		evt_str[3]=0xFE;
		event_save(evt_str,4);
		printk("event log end\n");
	}
}

void event_code_save(char type,uint8_t code,uint8_t *data, uint8_t len)
{
	t_media_processor *processor = get_processor_struct();
	if(processor->log_onoff){
		printk("event log start\n");
		char evt_str[]="EFF\n";
		evt_str[0]=type;
		evt_str[1]=code;
		evt_str[2]=0xFE;
		evt_str[3]=0xFE;
		if(dev_nvram==NULL){
			dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
		}

		if((event_log_address+9>EVENT_LOG_END_ADDR)||(event_log_address<EVENT_LOG_START_ADDR)){
			//event_log_address+=len;	
			printk("event overange@0x%x\n",event_log_address);
			BLE_data[0]=0xf8;BLE_data[1]=0x03;//日志已经满了。
			sus_notify(BLE_data,2);
			return;
		}
		if(len>5){
			printk("event len overange %d\n",len);
			return;
		}
		uint8_t data_temp[5]={0};
		memcpy(data_temp,data,len);
		stream_write(processor->log_write_stream, data_temp, 5);
		stream_write(processor->log_write_stream, evt_str, 4);
		printk("event log end\n");
	}
}
#endif
int flash_force_read(uint32_t offset,void *data, uint8_t nBytes)
{
	if(dev_nvram==NULL){
		dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
	}
	return flash_read(dev_nvram,offset,data,nBytes);
}

int myFlash_write(const struct device * dev, off_t offset, 
	const void * data, size_t len)
{
	if((offset <EVENT_LOG_START_ADDR ) || (offset > EVENT_LOG_END_ADDR))
	{
		myPrint("err:write@0x%lx\n", offset);
		return - 5;
	}
	if(dev==NULL){
		printk("dev is NULL\n");
		return -1;
	}
//	myPrint("myWrite, %d bytes, 0x%x\n", len, offset);
	return flash_write(dev, offset, data, len);
}

int event_all_log_read(void *data, uint32_t nBytes)
{	
	uint32_t data_len;
	int ret;
	if(dev_nvram==NULL){
		dev_nvram = device_get_binding(CONFIG_SDFS_NOR_DEV_NAME);
	}
	if(EVENT_LOG_START_ADDR+data_read_offset+nBytes>event_log_address){
		data_len=event_log_address-EVENT_LOG_START_ADDR-data_read_offset;
	}
	else data_len=nBytes;
	ret = flash_read(dev_nvram,EVENT_LOG_START_ADDR+data_read_offset,data,data_len);
	if(ret==0){
		data_read_offset+=nBytes;
	}else{
		printk("event_all_log_read flash read fail %d\n",ret);
		data_len=0;
	}
	return data_len;
}
static char coredump_ring_buf[1024 * 32];
io_stream_t coredump_log_stream_open(void){
	t_media_processor *processor = get_processor_struct();
	int ret;
	memset(coredump_ring_buf,0,sizeof(coredump_ring_buf));
	processor->coredump_stream = ringbuff_stream_create_ext(coredump_ring_buf, sizeof(coredump_ring_buf));
	if(processor->coredump_stream == NULL){
		printk("opus_stream_create_ext FAIL\n");
		return NULL;
	}
	ret = stream_open(processor->coredump_stream, MODE_IN_OUT);
	if(ret){
		printk("opus_stream_open_ext FAIL\n");
		stream_destroy(processor->coredump_stream);
		return NULL;
	}
	return processor->coredump_stream;
}

int coredump_log_stream_close(void){
	t_media_processor *processor = get_processor_struct();
	stream_close(processor->coredump_stream);
	stream_destroy(processor->coredump_stream);
	return 0;
}

#define LOG_WRITE_STACK_SIZE		2048
#define LOG_WRITE_PRIORITY 		9

K_THREAD_STACK_DEFINE(LOG_WRITE_TASK_STACK, LOG_WRITE_STACK_SIZE);
struct k_thread au_log_write_thread;
k_tid_t log_write_k_tid;
static char log_write_buf[1024*4];
static char log_temp_buf[1024*4];
static void log_write_task(void *p1, void *p2, void *p3)
{
	t_media_processor *processor = get_processor_struct();
	int ret = 0;
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	while (1) {
		if(processor->report_ble_test!=2&&processor->report_ble_test!=3){//不在获取日志
			if(processor->log_onoff){//日志功能已经打开
				if(processor->log_write_stream!=NULL){//数据流已经初始化
					ret = stream_read(processor->log_write_stream,log_temp_buf,128);
					if(ret>0){
						if(myFlash_write(dev_nvram, event_log_address, log_temp_buf, ret)==0){
							event_log_address += ret;
						}
						else{
							printk("log write nor flash fail %d\n",ret);
							os_sleep(200);
						}
					}else if(ret<0){
						printk("log write stream read fail %d\n",ret);
						os_sleep(200);
					}
					else if(ret==0){//没有数据或者数据少于128
						ret = stream_get_length(processor->log_write_stream);
						ret = stream_read(processor->log_write_stream,log_temp_buf,ret);
						if(ret>0){
							if(myFlash_write(dev_nvram, event_log_address, log_temp_buf, ret)==0){
								event_log_address += ret;
							}
							else{
								printk("log write nor flash fail %d\n",ret);
								os_sleep(200);
							}
						}
					}
				}
			}
		}
		os_sleep(500);
	}
}

k_tid_t start_log_write_task(void)
{
	return k_thread_create(&au_log_write_thread, LOG_WRITE_TASK_STACK, LOG_WRITE_STACK_SIZE,
		(void(*) (void *, void *, void *)) log_write_task, NULL, NULL, NULL,
		LOG_WRITE_PRIORITY, 0, K_NO_WAIT);
}

int log_write_srv_init(void){
	t_media_processor *processor = get_processor_struct();
	int ret;
	log_write_k_tid = start_log_write_task();
	k_thread_name_set(log_write_k_tid, "log_write_thread");
	processor->log_write_stream = ringbuff_stream_create_ext(log_write_buf, sizeof(log_write_buf));
	if(processor->log_write_stream == NULL){
		printk("log_write_stream create FAIL\n");
	}
	ret = stream_open(processor->log_write_stream, MODE_IN_OUT);
	if(ret){
		printk("log_write_stream open FAIL\n");
		goto err_exit;
	}
	return 0;
	err_exit :
	if(processor->log_write_stream){
		close_stream(processor->log_write_stream);
	}
	return -1;
}

int log_write_surplus_data(void){
	int ret;
	t_media_processor *processor = get_processor_struct();
	ret = stream_get_length(processor->log_write_stream);
	ret = stream_read(processor->log_write_stream,log_temp_buf,ret);
	if(ret>0){
		if(myFlash_write(dev_nvram, event_log_address, log_temp_buf, ret)==0){
			event_log_address += ret;
			printk("log write address:%d\n",event_log_address);
		}
		else{
			printk("log write nor flash fail %d\n",ret);
		}
	}
	return ret;
}