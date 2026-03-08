/*
 * ==============================================================================
 * 录音卡项目 - AAC206 (Syntiant NDP120) 低功耗录音芯片驱动
 * ==============================================================================
 * 
 * 芯片架构:
 * - Syntiant NDP120 是一款超低功耗AI音频处理器
 * - 集成MCU + DSP + NN(神经网络) 三合一架构
 * - 支持PDM麦克风输入，内置音频预处理和特征提取
 * - 可通过SPI接口与主控(ATS3089)通信
 * 
 * 在此项目中的角色:
 * 1. 作为低功耗录音芯片，负责持续监听和录音
 * 2. 内置Opus编码器，可直接输出压缩音频数据
 * 3. 通过SPI接口将编码后的音频数据传输给主控
 * 4. 由主控通过WiFi/BLE发送到手机App
 * 
 * 音频数据流:
 * PDM麦克风 -> NDP120内部ADC -> DSP处理 -> Opus编码 -> SPI传输 -> 主控 -> WiFi/BLE -> App
 */

/*
 * C & POSIX headers
 */
// #include <assert.h>
// #include <inttypes.h>
// #include <stdbool.h>
// #include <sys/types.h>
// #include <sys/wait.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "drivers/spi.h"
#include "board_cfg.h"
#include <kernel.h>
/*
 * Syntiant NDP ILib headers
 */
#include <syntiant_ilib/syntiant_ndp.h>
#include <syntiant_ilib/syntiant_ndp120.h>
#include <syntiant_ilib/syntiant_ndp_error.h>
#include <syntiant_ilib/syntiant_ndp120_mailbox.h>
#include <syntiant-firmware/ndp120_firmware.h>
#include <syntiant_ilib/ndp120_spi_regs.h>

#include <aily_aac206.h>

#ifdef  SYNTIANT_TRACE_DEBUG
#define SYNTIANT_TRACE(...)      do {printk("!!!!!Fenger : "__VA_ARGS__);}while(0)
#else
#define SYNTIANT_TRACE(...)
#endif
/*
 * ==============================================================================
 * NDP120 设备实例结构体 - 芯片状态管理
 * ==============================================================================
 * 
 * 功能说明:
 * - 这是NDP120芯片的设备实例结构体，用于管理单个芯片的完整状态
 * - 包含I/O抽象层实例状态和ILib NDP实例状态指针
 * - 在IIF(集成接口函数)调用中作为参数传递
 * 
 * 成员变量:
 * - ndp: 指向ILib NDP实例状态的指针，用于ILib API调用
 * - 预留io_handle字段用于评估板I/O抽象(当前未使用)
 */
struct ndp120_app_pi_s {
    // syntiant_evb_io_handle_t io_handle;
                                   /* Syntiant NDP评估板(EVB) I/O抽象实例状态 */
    struct syntiant_ndp_device_s *ndp;
                                   /* ILib NDP实例状态指针，用于ILib函数调用 */
};
struct ndp120_app_pi_s ndp120;
struct syntiant_ndp_integration_interfaces_s iif;
struct syntiant_ndp_device_s *ndp = NULL;

#define AAC206_RECORD_SPI_BUF_LEN		128//1000*128

/*
 * ==============================================================================
 * SPI 数据缓冲区 - 音频数据传输
 * ==============================================================================
 * 
 * 功能说明:
 * - spi_recv_aac206: 接收缓冲区，用于存储从AAC206芯片通过SPI读取的音频数据
 * - 缓冲区长度为128字节(可扩展到128KB)，用于存储Opus编码后的音频帧
 * 
 * 数据流向:
 * AAC206芯片 -> SPI接口 -> spi_recv_aac206缓冲区 -> 上层应用处理
 */
char spi_recv_aac206[AAC206_RECORD_SPI_BUF_LEN];

/*
 * SPI接收缓冲区描述符 - 用于SPI DMA传输
 */
struct spi_buf spi_recv_buf_aac206[1]={
    {
        .buf = spi_recv_aac206,
        .len = AAC206_RECORD_SPI_BUF_LEN,
    },
};

/*
 * SPI接收缓冲区集合 - 用于批量SPI传输操作
 */
struct spi_buf_set spi_recv_buf_set_aac206={
    .buffers = &spi_recv_buf_aac206[0],
    .count = 1,
};

#ifdef SPT_TRANS_DEBUG
uint8_t audio_data[] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
    31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50,
    51, 52, 53, 54, 55, 56, 57, 58, 59, 60,
    61, 62, 63, 64, 65, 66, 67, 68, 69, 70,
    71, 72, 73, 74, 75, 76, 77, 78, 79, 80,
    81, 82, 83, 84, 85, 86, 87, 88, 89, 90,
    91, 92, 93, 94, 95, 96, 97, 98, 99, 100,
    101, 102, 103, 104, 105, 106, 107, 108, 109, 110,
    111, 112, 113, 114, 115, 116, 117, 118, 119, 120,
    121, 122, 123, 124, 125, 126, 127, 128, 129, 130,
    131, 132, 133, 134, 135, 136, 137, 138, 139, 140,
    141, 142, 143, 144, 145, 146, 147, 148, 149, 150,
    151, 152, 153, 154, 155, 156, 157, 158, 159, 160,
    161, 162, 163, 164, 165, 166, 167, 168//A8
};
#else
char spi_send_aac206[2]={0x5a,0x5a};
#endif
struct spi_buf spi_send_buf_aac206[1]={
    {
#ifdef SPT_TRANS_DEBUG
        .buf = audio_data,
        .len = sizeof(audio_data),
#else
        .buf = spi_send_aac206,
        .len = sizeof(spi_send_aac206),
#endif
    },
};
struct spi_buf_set spi_send_buf_set_aac206={
    .buffers = &spi_send_buf_aac206[0],
    .count = 1,
};

/*
 * ==============================================================================
 * SPI 配置 - 主控与AAC206芯片通信参数
 * ==============================================================================
 * 
 * 通信参数:
 * - 频率: 4MHz (4000000 Hz) - 高速SPI通信，确保音频数据实时传输
 * - 字长: 8位 (SPI_WORD_SET(8)) - 标准字节传输
 * - 模式: 主控模式 (SPI_OP_MODE_MASTER) - ATS3089作为SPI主控
 * - 片选: SPI_HOLD_ON_CS - 保持片选信号有效
 * - 从设备ID: 0 - AAC206芯片的SPI从设备地址
 * 
 * 协议说明:
 * - 不使用传统的CPOL/CPHA模式，采用自定义时序
 * - SPI线路为单线模式，简化硬件连接
 */
static struct spi_config spi_config_aac206={
    .frequency = 4000000,
    .operation = SPI_WORD_SET(8)|SPI_OP_MODE_MASTER|SPI_HOLD_ON_CS,//|SPI_MODE_CPHA|SPI_MODE_CPOL,//SPI_MODE_CPOL=0,SPI_MODE_CPOA=0,SPI_LINES_SINGLE不需要去修改
    .slave = 0,
    .cs = NULL,
};
struct spi_dt_spec spi_spec_aac206={0};

int g_spi_read_delay;
/*
 * ==============================================================================
 * SPI 接口初始化函数 - 配置主控与AAC206的SPI通信
 * ==============================================================================
 * 
 * 功能描述:
 * - 初始化SPI接口参数，建立主控(ATS3089)与AAC206芯片的通信链路
 * - 配置SPI时钟频率、读取延迟等关键参数
 * - 绑定SPI设备驱动，准备数据传输
 * 
 * 参数说明:
 * @param d: 设备上下文(当前未使用)
 * @param spi_default_speed: SPI默认通信速度(Hz)
 * @param spi_read_delay: SPI读取延迟(字节数)，用于同步时序
 * 
 * 初始化流程:
 * 1. 保存全局SPI读取延迟参数
 * 2. 配置SPI通信频率
 * 3. 获取SPI总线设备绑定
 * 4. 应用SPI配置参数
 * 
 * 返回值:
 * - SYNTIANT_NDP_ERROR_NONE: 初始化成功
 * 
 * 使用场景:
 * - 在系统启动时调用，为AAC206音频数据传输建立SPI通信基础
 */
int syntiant_ndp_spi_init(void *d, int spi_default_speed, int spi_read_delay)
{
    (void)d;
    g_spi_read_delay = spi_read_delay;

    spi_config_aac206.frequency=spi_default_speed;
    spi_spec_aac206.bus=device_get_binding(CONFIG_SPI_3_NAME);
    spi_spec_aac206.config=spi_config_aac206;

    return SYNTIANT_NDP_ERROR_NONE;
}

/*
 * syntiant_ndp_poll() error notification conditions
 */
const unsigned int NDP_NOTIFICATION_ERRORS =
    SYNTIANT_NDP_NOTIFICATION_ERROR
    | SYNTIANT_NDP_NOTIFICATION_ALGO_ERROR
    | SYNTIANT_NDP_NOTIFICATION_DNN_MEM_ERROR
    | SYNTIANT_NDP_NOTIFICATION_DSP_MEM_ERROR
    | SYNTIANT_NDP_NOTIFICATION_SPI_READ_FAILURE;

/*
 * Error handler -- print a message and die upon error
 */
static void
check_status(char *message, int s)
{
    if (s) {
        SYNTIANT_TRACE("%s failed: %s\n", message, syntiant_ndp_error_name(s));
        return;//exit(1);
    }
}

static int
mbwait(void *d)
{
    struct ndp120_app_pi_s *po = (struct ndp120_app_pi_s *) d;
    // struct timespec ts_start;
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t notifications;

    // timer_start(&ts_start);
	uint32_t cur_time = k_uptime_get();

    do {
        // if (timer_check(&ts_start, 1)) {
		if((k_uptime_get() - cur_time) > 1000){
            s = SYNTIANT_NDP_ERROR_TIMEOUT;
            break;
        }

        s = syntiant_ndp_poll(po->ndp, &notifications, 1);
        check_status("mbwait poll", s);
        if (notifications & NDP_NOTIFICATION_ERRORS) {
            SYNTIANT_TRACE("NDP error reported: 0x%x\n", notifications);
            return 1;//exit(1);
        }
    } while (((notifications & SYNTIANT_NDP_NOTIFICATION_MAILBOX_IN) == 0)
             && ((notifications
                  & SYNTIANT_NDP_NOTIFICATION_MAILBOX_OUT) == 0));

     return s;
}

/*
 * Polled integration means no concurrency which means no sync required
 */
static int
sync_(void *d)
{
    (void) d;
    return 0;
}

/*
 * Polled integration means no concurrency which means no unsync required
 */
static int
unsync(void *d)
{
    (void) d;
    return 0;
}

#define SPI_READ_OFFSET       1
#ifdef SPI_TRANS_DEBUG
int ndp_core2_platform_io_transfer_debug = 1;
#define SYNTIANT_TRACE(...)      do {SYNTIANT_TRACE(__VA_ARGS__);}while(0)
#endif
/*
 * Syntiant EVB SPI I/O IIF wrapper
 */
static int
transfer(void *d, int mcu, uint32_t addr, const void *out, void *in,
         unsigned int count)
{
    (void)d;
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint8_t spi_cmd;
    uint8_t nrf_buff[TRANSFER_BLOCK_SIZE];
    struct spi_buf spi_temp_buf_aac206[1]={
        {
            .buf = nrf_buff,
            .len = TRANSFER_BLOCK_SIZE,
        },
    };
    spi_send_buf_set_aac206.buffers = &spi_temp_buf_aac206[0];

    if (in && out) {
        SYNTIANT_TRACE("in && out\n");
        s = SYNTIANT_NDP_ERROR_ARG;
        return s;
    }

    if (count > SYNTIANT_MAX_BLOCK_SIZE) {
        SYNTIANT_TRACE("nsp_transfer %s at %s:0x%x: %d bytes\n", (out)?"write":"read", 
                (mcu)?"mcu":"spi", addr, count);
        if (out)
          SYNTIANT_TRACE("%02x %02x %02x %02x\n", ((uint8_t*)out)[0], 
                ((uint8_t*)out)[1], ((uint8_t*)out)[2], ((uint8_t*)out)[3]);
    }

#ifdef SPI_TRANS_DEBUG  
    if (ndp_core2_platform_io_transfer_debug){
        if(mcu) {
            SYNTIANT_TRACE("transfer mcu %d, count %d, addr 0x%08x, out %p, in %p\r\n", 
                mcu, count, addr, out, in);
        }
        else {
            SYNTIANT_TRACE("transfer mcu %d, count %d, addr 0x%02x, out %p, in %p\r\n", 
                mcu, count, addr, out, in);
        }
    }
#endif

    if (mcu) { /* 32 bits address rd&wr */
        uint32_t addr_u32 = addr;

        if ((count & 0x3) != 0) {
            SYNTIANT_TRACE("count & 0x3 %d\n", count);
            s = SYNTIANT_NDP_ERROR_ARG;
            return s;
        }
        
        spi_cmd = NDP120_SPI_MADDR(0);
        //NDP120_SPI_MADDR(0) in MCU_MEM keeps the address for MCU access
        if (in) {
            //send the address for MCU access to MCU_MEM, 
            //write size will be 5 bytes, 0x44 + 4 bytes address
            nrf_buff[0] = spi_cmd;
            memcpy(&nrf_buff[1], (uint8_t*)&addr_u32, sizeof(uint32_t));
            // s = nrf_drv_spi_transfer(&ndp10x_spi, nrf_buff, 1+sizeof(uint32_t), NULL, 0);
            // if(s!=NRF_SUCCESS)  return s;
            spi_temp_buf_aac206[0].buf = nrf_buff;
            spi_temp_buf_aac206[0].len = 1+sizeof(uint32_t);
            spi_transceive_dt(&spi_spec_aac206,&spi_send_buf_set_aac206,NULL);
 
            spi_cmd = 0x80 | (NDP120_SPI_MDATA(0) - g_spi_read_delay);
            //write command to get read buffer, the buffer size 
            //will be read_data + read_delay_bytes
            //write command will be 1 byte
            // s = nrf_drv_spi_transfer(&ndp10x_spi, &spi_cmd, 1, nrf_buff, 
            //         count+SPI_READ_OFFSET+g_spi_read_delay);
            // if(s!=NRF_SUCCESS)  return s;
            spi_temp_buf_aac206[0].buf = &spi_cmd;
            spi_temp_buf_aac206[0].len = 1;
            memset(nrf_buff, 0, sizeof(nrf_buff));//clear tx buffer for re-use
            spi_recv_buf_set_aac206.buffers->len = count+SPI_READ_OFFSET+g_spi_read_delay;
            spi_recv_buf_set_aac206.buffers->buf = nrf_buff;
            spi_transceive_dt(&spi_spec_aac206,&spi_send_buf_set_aac206,&spi_recv_buf_set_aac206);

            /* skipp the read_delay dummy bytes */
            // memcpy(in, &nrf_buff[g_spi_read_delay+SPI_READ_OFFSET], count);
            // if (in != spi_recv_aac206)
                memcpy(in, &nrf_buff[g_spi_read_delay+SPI_READ_OFFSET], count);
        } else {
            //write size will be 5 + send_len bytes;
            //0x44 + 4 bytes address + data_send
            nrf_buff[0] = spi_cmd;
            memcpy(&nrf_buff[1], (uint8_t*)&addr_u32, sizeof(uint32_t));
            memcpy(&nrf_buff[1+sizeof(uint32_t)], out, count);
            // s = nrf_drv_spi_transfer(&ndp10x_spi, nrf_buff, 1+sizeof(uint32_t)+count, NULL, 0);
            spi_temp_buf_aac206[0].buf = nrf_buff;
            spi_temp_buf_aac206[0].len = 1+sizeof(uint32_t)+count;
            spi_transceive_dt(&spi_spec_aac206,&spi_send_buf_set_aac206,NULL);
        }
    }
    else { // 8Bits address,read 1byte or write 1byte 
        if (0xff < addr) {
            SYNTIANT_TRACE("0xff < addr %d\n", addr);
            s = SYNTIANT_NDP_ERROR_ARG;	
            return s;
        }

        if(in) {
            //write command to get read buffer, the buffer size will be 1 byte
            spi_cmd = 0x80 | addr;
            // nrf_drv_spi_transfer(&ndp10x_spi, &spi_cmd, 1, nrf_buff, SPI_READ_OFFSET+count);
            // if(s!=NRF_SUCCESS)  return s;
            spi_temp_buf_aac206[0].buf = &spi_cmd;
            spi_temp_buf_aac206[0].len = 1;
            memset(nrf_buff, 0, sizeof(nrf_buff));//clear tx buffer for re-use
            spi_recv_buf_set_aac206.buffers->len = SPI_READ_OFFSET+count;
            spi_recv_buf_set_aac206.buffers->buf = nrf_buff;
            spi_transceive_dt(&spi_spec_aac206,&spi_send_buf_set_aac206,&spi_recv_buf_set_aac206);
 
            // memcpy(in, &nrf_buff[SPI_READ_OFFSET], count);
            // if (in != spi_recv_aac206)
                memcpy(in, &nrf_buff[SPI_READ_OFFSET], count);
        }
        else {
            //write size will be 1 + send_len bytes;
            spi_cmd = addr;
            nrf_buff[0] = spi_cmd;
            memcpy(&nrf_buff[1], out, count);
            // s = nrf_drv_spi_transfer(&ndp10x_spi, nrf_buff, 1+count, NULL, 0);
            spi_temp_buf_aac206[0].buf = nrf_buff;
            spi_temp_buf_aac206[0].len = 1+count;
            spi_transceive_dt(&spi_spec_aac206,&spi_send_buf_set_aac206,NULL);
        }
    }

    return s;
}
#if 0
static void
try_mcu_register(void)
{
    //try to access mcu register
    int i, s;
    uint8_t dw_data[32], rx_data[32];
	if(1) {
        // k_msleep(3000);
		memset(dw_data, 0, sizeof(dw_data));
		// rand_generator(dw_data, sizeof(dw_data));
        for (i=0; i<32; i++) 
            dw_data[i] = i+1;
		memset(rx_data, 0, sizeof(rx_data));

		s = transfer(NULL, 1, 0x20000000, &dw_data, NULL, sizeof(dw_data));
		s = transfer(NULL, 1, 0x20000000, NULL, &rx_data, sizeof(rx_data));

		if(memcmp(dw_data, rx_data, sizeof(rx_data)) == 0)
        {
            SYNTIANT_TRACE("NDP read mcu register correct\n");
        }
        else
        {
            SYNTIANT_TRACE("NDP read mcu register fail!!!\n");
			for (i=0; i<32; i++) 
				SYNTIANT_TRACE("NDP tx[%d]=0x%x, rx[%d]=0x%x\n", i, dw_data[i], i, rx_data[i]);
        }
	}
}
#endif
/*
 * Use the syntiant EVB SPI I/O function to read the device type from the NDP
 */
static int
get_type(void *d, unsigned int *type)
{
    struct ndp120_app_pi_s *ndp120 = (struct ndp120_app_pi_s *) d;
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint8_t data;

    s = transfer(ndp120, 0, NDP120_SPI_ID0, NULL, &data, 1);
    check_status("get id", s);
    SYNTIANT_TRACE("get id 0x%x\n", data);
    *type = data;
	
    //try to access mcu register
    int i;
    uint8_t dw_data[32], rx_data[32];
	if(1) {
        // k_msleep(3000);
		memset(dw_data, 0, sizeof(dw_data));
		// rand_generator(dw_data, sizeof(dw_data));
        for (i=0; i<32; i++) 
            dw_data[i] = i+1;
		memset(rx_data, 0, sizeof(rx_data));

		s = transfer(ndp120, 1, 0x20000000, &dw_data, NULL, sizeof(dw_data));
		s = transfer(ndp120, 1, 0x20000000, NULL, &rx_data, sizeof(rx_data));

		if(memcmp(dw_data, rx_data, sizeof(rx_data)) == 0)
        {
            SYNTIANT_TRACE("NDP read mcu register correct\n");
        }
        else
        {
            SYNTIANT_TRACE("NDP read mcu register fail!!!\n");
			for (i=0; i<32; i++) 
				SYNTIANT_TRACE("NDP tx[%d]=0x%x, rx[%d]=0x%x\n", i, dw_data[i], i, rx_data[i]);
        }
	}
    return s;
}

static void initialize_iff(void)
{
    /* stuff the ILib integration interfaces */
    iif.d = &ndp120;
    // iif.malloc = (void * (*)(int))k_malloc;//(void * (*)(int)) malloc;
    // iif.free = k_free;//free;
    iif.malloc = (void * (*)(int)) malloc;
    iif.free = free;
    iif.mbwait = mbwait;
    iif.get_type = get_type;
    iif.sync = sync_;
    iif.unsync = unsync;
    iif.transfer = transfer;
}

/**
 * host load from codes
*/
#include "120_synpkg_files/mcu_fw_120.h"
#define MCU_FIRMWARE_ARRAY    MCU_FW_120_SYNPKG

/** DSP firmware
*/
#include "120_synpkg_files/dsp_firmware_aily_opus.h"
#define DSP_FIRMWARE_ARRAY    DSP_FIRMWARE_AILY_OPUS_SYNPKG
// #include "120_synpkg_files/dsp_firmware.h"
// #define DSP_FIRMWARE_ARRAY    DSP_FIRMWARE_SYNPKG

/** NN Firmware
*/
#include "120_synpkg_files/alexa_334_NDP120_B0_v11.h"
#define NN_FIRMWARE_ARRAY   NULL//ALEXA_334_NDP120_B0_V11_SYNPKG

static int
load_synpkg(struct syntiant_ndp_device_s *ndp, const unsigned char *package, int package_len)
{
#if 0
    int s = 0;
    if (package == NULL) {
        SYNTIANT_TRACE("package == NULL\n");
        return 0;
    }

    SYNTIANT_TRACE("reset the ILib synpkg parser state\n");
    /*
     * reset the ILib synpkg parser state
     */
    s = syntiant_ndp_load(ndp, NULL, 0);
    if (s != SYNTIANT_NDP_ERROR_MORE) {
        SYNTIANT_TRACE("Error resetting package load state\n");
        return s;
    }
    SYNTIANT_TRACE("Loading %d bytes of package data\n", package_len);
    /*
     * load the entire synpkg object with a single call
     */
    // unsigned char *package_data = (unsigned char *)package;
    s = syntiant_ndp_load(ndp, (unsigned char *)package, package_len);
    check_status("load", s);
    return s;
#else
    int s;
    unsigned char split_data[LOAD_SPLIT_SIZE];
    int split_index = 0;
    int split_len;
    if (package == NULL) {
        SYNTIANT_TRACE("package == NULL\n");
        return 0;
    }
    /* reset parser state */
    s = syntiant_ndp_load(ndp, NULL, 0);
    if (s != SYNTIANT_NDP_ERROR_MORE) {
        SYNTIANT_TRACE("Error resetting package load state\n");
        return s;  
    }
    SYNTIANT_TRACE("Loading %d bytes of package data\n", package_len);

    while (split_index < package_len) {
        split_len = (LOAD_SPLIT_SIZE<(package_len-split_index))?
                    LOAD_SPLIT_SIZE:(package_len-split_index);
        memcpy(split_data, &package[split_index], split_len);
        s = syntiant_ndp_load(ndp, split_data, split_len);
        if ((s != SYNTIANT_NDP_ERROR_NONE) && (s != SYNTIANT_NDP_ERROR_MORE)) {
            SYNTIANT_TRACE("split_len: %d, split_index: %d\n", split_len, split_index);
            SYNTIANT_TRACE("loading failure: %d\n", s);
            return s;
        }
        split_index += split_len;
    }
    return s;  
#endif
}

static void
set_dsp_tank_size_config(struct syntiant_ndp_device_s *ndp, uint32_t tank_size_ms)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    ndp120_dsp_config_t cfg;
    ndp120_dsp_memory_state_t mem_state;
    syntiant_ndp120_config_tank_t tankcfg;

    s = syntiant_ndp120_read_dsp_tank_memory(ndp, &mem_state);
    check_status("syntiant_ndp120_read_dsp_tank_memory", s);

    SYNTIANT_TRACE("=========== dsp memory state prior to config ===========\n");
    SYNTIANT_TRACE("dsp mem_heap_total = %d\ndsp mem_dnn_data_total = %d\n",
           mem_state.mem_heap_total, mem_state.mem_dnn_data_total);
    SYNTIANT_TRACE("dsp algo_mem_use_heap = %d\ndsp algo_mem_use_dnn_data = %d\n",
           mem_state.algo_mem_use_heap, mem_state.algo_mem_use_dnn_data);
    SYNTIANT_TRACE("dsp sample_mem_use_heap = %d\ndsp sample_mem_use_dnn_data = %d\n",
           mem_state.sample_mem_use_heap, mem_state.sample_mem_use_dnn_data);

    memset(&tankcfg, 0, sizeof(tankcfg));
    tankcfg.set = 1;
    tankcfg.sampletank_msec = tank_size_ms;

    s = syntiant_ndp120_config_dsp_tank_memory(ndp, &tankcfg);
    check_status("syntiant_ndp120_config_dsp_tank_memory", s);

    SYNTIANT_TRACE("\nconfiguring tank size in msec to be %d\n",
               tankcfg.sampletank_msec);

    /* wait for dsp memory reconfiguration */
    // usleep(100000);
    k_msleep(100);

    s = syntiant_ndp120_read_dsp_tank_memory(ndp, &mem_state);
    check_status("syntiant_ndp120_read_dsp_tank_memory", s);

    SYNTIANT_TRACE("=========== dsp memory state after config ==============\n");
    SYNTIANT_TRACE("dsp mem_heap_total = %d\ndsp mem_dnn_data_total = %d\n",
           mem_state.mem_heap_total, mem_state.mem_dnn_data_total);
    SYNTIANT_TRACE("dsp algo_mem_use_heap = %d\ndsp algo_mem_use_dnn_data = %d\n",
           mem_state.algo_mem_use_heap, mem_state.algo_mem_use_dnn_data);
    SYNTIANT_TRACE("dsp sample_mem_use_heap = %d\ndsp sample_mem_use_dnn_data = %d\n",
           mem_state.sample_mem_use_heap, mem_state.sample_mem_use_dnn_data);

    s = syntiant_ndp120_read_sample_config(ndp, &cfg);
    check_status("syntiant_ndp120_read_sample_config", s);

    SYNTIANT_TRACE("aud_samp_size_bytes = %d\naud_samp_cap = %d\n"
           "func_samp_size_bytes = %d\nfunc_samp_cap = %d\n",
           cfg.aud_samp_size_bytes, cfg.aud_samp_cap,
           cfg.func_samp_size_bytes, cfg.func_samp_cap);
}

static void
set_algo_config(struct syntiant_ndp_device_s *ndp, uint32_t algo_config_winstep)
{
    int s;
    uint32_t id = 0;
    uint32_t algo_config[NDP120_DSP_ALGO_CONFIG_LEN_BYTES/sizeof(uint32_t)];
    uint32_t algo_size[NDP120_DSP_ALGO_CONFIG_MAX_COUNT] = {0};
    unsigned offset = offsetof(ndp120_dsp_algo_config_t, signature);

    s = syntiant_ndp120_get_algo_config_area_sizes(ndp, algo_size, NDP120_DSP_ALGO_CONFIG_MAX_COUNT);
    check_status("syntiant_ndp120_get_algo_config_area_sizes", s);

    int algo_config_size = algo_size[id];
    if (algo_config_size == 0) {
        algo_config_size = NDP120_DSP_ALGO_CONFIG_LEN_BYTES;
        s = syntiant_ndp120_alloc_algo_config_area(ndp, id, algo_config_size);
        check_status("syntiant_ndp120_alloc_algo_config_area", s);
    }

    SYNTIANT_TRACE("set_algo_config...\n");
    /* read algo config */
    s = syntiant_ndp120_access_algo_config_param(ndp, 0, offset,
		algo_config, algo_config_size, 1);
    if (s == SYNTIANT_NDP_ERROR_NONE) {
        algo_config[0] = SYNTIANT_AFE;
        algo_config[1] = algo_config_winstep;
        /* write algo config */
        s = syntiant_ndp120_write_algo_config(ndp, 0,
            algo_config, algo_config_size);
        if (s != SYNTIANT_NDP_ERROR_NONE)
            SYNTIANT_TRACE("failed to set algo config\n");
    } else {
        SYNTIANT_TRACE("failed to read algo config\n");
    }
}

static void
attach_algo_to_config_area(struct syntiant_ndp_device_s *ndp, uint32_t id, uint8_t cfg_idx)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    ndp120_dsp_fw_state_t dsp_fw_state;

    SYNTIANT_TRACE("attach_algo_to_config_area...\n");
    memset(dsp_fw_state.algos, 0, sizeof(dsp_fw_state.algos));

    /* read algo bindings */
    s = syntiant_ndp120_read_write_algo_bindings(ndp, dsp_fw_state.algos, sizeof(dsp_fw_state.algos), 1);
    if (s == SYNTIANT_NDP_ERROR_NONE) {
        for (uint8_t algo = 0; algo < NDP120_DSP_ALGO_MAX_COUNT; algo++) {
            if (dsp_fw_state.algos[algo].algo_id == id) {
                /* write algo bindings for the given algo id */
                dsp_fw_state.algos[algo].algo_config_index = cfg_idx;
                s = syntiant_ndp120_read_write_algo_bindings(ndp, dsp_fw_state.algos, sizeof(dsp_fw_state.algos), 0);
                if (s != SYNTIANT_NDP_ERROR_NONE) {
                    SYNTIANT_TRACE("failed to write algo bindings\n");
                }
            }
        }
    } else {
        SYNTIANT_TRACE("failed to read algo bindings\n");
    }
}

static void
print_flow_rule(struct syntiant_ndp_device_s *ndp,
    ndp120_dsp_data_flow_rule_t *flow, int type, size_t len)
{
    int i, j, k, s = SYNTIANT_NDP_ERROR_NONE;
    for (i = 0; i < len; i++, flow++) {
        if (!flow->dst_type) continue;
        SYNTIANT_TRACE("src_type:%s%d dst_type:%s%d algo_config_id:%d\n",
            NDP120_DSP_DATA_FLOW_SRC_TYPE_STR(type), flow->src_param,
            NDP120_DSP_DATA_FLOW_RULE_DST_STR(*flow), flow->dst_param,
            flow->algo_config_index);

        if (flow->algo_exec_property & SYNTIANT_NDP120_DSP_FLOW_MULTI_INPUT &&
            flow->algo_config_index != -1) {
            uint32_t algo_config_sizes[NDP120_DSP_ALGO_CONFIG_MAX_COUNT] = {0};
            ndp120_dsp_algo_config_mimo_t input_algo_config = {0};
            unsigned offset = offsetof(ndp120_dsp_algo_config_mimo_t, no_of_inputs);

            s = syntiant_ndp120_get_algo_config_area_sizes(ndp,
                algo_config_sizes, NDP120_DSP_ALGO_CONFIG_MAX_COUNT);
            if (s) {
                SYNTIANT_TRACE("Error in get_algo_config_area_sizes\n");
                goto out;
            }

            if (!algo_config_sizes[flow->algo_config_index]) {
                SYNTIANT_TRACE("No algo config area with index %d\n",
                    flow->algo_config_index);
                s = SYNTIANT_NDP_ERROR_CONFIG;
                goto out;
            }

            s = syntiant_ndp120_access_algo_config_param(ndp, flow->algo_config_index,
                offset, &input_algo_config, sizeof(input_algo_config), 1);
            if (s) {
                SYNTIANT_TRACE("Error in ndp120_read_write_algo_config\n");
                goto out;
            }

            if (!(input_algo_config.exec_type ==
                CUSTOM_MUTLI_INPUT_ALGO_CONFIG_EXEC_TYPE)) {
                SYNTIANT_TRACE("Error: Invalid exec_type in "
                    "multi input algo params\n");
                s = SYNTIANT_NDP_ERROR_CONFIG;
                goto out;
            }

            SYNTIANT_TRACE(" --input %s%d=",
                NDP120_DSP_DATA_FLOW_RULE_DST_STR(*flow), flow->dst_param);
            for (j = 0;;) {
                for (k = 0; k < input_algo_config.no_of_inputs; k++) {
                    ndp120_dsp_algo_mimo_params_t *data =
                        &input_algo_config.data[k];
                    if (j == data->dst_input_slot) {
                        SYNTIANT_TRACE("%s%d~%d",
                            NDP120_DSP_DATA_FLOW_SRC_TYPE_STR(data->src_type),
                            data->src_param, data->src_output_slot);
                    }
                }
                j++;
                if (j == input_algo_config.no_of_inputs) {
                    break;
                }
                SYNTIANT_TRACE(",");
            }
        }
        SYNTIANT_TRACE("\n");
    }
out:
    return;
}

static void
dsp_flow_rules_show(struct syntiant_ndp_device_s *ndp)
{
    for(uint32_t v = 0; v < 1; v++) {
		ndp120_dsp_data_flow_setup_t filtered_flow_setup = {0};
		syntiant_ndp120_dsp_flow_setup_get_rules(ndp, v, &filtered_flow_setup);
		SYNTIANT_TRACE("\n flowset ID: %d \n", v);
		SYNTIANT_TRACE("----> PCM RULES\n");
		print_flow_rule(ndp, filtered_flow_setup.src_pcm_audio, NDP120_DSP_DATA_FLOW_SRC_TYPE_PCM_AUDIO,
			ARRAY_SIZE(filtered_flow_setup.src_pcm_audio));
		SYNTIANT_TRACE("----> FUNC RULES\n");
		print_flow_rule(ndp, filtered_flow_setup.src_function, NDP120_DSP_DATA_FLOW_SRC_TYPE_FUNCTION,
			ARRAY_SIZE(filtered_flow_setup.src_function));
		SYNTIANT_TRACE("----> NN RULES\n");
		print_flow_rule(ndp, filtered_flow_setup.src_nn, NDP120_DSP_DATA_FLOW_SRC_TYPE_NN,
			ARRAY_SIZE(filtered_flow_setup.src_nn));
		SYNTIANT_TRACE("----> MCU RULES\n");
		print_flow_rule(ndp, filtered_flow_setup.src_mcu, NDP120_DSP_DATA_FLOW_SRC_TYPE_MCU,
			ARRAY_SIZE(filtered_flow_setup.src_mcu));
		SYNTIANT_TRACE("----> SENSOR RULES\n");
		print_flow_rule(ndp, filtered_flow_setup.src_sensor, NDP120_DSP_DATA_FLOW_SRC_TYPE_MCU,
			ARRAY_SIZE(filtered_flow_setup.src_sensor));
	}
	SYNTIANT_TRACE("\n======================\n");
}

static void
configure_dsp_flow_rules(struct syntiant_ndp_device_s *ndp)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    ndp120_dsp_data_flow_setup_t setup = {0};
    int src_pcm_audio_idx = 0;
    int src_function_idx = 0;
 //   int src_nn_idx = 0;
  //  int nn_func_ip_idx = 0;

    /* Clear existing DSP flow rules */
    s = syntiant_ndp120_dsp_flow_setup_reset(&setup);
    check_status("syntiant_ndp120_dsp_flow_setup_reset", s);

    /* PCM3->FUNC111{0} */
    setup.src_pcm_audio[src_pcm_audio_idx].src_param = 15;//3;
    setup.src_pcm_audio[src_pcm_audio_idx].dst_param = ID_111;
    setup.src_pcm_audio[src_pcm_audio_idx].dst_type = NDP120_DSP_DATA_FLOW_DST_TYPE_FUNCTION;
    setup.src_pcm_audio[src_pcm_audio_idx].algo_config_index = 0;
    setup.src_pcm_audio[src_pcm_audio_idx].set_id = 0;
    setup.src_pcm_audio[src_pcm_audio_idx].algo_exec_property = 0;
    src_pcm_audio_idx++;

    /* FUNC111->HOST_EXTRACT */
    setup.src_function[src_function_idx].src_param = ID_111;
    setup.src_function[src_function_idx].dst_param = NDP120_DSP_DATA_FLOW_DST_SUBTYPE_AUDIO;
    setup.src_function[src_function_idx].dst_type = NDP120_DSP_DATA_FLOW_DST_TYPE_HOST_EXTRACT;
    setup.src_function[src_function_idx].algo_config_index = 0;
    setup.src_function[src_function_idx].set_id = 0;
    setup.src_function[src_function_idx].algo_exec_property = 0;
    src_function_idx++;

    SYNTIANT_TRACE("applied flow rules\n");
    s = syntiant_ndp120_dsp_flow_setup_apply(ndp, &setup);
    check_status("syntiant_ndp120_dsp_flow_setup_apply", s);

    /* Show DSP flow rules */
    dsp_flow_rules_show(ndp);
}

int
do_pdm_clock_config(struct syntiant_ndp_device_s *ndp, int aud_intf, int freq,
        int mode, int clock_mode, int clk_on)
{
    int s = 0;
    syntiant_ndp120_config_pdm_t config_pdm ={0};

    config_pdm.get = 0;
    config_pdm.interface = aud_intf;
    config_pdm.pdm_rate = freq;
    config_pdm.sample_rate = 16000;
    config_pdm.clk_mode = clock_mode;
    config_pdm.mode = mode;
    config_pdm.clk = clk_on ?
        SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_ON :
        SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_OFF;
    config_pdm.set =
        SYNTIANT_NDP120_CONFIG_SET_PDM_PDM_RATE |
        SYNTIANT_NDP120_CONFIG_SET_PDM_SAMPLE_RATE |
        SYNTIANT_NDP120_CONFIG_SET_PDM_CLK_MODE |
        SYNTIANT_NDP120_CONFIG_SET_PDM_MODE |
        SYNTIANT_NDP120_CONFIG_SET_PDM_CLK;

    s = syntiant_ndp120_config_pdm(ndp, &config_pdm);
    check_status("config pdm set", s);

    return s;
}

const unsigned int IM69D130_768KHZ_PDM_IN_SHIFT = 13;
/*
 * Configure NDP audio parameters and get the audio frame size
 */
static void
configure_audio(struct syntiant_ndp_device_s *ndp, unsigned int pdm_in_shift,
                unsigned int audio_tank_ms, unsigned int *audio_frame_bytes)
{
    const unsigned int PDM_CHANNEL_MIC0 = 0;  /* selected in model synpkg */
    const unsigned int PDM_CHANNEL_MIC1 =  1;  /* selected in model synpkg */
    const unsigned int PDM_CHANNEL_MIC2 = 2;  /* selected in model synpkg */
    const unsigned int PDM_CHANNEL_MIC3 =  3;  /* selected in model synpkg */
    const unsigned int PDM_MAX_OUT_SHIFT = 7; /* always set to max */
    struct syntiant_ndp120_config_decimation_s decimation_config;
   // struct syntiant_ndp120_config_tank_s tank_config;
    struct syntiant_ndp120_config_pdm_s pdm_config;
   // struct syntiant_ndp120_config_misc_s misc_config;
   // unsigned int audio_frame_bytes_;
    int s;

    /* configure PDM in shift for the mic type and clock */
    memset(&decimation_config, 0, sizeof(decimation_config));
    decimation_config.set =
        SYNTIANT_NDP120_CONFIG_SET_DECIMATION_INSHIFT
        | SYNTIANT_NDP120_CONFIG_SET_DECIMATION_OUTSHIFT;
    decimation_config.mic = PDM_CHANNEL_MIC0;
    decimation_config.inshift = pdm_in_shift;
    decimation_config.outshift = PDM_MAX_OUT_SHIFT;
    s = syntiant_ndp120_config_decimation(ndp, &decimation_config);
    check_status("config decimation", s);

  

    /* configure PDM1 in shift for the mic type and clock */
    memset(&decimation_config, 0, sizeof(decimation_config));
    decimation_config.set =
        SYNTIANT_NDP120_CONFIG_SET_DECIMATION_INSHIFT
        | SYNTIANT_NDP120_CONFIG_SET_DECIMATION_OUTSHIFT;
    decimation_config.mic = PDM_CHANNEL_MIC1;
    decimation_config.inshift = pdm_in_shift;
    decimation_config.outshift = PDM_MAX_OUT_SHIFT;
    s = syntiant_ndp120_config_decimation(ndp, &decimation_config);
    check_status("config decimation", s);

    /* configure PDM1 in shift for the mic type and clock */
    memset(&decimation_config, 0, sizeof(decimation_config));
    decimation_config.set =
        SYNTIANT_NDP120_CONFIG_SET_DECIMATION_INSHIFT
        | SYNTIANT_NDP120_CONFIG_SET_DECIMATION_OUTSHIFT;
    decimation_config.mic = PDM_CHANNEL_MIC2;
    decimation_config.inshift = pdm_in_shift;
    decimation_config.outshift = PDM_MAX_OUT_SHIFT;
    s = syntiant_ndp120_config_decimation(ndp, &decimation_config);
    check_status("config decimation", s);

    /* configure PDM1 in shift for the mic type and clock */
    memset(&decimation_config, 0, sizeof(decimation_config));
    decimation_config.set =
        SYNTIANT_NDP120_CONFIG_SET_DECIMATION_INSHIFT
        | SYNTIANT_NDP120_CONFIG_SET_DECIMATION_OUTSHIFT;
    decimation_config.mic = PDM_CHANNEL_MIC3;
    decimation_config.inshift = pdm_in_shift;
    decimation_config.outshift = PDM_MAX_OUT_SHIFT;
    s = syntiant_ndp120_config_decimation(ndp, &decimation_config);
    check_status("config decimation", s);

    /* enable the PDM clock (for the default, pdm0 aka 'left' mic) */
    memset(&pdm_config, 0, sizeof(pdm_config));
#if 0
    pdm_config.set = SYNTIANT_NDP120_CONFIG_SET_PDM_CLK;
    pdm_config.interface = PDM_CHANNEL_MIC0;
    pdm_config.clk = SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_ON;
    s = syntiant_ndp120_config_pdm(ndp, &pdm_config);
#else
   do_pdm_clock_config(ndp, 1, 768000,//maybe adjust bigger pdm clock to implement audio quality
            SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_STEREO,
            SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_DUAL_INTERNAL, 1);
   do_pdm_clock_config(ndp, 0, 768000,//maybe adjust bigger pdm clock to implement audio quality
            SYNTIANT_NDP120_CONFIG_VALUE_PDM_MODE_STEREO,
            SYNTIANT_NDP120_CONFIG_VALUE_PDM_CLK_MODE_DUAL_INTERNAL, 1);
#endif
    check_status("config pdm clock on1", s);

  
}

void aily_aac206_init(void)
{
    /* init host spi driver and speed */
    syntiant_ndp_spi_init(NULL, DEFAULT_SPI_RATE, SPI_READ_DELAY);
    /* init ndp120 host spi interface */
    initialize_iff();
    /*
     * initialize the ILib with the integration interface functions and
     * reset the NDP device
     */
    int s;
    s = syntiant_ndp_init(&ndp120.ndp, &iif, SYNTIANT_NDP_INIT_MODE_RESET);
    check_status("ndp_init", s);
    /*
     * syntiant_ndp_init() returns the malloced pointer to the NDP ILib
     * internal state for use by future syntiant_ndp*() API calls
     */
    ndp = ndp120.ndp;
    /* config ndp120 clock*/
    syntiant_ndp120_config_clk_xtal_t config_clk_xtal;
    syntiant_ndp120_config_clk_pll_t config_clk_pll;
    syntiant_ndp120_config_clk_src_t config_clk_src;
#if 0
    /*Oscillator*/
    memset(&config_clk_pll, 0, sizeof(config_clk_pll));
    config_clk_pll.set = SYNTIANT_NDP120_CONFIG_SET_CLK_PLL_PRESET;
    /*
     * clock configuration preset indicates:
     *   use PLL, 1.1V VDDD, 98.304 MHz main clock,
     *   4.096 MHz external clock
     */
    config_clk_pll.preset =
        SYNTIANT_NDP120_CLOCK_MODE_PLL_1P1V_4P096MHZ_98P304MHZ;
    s = syntiant_ndp120_config_clk_pll(ndp, &config_clk_pll);
    check_status("config_clk_pll", s);

    /* supply the PLL-generated clock to the NDP */
    memset(&config_clk_src, 0, sizeof(config_clk_src));
    config_clk_src.set = SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_CLKSEL
        | SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_EXTSEL;
    config_clk_src.clksel = true;
    config_clk_src.extsel = false;
    s = syntiant_ndp120_config_clk_src(ndp, &config_clk_src);
    check_status("config_clk_src", s);
#else
    /* Enable the crystal oscillator driver and configure the pins for it */
    memset(&config_clk_xtal, 0, sizeof(config_clk_xtal));
    config_clk_xtal.set =
        SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OUT
        | SYNTIANT_NDP120_CONFIG_SET_CLK_XTAL_OSC;
    config_clk_xtal.out = true;
    config_clk_xtal.osc = true;
    s = syntiant_ndp120_config_clk_xtal(ndp, &config_clk_xtal);
    check_status("config_clk_xtal", s);

    /* change refsel to switch to XTAL pad before trying to lock PLL */
	memset(&config_clk_src, 0, sizeof(config_clk_src));
	config_clk_src.set = SYNTIANT_NDP120_CONFIG_SET_CLK_SRC_REFSEL;
	config_clk_src.refsel = true;
	s = syntiant_ndp120_config_clk_src(ndp, &config_clk_src);
	check_status("config_clk_src", s);

    memset(&config_clk_pll, 0, sizeof(config_clk_pll));
	config_clk_pll.set = SYNTIANT_NDP120_CONFIG_SET_CLK_PLL_PRESET;
	/*
	* clock configuration preset indicates:
	*   use PLL, 1.1V VDDD, 98.304 MHz main clock,
	*   32768 Hz external clock
	*/
	config_clk_pll.preset = 
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_0P9V_32768_10P752MHZ;
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_0P9V_32768_15P36MHZ;
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_0P9V_32768_21P504MHZ;
            SYNTIANT_NDP120_CLOCK_MODE_PLL_1V_32768_49P152MHZ;
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_1V_32768_55P296MHZ;
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_1P1V_32768_55P296MHZ;
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_1P1V_32768_76P8MHZ;
            // SYNTIANT_NDP120_CLOCK_MODE_PLL_1P1V_32768_98P304MHZ;
	s = syntiant_ndp120_config_clk_pll(ndp, &config_clk_pll);
	check_status("config_clk_pll", s);

    unsigned int type;
    s = get_type(NULL, &type);
    check_status("get_type", s);
#endif
    /*load package*/
    s = load_synpkg(ndp, MCU_FIRMWARE_ARRAY, sizeof(MCU_FIRMWARE_ARRAY));
    check_status("load ndp120 mcu fw failed", s);  
    s = load_synpkg(ndp, DSP_FIRMWARE_ARRAY, sizeof(DSP_FIRMWARE_ARRAY));
    check_status("load ndp120 dsp fw failed", s);  
    s = load_synpkg(ndp, NN_FIRMWARE_ARRAY, sizeof(NN_FIRMWARE_ARRAY));
    check_status("load ndp120 nn fw failed", s);
    /* ndp120 initialization done */
    SYNTIANT_TRACE("ndp120 start done...\n");
    /* Set DSP tank config */
    set_dsp_tank_size_config(ndp, SAMPLE_TANK_SIZE_MS);

    /* Set frame size explicitly */
    set_algo_config(ndp, ALGO_CONFIG_WINSTEP);

    /* Attach algo config area */
    attach_algo_to_config_area(ndp, ID_111, 0);

    /* Configure DSP flow rules */
    configure_dsp_flow_rules(ndp);

    /* Configure the NDP audio path and read the audio frame length */
    configure_audio(ndp, IM69D130_768KHZ_PDM_IN_SHIFT, 0, NULL);
    /* ndp120 mic done */
    SYNTIANT_TRACE("ndp120 mic done...\n");
}

// void aily_aac206_file()
// {
// 	char file_out[50], c[] = "opus_test.opus";

//     sprintf(file_out,"/SD:/record/%s", c);//目录存储文件
//     ret = fs_open(&fs_write_file, file_out, FS_O_WRITE);
//     printk("wkt1\n");
//     do{						
//         fs_read(&processor->fs_send_file, encoder_buf, 80);
//         show_reg(encoder_buf, 80);
//         wkt_opus_decode(encoder_buf, 80, pcm_buf, 1280);
//         show_reg(pcm_buf, 80);
//         fs_write(&fs_write_file, pcm_buf, 80);
        
//         printk("wkt\n");
//     }while(processor->ble_conected);
//     fs_close(&fs_write_file);
//     //wkt_start_stop_playback_delaywork();
//     opus_status=opus_status_decoder_ready;	
// }		

int aily_aac206_read(void)
{
    int s = SYNTIANT_NDP_ERROR_NONE;
    uint32_t value = 0;
    uint32_t length = 0;
    uint32_t Cnt = 0;

    uint32_t addr = DEBUG_CNT_ADDR;//gCnt address
    s = syntiant_ndp120_read_block(ndp120.ndp, 1, addr, &Cnt, 4);
    if (s)
    {
        SYNTIANT_TRACE("read block address 0x%08x failed %d", addr, s);
        goto err;        
    }
    SYNTIANT_TRACE("read opus Cnt 0x%08x\n", Cnt);

    addr = DEBUG_DBG_ADDR;//gDbg address
    s = syntiant_ndp120_read_block(ndp120.ndp, 1, addr, &length, 4);
    if (s)
    {
        SYNTIANT_TRACE("read block address 0x%08x failed %d", addr, s);
        goto err;        
    }
    SYNTIANT_TRACE("read opus length 0x%08x\n", length);

    addr = DEBUG_DBG2_ADDR;//gDbg2 address
    s = syntiant_ndp120_read_block(ndp120.ndp, 1, addr, &value, 4);
    if (s)
    {
        SYNTIANT_TRACE("read block address 0x%08x failed %d", addr, s);
        goto err;
    }
    SYNTIANT_TRACE("read opus address 0x%08x\n", value);

    addr = value;// opus address
    // uint8_t test_aac206[100];
    s = syntiant_ndp120_read_block(ndp120.ndp, 1, addr, spi_recv_aac206, 100);
    if (s)
    {
        SYNTIANT_TRACE("read block address 0x%08x failed %d\n", addr, s);
        goto err;        
    }
    for(int i=0; i<100; i++){
        // SYNTIANT_TRACE("0x%08x ", spi_recv_aac206[i]);
        printf("0x%02x ", spi_recv_aac206[i]);
        if(i%16 == 15) printf("\n");
    }
    // try_mcu_register();
    
err:
    return s;
}

/*
 * ==============================================================================
 * AAC206 音频数据提取函数 - 从NDP120芯片获取编码后的音频数据
 * ==============================================================================
 * 
 * 功能描述:
 * - 这是音频数据流中的关键函数，负责从AAC206芯片提取已经编码的音频数据
 * - AAC206内部完成PDM麦克风采集->ADC转换->DSP处理->Opus编码的全流程
 * - 此函数通过SPI接口读取编码完成的音频数据，传递给主控进一步处理
 * 
 * 音频数据流时序:
 * 1. PDM麦克风采集模拟音频信号
 * 2. NDP120内部ADC转换为数字信号
 * 3. DSP进行降噪、增益等预处理
 * 4. Opus编码器压缩音频数据
 * 5. 存储在NDP120内部缓冲区
 * 6. 本函数通过SPI提取到主控内存
 * 7. 通过WiFi/BLE传输到App
 * 
 * 参数说明:
 * @param buf: 数据缓冲区指针，用于存储提取的音频数据
 * @param buf_len: 缓冲区长度，指定要提取的最大字节数
 * 
 * 返回值:
 * - 实际提取的音频数据字节数
 * - 如果提取失败，返回0
 * 
 * 操作流程:
 * 1. 设置NDP GPIO控制信号，准备数据传输
 * 2. 调用ILib提取API从NDP120读取编码数据
 * 3. 数据通过SPI接口传输到主控缓冲区
 * 4. 调试输出前100字节数据内容
 * 
 * 使用场景:
 * - 由mcu_ta202.c中的SPI传输任务周期性调用
 * - 每次录音会话中多次调用，实现连续音频流传输
 */
uint32_t aily_aac206_extract_data(uint8_t *buf, uint32_t buf_len)
{
    int s;
    /* 设置NDP GPIO输出控制信号，触发数据传输模式 */
    s = ndp_mcu_write(NDP_GPIO1_DATAOUT, 0);
    check_status("gpio set", s);
    
    /* 设置要提取的数据长度 */
    uint32_t extract_bytes = buf_len;  
    
    /*
     * 核心数据提取调用 - 从NDP120芯片读取编码后的音频数据
     * SYNTIANT_NDP_EXTRACT_TYPE_INPUT: 提取输入音频数据
     * SYNTIANT_NDP_EXTRACT_FROM_UNREAD: 从未读取的数据区域提取
     * buf: 目标缓冲区地址
     * &extract_bytes: 输入为缓冲区大小，输出为实际读取字节数
     */
    s = syntiant_ndp_extract_data(ndp120.ndp, SYNTIANT_NDP_EXTRACT_TYPE_INPUT,
                                        SYNTIANT_NDP_EXTRACT_FROM_UNREAD,
                                        buf, &extract_bytes);
    check_status("extract", s);
    
    /* 调试输出 - 显示提取的数据统计信息 */
    SYNTIANT_TRACE("aily_aac206_extract_data extract_bytes %d\n", extract_bytes);
    
    /* 调试输出 - 打印前100字节数据内容(16字节一行格式) */
    for(int i=0; i<100; i++){
        // SYNTIANT_TRACE("0x%08x ", buf[i]);
        printf("0x%02x ", buf[i]);
        if(i%16 == 15) printf("\n");
    }
    
    /* 返回实际提取的音频数据字节数 */
    return extract_bytes;
}
