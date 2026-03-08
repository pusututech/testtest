#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <stdlib.h>
#include <signal.h>
#include <stdbool.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "porting.h"
#include "noise_cancel.h"
#include "userapp.h"
#include <os_common_api.h>
#include <stdio.h>
#include <string.h>
#include <file_stream.h>
#include <stream.h>
#include "mcu_ta202.h"
#include <drivers/console/uart_pipe.h>
#include <sys/ring_buffer.h>
#include <fs/fs.h>
#include "drivers/uart.h"
#include "sys_wakelock.h"
// #include "my_fs.h"
#define UPGRADE_DATA_BLOCK_SIZE    256
#define UPGRADE_FLASH_BLOCK_SIZE    (1024*8)//(UPGRADE_DATA_BLOCK_SIZE * 224) //56K
#define UPGRADE_IMGE_BLOCK_SIZE    (1024)

// #define BOOT_STAGE1_BAUD_GRUS 230400 // 大部分芯片都可以支持到 576000，不过处于通用的考虑，选择 230400
// #define BOOT_STAGE2_BAUD_GRUS 1000000 // 可配置的范围 115200 ~ 1500000，最好不要超过1000000 

typedef struct {
    unsigned short chip_id;
    unsigned char  chip_type;
    unsigned char  chip_version;

    unsigned short boot_delay;
    unsigned char  baud_rate;
    unsigned char  reserved_1;

    unsigned int   stage1_size;
    unsigned int   stage2_baud_rate;
    unsigned int   stage2_size;
    unsigned int   stage2_checksum;
    unsigned char  reserved[8];
}__attribute__((packed)) boot_header_t;

static boot_header_t boot_header;
static unsigned char data_buf[UPGRADE_FLASH_BLOCK_SIZE];

static unsigned char temp_boot_buf[UPGRADE_DATA_BLOCK_SIZE]={0};
static int boot_len = 0;


static unsigned char temp_fw_buf[UPGRADE_FLASH_BLOCK_SIZE]={0};
int fw_len = 0;

static int boot_info_baudrate[] = {300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200};
extern bool bat_power_flag;
extern uint32_t crc32 (uint32_t crc, const unsigned char/*Bytef*/ *p, unsigned int/*uInt*/ len);
extern int get_file_size(int *boot_len,int *fw_len);
extern unsigned long calculate_crc32_for_large_file(const char *file_path);
extern void show_reg(u8_t *data, u16_t length);
extern uint8_t uart_send;
static void print_bootheader(const boot_header_t *header)
{
    printk("chip_id %x\n", header->chip_id);
    printk("chip_type %x\n", header->chip_type);
    printk("chip_version %x\n", header->chip_version);
    printk("boot_delay %x\n", header->boot_delay);
    printk("baud_rate %d\n", boot_info_baudrate[header->baud_rate]);
    printk("stage1_size %d\n", header->stage1_size);
    printk("stage2_baud_rate %d\n", header->stage2_baud_rate);
    printk("stage2_size %d\n", header->stage2_size);
    printk("stage2_checksum %d\n", header->stage2_checksum);
}

static int is_little_endian(void)
{
    int a = 0x11223344;
    unsigned char *p = (unsigned char *)&a;

    return (*p == 0x44) ? 1 : 0;
}
static unsigned int switch_endian(unsigned int v)
{
    return (((v >> 0) & 0xff) << 24) | (((v >> 8) & 0xff) << 16) | (((v >> 16) & 0xff) << 8) | (((v >> 24) & 0xff) << 0);
}
static unsigned int be32_to_cpu(unsigned int v)
{
    if (is_little_endian())
        return switch_endian(v);
    else
        return v;
}
static int uart_wait_strings(const char *str, int timeout_ms)
{
    int i;
    int stringlen = strlen(str);
    uint64_t start_time, current_time, remain_time;
    char ch;

    start_time = get_time_ms();
    current_time = start_time;
    while (current_time < start_time + timeout_ms){
        remain_time = start_time + timeout_ms - current_time;
        for (i = 0; i < stringlen; i++) {
            if (uart_read_nonblock(&ch, remain_time) == 1) {
                if (ch == '\r')
                    ch = '\n';
                if (ch != str[i])
                    break;
            } else {
                break;
            }
            if (i + 1 == stringlen)
                return 0;
        }
        current_time = get_time_ms();
        os_sleep(1);
    }
    return -1;
}
static int parse_bootimg_header(void)
{
    printk("reading boot header ...\n");
    read_flash("/SD:/ta202_ota/grus.boot", temp_boot_buf, sizeof(boot_header));
    memcpy((unsigned char*)&boot_header, temp_boot_buf, sizeof(boot_header));

    boot_header.stage1_size  = be32_to_cpu(boot_header.stage1_size);
    boot_header.stage2_baud_rate = be32_to_cpu(boot_header.stage2_baud_rate);
    boot_header.stage2_size  = be32_to_cpu(boot_header.stage2_size);
    boot_header.stage2_checksum = be32_to_cpu(boot_header.stage2_checksum);

    print_bootheader(&boot_header);
    return 0;
}
static int download_bootimg_stage1(int stage2_baud)
{
    int wsize = 0;
    int len = 0;
    int size = 0;
    unsigned int stage2_baud_rate = stage2_baud;

    printk("start boot stage1 ...\n");

    size = boot_header.stage1_size;
    size = size / 4;
    data_buf[0] = 'Y';
    data_buf[1] = (size >> 0) & 0xFF;
    data_buf[2] = (size >> 8) & 0xFF;
    data_buf[3] = (size >> 16) & 0xFF;
    data_buf[4] = (size >> 24) & 0xFF;
    uart_write(data_buf, 5);

    if(boot_header.chip_type == 0x01)
        size = size * 4;

    printk("download boot stage1 ...\n");
	t_media_processor *processor = get_processor_struct();
	int ret;
	ret = fs_open(&processor->fs_ta202_ota, "/SD:/ta202_ota/grus.boot", FS_O_READ);
	if (ret) {
		printk("read flash ret:%d\n",ret);
		return ret;
	}
	if(fs_read(&processor->fs_ta202_ota, temp_boot_buf, sizeof(boot_header))==sizeof(boot_header)){
        while(wsize < size) {
            // len=read_flash("/NOR:/ta202_ota/grus.boot", temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);
            len = fs_read(&processor->fs_ta202_ota, temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);
            memcpy(data_buf, temp_boot_buf, len);
            uart_write(data_buf, len);
            wsize += len;
            os_sleep(1);
        }
    }
    else{
        printk("read boot_header err !\n");
    }
	// fs_close(&processor->fs_ta202_ota);

    printk("download size:%d, %d, waiting 'F' ...\n",size, wsize);
    if (uart_wait_strings("F", 10000) < 0) {
        printk("wait 'F' err !\n");
        return -1;
    }
    printk("get 'F' !\n");

    if (uart_wait_strings("wfb", 10000) != 0) {
		printk ("Wait for \"wfb\",please check UART receive !\n");
		return -1;
	}

    // ACK
    sprintf ((char *)data_buf, "OK");
    uart_write(data_buf, strlen((char *)data_buf));

    data_buf[0] = (stage2_baud_rate >>  0) & 0xff;
    data_buf[1] = (stage2_baud_rate >>  8) & 0xff;
    data_buf[2] = (stage2_baud_rate >> 16) & 0xff;
    data_buf[3] = (stage2_baud_rate >> 24) & 0xff;
    uart_write(&data_buf[0], 4);

    // Wait for the completion of the previous data transmission
    if (uart_wait_strings("OK", 10000) != 0) {
        printk ("Wait for \"OK\",please check UART receive !\n");
        return -1;
    }

    ///// stage1 running, change baudrate /////
    printk ("stage2 baud :  %d\n", stage2_baud_rate);
    // if (uart_config(stage2_baud_rate, 8, 1, 'N') <= 0) {
    //     printk("Uart config error!\n");
    //     return -1;
    // }

    printk("wait \"GET\" ...\n");
    if (uart_wait_strings("GET", 10000) < 0) {
        printk("wait 'GET' err !\n");
        return -1;
    }
    printk("get \"GET\" !\n");

    data_buf[0] = 'O';
    data_buf[1] = 'K';
    uart_write(data_buf, 2);

    printk("boot stage1 ok !\n");

    return 0;
}

static int download_bootimg_stage2(void)
{
    unsigned int checksum = 0;
    unsigned int stage2_size = 0;
    int len = 0;
    int wsize = 0;

    printk("start boot stage2 ...\n");

    stage2_size = boot_header.stage2_size;
    checksum = boot_header.stage2_checksum;
    printk("stage2_size = %u, checksum = %u\n", stage2_size, checksum);

    if (checksum  == 0 || stage2_size == 0) {
        printk("stage2_size or checksum err !\n");
        return -1;
    }

    data_buf[0] = 'S';
    uart_write(data_buf, 1);
    uart_write((const unsigned char *)&checksum, 4);
    uart_write((const unsigned char *)&stage2_size, 4);

    printk("waiting \"ready\" ...\n");
    if(uart_wait_strings((const unsigned char*)"ready", 10000) < 0) {
        printk("wait ready error !\n");
        return -1;
    }
    printk("get \"ready\"\n");

    printk("download boot stage2 ...\n");
	t_media_processor *processor = get_processor_struct();
	
    while(wsize < stage2_size) {
        // len=read_flash("/NOR:/ta202_ota/grus.boot", temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);
        len = fs_read(&processor->fs_ta202_ota, temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);

        memcpy(data_buf, temp_boot_buf, len);
        uart_write(data_buf, len);
        wsize += len;
    }
	fs_close(&processor->fs_ta202_ota);


    // while(wsize < stage2_size) {
    //     len=read_flash("/NOR:/ta202_ota/grus.boot", temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);
    //     memcpy(data_buf, temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);
    //     uart_write(data_buf, len);
    //     wsize += len;
    // }

    printk("download size: %d, waiting 'O' ...\n", wsize);
    if(uart_wait_strings((const unsigned char*)"O", 10000) < 0) {
        printk("wait 'O' err !\n");
        return -1;
    }
    printk("get 'O' !\n");

    printk("waiting \"boot>\" ...\n");
    if(uart_wait_strings((const unsigned char*)"boot>", 10000)) {
        printk("wait \"boot>\" err !\n");
        return -1;
    }
    printk("get \"boot>\" !\n");

    printk("boot stage2 ok !\n");

    return 0;
}

typedef struct {
    unsigned int img_size;
}flash_img_info_t;


static int download_flashimg(void)
{
    // int wsize = 0;
    int len = 0;
	uint32_t crc_cal;
    flash_img_info_t info = {0};


    printk("start flash image ...\n");

    info.img_size = fw_len;
    printk("flash image size = %d\n", info.img_size);

    if(info.img_size == 0) {
        printk("flash image size err !\n");
        return -1;
    }

    memset(data_buf, 0, sizeof(data_buf));
    len = sprintf((char*)data_buf, "serialdown %d %d %d\n", 0, info.img_size, UPGRADE_FLASH_BLOCK_SIZE);
    printk("len = %d, data_buf = %s\n", len, data_buf);
    uart_write(data_buf, len);

    crc_cal = calculate_crc32_for_large_file("/SD:/ta202_ota/mcu_ota.bin");
    uart_write((uint8_t *)&crc_cal, 4);
    printk("crc_cal = %u\n", crc_cal);
    printk("waiting \"~sta~\" ...\n");
    if(uart_wait_strings((const unsigned char*)"~sta~", 10000) < 0) {
        printk("wait ~sta~ err !\n");
        return -1;
    }
    printk("get \"~sta~\" !\n");

    printk("download flash image ...\n");


    int total_size = info.img_size;
    int xfer_size = 0;
    int total_xfer_size=0;
	t_media_processor *processor = get_processor_struct();
	int ret;
	ret = fs_open(&processor->fs_ta202_ota, "/SD:/ta202_ota/mcu_ota.bin", FS_O_READ);
	if (ret) {
		printk("read flash ret:%d\n",ret);
		return ret;
	}
    // while(wsize < stage2_size) {
    //     // len=read_flash("/NOR:/ta202_ota/grus.boot", temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);
    //     len = fs_read(&processor->fs_ta202_ota, temp_boot_buf, UPGRADE_DATA_BLOCK_SIZE);

    //     memcpy(data_buf, temp_boot_buf, len);
    //     uart_write(data_buf, len);
    //     wsize += len;
    // }
    while (total_size > 0) {
		// xfer_size = total_size > UPGRADE_FLASH_BLOCK_SIZE ? UPGRADE_FLASH_BLOCK_SIZE : total_size;
        // read_flash("/NOR:/ta202_ota/ta202_mcu_NOR:.bin", temp_fw_buf, UPGRADE_FLASH_BLOCK_SIZE);
        for(int i = 0; i < 8; i++){
            xfer_size = fs_read(&processor->fs_ta202_ota, &temp_fw_buf[UPGRADE_IMGE_BLOCK_SIZE*i], UPGRADE_IMGE_BLOCK_SIZE);
            printk("total_size = %d, xfer_size = %d", total_size, xfer_size);
		    uart_write(&temp_fw_buf[UPGRADE_IMGE_BLOCK_SIZE*i], xfer_size);
            total_xfer_size+= xfer_size;
        }
        printk("total_xfer_size = %d\n", total_xfer_size);
		// finish
        printk("waiting \"~fin~\" ...\n");
		if(uart_wait_strings((const unsigned char*)"~fin~", 10000) < 0)
		{
            printk("wait \"~fin~\" err !\n");
            return -1;
        }
        printk("get \"~fin~\" !\n");

		total_size -= total_xfer_size;
        total_xfer_size=0;
        // start
        if(total_size > 0)
        {
            printk("waiting \"~sta~\" ...\n");
		    if(uart_wait_strings((const unsigned char*)"~sta~", 10000) < 0) {
                printk("wait ~sta~ err !\n");
                return -1;
            }
            printk("get \"~sta~\" !\n");
        }
	}

    if (uart_wait_strings("[Result]:", 3000) != 0 || uart_wait_strings("SUCC", 2000) != 0) {
        printk ("download failed\n");
        return -1;
    }
    fs_close(&processor->fs_ta202_ota);
    printk("flash image ok !\n");

    return 0;
}

// use cmd: ./main.elf /dev/ttyUSB0

#define TA202_OTA_STACK_SIZE			2048
#define TA202_OTA_PRIORITY 			    3

K_THREAD_STACK_DEFINE(ta202_ota_task_stack, TA202_OTA_STACK_SIZE);
struct k_thread ta202_ota_thread;
k_tid_t ta202_ota_k_tid;
#define UART_BUF_UA202_OTA_LEN 				(1024 )
#define UART_BUF_UA202_OTA_RINGBUFF_LEN 	(1024 )
uint8_t uart_buf_ua202_ota[UART_BUF_UA202_OTA_LEN];
uint8_t uart_buf_ua202_ota_ringbuff[UART_BUF_UA202_OTA_LEN];
uint8_t uart_buf_get_version[1024];
uint8_t uart_buf_get_version_ringbuff[1024];
uint8_t uart_set_record_gain_ringbuff[1024];
struct ring_buf ringbuf_OTA;


struct ring_buf ringbuf_get_version;
struct ring_buf uart_set_record_gain;
;
char * uart_recv_ver;
static u8_t * uart_rev(u8_t * buf, size_t * off)
{
    static u32_t sum_len = 0;
	u32_t i = 0;
    char * ver_buff=NULL;
    t_media_processor *processor = get_processor_struct();
    switch (processor->ta202_uart_callback)
    {
    case 0:
        {
            if(buf == NULL) return buf;
            if(i > 0)
            {
                *off = 0;
            }
        }
        break;
    case 1:
        {
            if(buf == NULL) return buf;
            i = ring_buf_put(&ringbuf_get_version, (const uint8_t *)buf, (u32_t)*off);
            if(i > 0)
            {
                *off = 0;
            }
            sum_len+=i;
            if(sum_len>=500){
                // ring_buf_get(&ringbuf_get_version,uart_buf_get_version,sum_len);
                printk("uart_rev_ver:%s\n",uart_buf_get_version_ringbuff);
                ver_buff = strstr(uart_buf_get_version_ringbuff,"Version : [");
                if(ver_buff!=NULL){
                    ver_buff=strchr(ver_buff,'[')+1;
                    snprintf(&processor->MCU_202_Ver[0], 5, "%s", (char*)ver_buff);
                    printk("MCU_202_Ver:%s\n",&processor->MCU_202_Ver[0]);
                    // sys_write32(0x1000,GPION_CTL(dev_202_tx));//手动配一次
                    // sys_write32(0x1000,GPION_CTL(dev_202_rx));//手动配一次
                    k_delayed_work_submit(&processor->user_dwork[TA202_VER_GET_OK], K_MSEC(2));
                    
                }
                sum_len=0;
            }
        }
        break;
    case 2:
        {
            if(buf == NULL) return buf;
            i = ring_buf_put(&ringbuf_OTA, (const uint8_t *)buf, (u32_t)*off);
            if(i > 0)
            {
                *off = 0;
            }
            return buf;
        }

    default:
        break;
    }

	return buf;
}	
static void ta202_ver_get_ok_work_cb(struct k_work *work){
    struct app_msg msg = {0};
    msg.type= MSG_DEV_VERSION_GET;
    msg.cmd=202;
    send_async_msg("userapp", &msg);
}
void uart_rev_ver_init(void){
    t_media_processor *processor = get_processor_struct();
    const struct device * dev=NULL;
    dev = device_get_binding(CONFIG_UART_2_NAME);
    uart_config_get(dev,&processor->uart_202_cfg);
    processor->uart_202_cfg.baudrate=115200;
    uart_configure(dev,&processor->uart_202_cfg);
    os_sleep(5);
    memset(uart_buf_get_version,0,1024);
    memset(uart_buf_get_version_ringbuff,0,1024);
    processor->ta202_uart_callback=1;
    if(!processor->user_dwork_flag[TA202_VER_GET_OK]){
        k_delayed_work_init(&processor->user_dwork[TA202_VER_GET_OK], ta202_ver_get_ok_work_cb);
        processor->user_dwork_flag[TA202_VER_GET_OK]=1;
    }
    printk("uart_rev_ver_init\n");
    ring_buf_reset(&ringbuf_get_version);
    // sys_write32(0x1000,GPION_CTL(dev_202_tx));//手动配一次
    // sys_write32(0x00003127,GPION_CTL(dev_202_rx));//手动配一次
    RET_MCU;
    // POWER_ON_MODE;
}
static void uart_send_202_mode(uint8_t *data,uint8_t len,uint8_t record_continue){
    t_media_processor *processor = get_processor_struct();
    const struct device * dev=NULL;
    // sys_write32(0x00003127,GPION_CTL(dev_202_tx));//手动配一次
    // sys_write32(0x1000,GPION_CTL(dev_202_rx));//手动配一次
    //修改波特率
    dev = device_get_binding(CONFIG_UART_2_NAME);
    uart_config_get(dev,&processor->uart_202_cfg);
    processor->uart_202_cfg.baudrate=115200;
    uart_configure(dev,&processor->uart_202_cfg);
    SET_MCU_STATE(0,1);
    processor->ta202_uart_callback=0;
    os_sleep(5);
    uart_write(data,len);
    show_reg(data,len);
    os_sleep(10);
    if(!processor->ta202_uart_connect){
        if(record_continue){
            SET_MCU_STATE(0,0);
        }
        else{
            set_202_power_onoff(0);//202掉电
            SET_MCU_STATE(1,0);
        }
    }

    // sys_write32(0x1000, GPION_CTL(dev_202_tx));//配置成高阻
    // sys_write32(0x1000, GPION_CTL(dev_202_rx));//配置成高阻
    
}
static void ta202_poweron_uart_send_work_cb(struct k_work *work){
    t_media_processor *processor = get_processor_struct();
    uart_send_202_mode(processor->ta202_uart_send_ptr,processor->ta202_uart_send_len,processor->ta202_uart_send_flag);
    if(processor->ta202_uart_connect==1){
        processor->ta202_uart_connect=0;
        printk("uart_send_poweron connect\n");
        if(processor->user_mode==0){
            uart_send=101;
        }else if(processor->user_mode==1){
            uart_send=201;
        }else if(processor->user_mode==2){
            uart_send=202;
        }
        printk("uart_send_mode:%d \n",processor->user_mode);
        uart_send_poweron(&uart_send,1,1,5);
    }
    sys_wake_unlock(FULL_WAKE_LOCK);
}

void uart_send_poweron(uint8_t *data,uint8_t len,uint8_t record_continue, uint32_t time){
    t_media_processor *processor = get_processor_struct();
    if(!processor->user_dwork_flag[TA202_POWERON_UART_SEND]){
        k_delayed_work_init(&processor->user_dwork[TA202_POWERON_UART_SEND], ta202_poweron_uart_send_work_cb);
        processor->user_dwork_flag[TA202_POWERON_UART_SEND]=1;
    }
    set_202_power_onoff(1);
    processor->ta202_uart_send_ptr=data;
    processor->ta202_uart_send_len=len;
    processor->ta202_uart_send_flag=record_continue;
    sys_wake_lock(FULL_WAKE_LOCK);
    k_delayed_work_submit(&processor->user_dwork[TA202_POWERON_UART_SEND], K_MSEC(time));
}


void user_art_init(void){
    ring_buf_init(&uart_set_record_gain,UART_BUF_UA202_OTA_RINGBUFF_LEN,uart_set_record_gain_ringbuff);
    ring_buf_init(&ringbuf_get_version,UART_BUF_UA202_OTA_RINGBUFF_LEN,uart_buf_get_version_ringbuff);
    ring_buf_init(&ringbuf_OTA,UART_BUF_UA202_OTA_RINGBUFF_LEN,uart_buf_ua202_ota_ringbuff);
    uart_pipe_register(uart_buf_ua202_ota, 1024, &uart_rev);//register uart
}
static void ta202_ota_mian(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
    //if (argc < 5) 
    //{
    //    printk("please use cmd: ./main.elf uart_dev download_baud boot_name flash_name\n");
    //    return -1;
    //}

    int stage1_baud = 230400;
    int stage2_baud = 230400;//atoi(argv[2]);
    t_media_processor *processor = get_processor_struct();
    printk ("shgu baud\n");
    // boot_len = read_flash("NOR:/ta202_ota/grus.boot", boot_buf, sizeof(boot_buf));//两个文件存放在u盘里一起烧录进去
    // fw_len = read_flash("NOR:/ta202_ota/ta202_mcu_NOR:.bin", fw_buf, sizeof(fw_buf));
    get_file_size(&boot_len,&fw_len);
    //if (uart_init(argv[1]) < 0) {
    //  printk("Uart init error! \n");
    //   goto release;
    //}
    processor->ta202_uart_callback=2;
    printk ("stage1 baud :  %d\n", stage1_baud);

    // if(uart_config(stage1_baud, 8, 1, 'N') <= 0) {
    //     printk("Uart config error! \n");
    //     goto release;
    // }

    reboot_chip();
    int retry_times = 100000; // 超时参数，参考者可以根据自己的实际情况修改，尽量给足够大的时间为好
    unsigned char get_char;
    int ret;
    unsigned char send_char = 0xef;
    while (1){
        RET_MCU;
        uart_write(&send_char, 1);
        while (1)
        {
            ret = uart_try_read(&get_char, 1);
            printk("get_char = %x\n", get_char);
            if (ret)
                if (get_char == 'M')
                    break;
            uart_write(&send_char, 1);
            os_sleep(10);
            if(retry_times <= 0){
                printk("wait M timeout\n");
                retry_times= 1000;
                printk("restart\n");
            }
            retry_times--;
        }
        printk("get M message\n");
        parse_bootimg_header();
        if(download_bootimg_stage1(stage2_baud) < 0) {
            printk("download_bootimg_stage1 faild !\n");
        }
        if(download_bootimg_stage2() < 0) {
            printk("download_bootimg_stage2 faild !\n");
        }
        if(download_flashimg() < 0) {
            printk("download_flashimg faild !\n");
        }
        else{
            set_202_power_onoff(0);//202断电
            ret = fs_unlink("/SD:/ta202_ota/mcu_ota.bin");//ota成功删除文件mcu_ota.bin
            if (ret < 0) {
                printk("Failed to delete file: %d\n", ret);
            } else if(ret==0){
                printk("File mcu_ota.bin deleted successfully.\n");
            }
            ota_state_send(0);//ota success close thread
        }
        os_sleep(10);
    }
}

static k_tid_t start_ta202_ota_task(void)
{
	return k_thread_create(&ta202_ota_thread, ta202_ota_task_stack, TA202_OTA_STACK_SIZE, 
		(void(*) (void *, void *, void *)) ta202_ota_mian, NULL, NULL, NULL, 
		TA202_OTA_PRIORITY, 0, K_NO_WAIT);
}

void pro_start_ta202_ota_task_start(void){
    ta202_ota_k_tid=start_ta202_ota_task();
}

void pro_stop_ta202_ota_task_stop(void){
    k_thread_abort(ta202_ota_k_tid);
}