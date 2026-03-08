/*
 * ==============================================================================
 * 录音卡项目 - MCU TA202 (Syntiant NDP10x) 驱动控制模块
 * ==============================================================================
 *
 * 模块功能:
 * - 负责控制Syntiant TA202 (NDP10x系列)低功耗录音芯片
 * - 管理与AAC206 (NDP120)的协同工作流程
 * - 处理SPI数据传输和音频流管理
 * - 提供AGC(自动增益控制)和DRC(动态范围压缩)功能
 *
 * 在音频数据流中的角色:
 * 1. 接收来自AAC206的编码音频数据
 * 2. 进行音频信号预处理(AGC/DRC)
 * 3. 传输到Opus编码模块或直接输出
 * 4. 协调录音任务和数据流控制
 *
 * 芯片架构:
 * - Syntiant NDP10x 系列是低功耗AI音频处理器
 * - 主要作为AAC206的辅助处理器或替代方案
 * - 通过SPI与主控(ATS3089)通信
 * - 支持PDM麦克风输入和音频预处理
 */

#include <os_common_api.h>
#include <stdio.h>
#include <string.h>
#include <file_stream.h>
#include <stream.h>
#include "mcu_ta202.h"
#include <ringbuff_stream.h>
#include <ringbuff_stream_out.h>
#include <noise_cancel.h>   
#include "zephyr.h"
#include <sys/sys_heap.h>
#include "kernel.h"
#include "wkt.h"
#include "drivers/spi.h"
#include <device.h>
#include <drivers/gpio.h>
#include <zephyr/types.h>
#include <drivers/dma.h>
#include "sys_wakelock.h"
#include <spi/spi_context.h>
#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
#include "dvfs.h"
#endif
#include "AGC.h"

/*
 * ==============================================================================
 * 系统资源配置 - TA202模块内存和线程优先级设置
 * ==============================================================================
 */

/*
 * 录音任务配置
 * - 栈大小: 20KB (20480字节) - 大栈空间用于处理音频数据流
 * - 优先级: 12 - 较高优先级，确保音频数据实时传输
 * - SPI缓冲区: 128KB (1000*128字节) - 大容量缓冲区存储音频帧
 */
#define TA202_RECORD_STACK_SIZE			20480
#define TA202_RECORD_PRIORITY 			  12
#define TA202_RECORD_SPI_BUF_LEN		1000*128

/*
 * 编码任务配置
 * - 栈大小: 12KB (12288字节) - 用于音频编码处理
 * - 优先级: 13 - 略低于录音任务，保证录音数据优先处理
 */
#define TA202_ENCODE_STACK_SIZE			12288
#define TA202_ENCODE_PRIORITY 			  13

/*
 * ==============================================================================
 * 同步信号量 - TA202任务间通信和同步
 * ==============================================================================
 *
 * 信号量功能说明:
 * - ta202_spi_trans_in_sem: SPI传输输入信号，触发数据接收
 * - ta202_spi_trans_out_sem: SPI传输输出信号，指示传输完成
 * - ta202_spi_trans_send_sem: 数据发送信号，启动发送流程
 * - ta202_spi_trans_write_sem: 数据写入信号，通知编码模块取数据
 * - ta202_spi_encde_start_sem: 编码开始信号，触发音频编码任务
 *
 * 使用场景:
 * - 多任务环境下协调SPI传输和音频处理时序
 * - 确保数据流的同步和一致性
 */
K_SEM_DEFINE(ta202_spi_trans_in_sem,0,1);
K_SEM_DEFINE(ta202_spi_trans_out_sem,0,1);
K_SEM_DEFINE(ta202_spi_trans_send_sem,0,1);
K_SEM_DEFINE(ta202_spi_trans_write_sem,0,1);
K_SEM_DEFINE(ta202_spi_encde_start_sem,0,1);

/*
 * ==============================================================================
 * 线程定义 - TA202录音和编码任务线程
 * ==============================================================================
 */

/* 录音任务线程定义
 * - ta202_record_task_stack: 录音任务栈空间
 * - ta202_record_thread: 录音任务线程结构体
 * - ta202_record_k_tid: 录音任务线程ID
 */
K_THREAD_STACK_DEFINE(ta202_record_task_stack, TA202_RECORD_STACK_SIZE);
struct k_thread ta202_record_thread;
k_tid_t ta202_record_k_tid;

/* 编码任务线程定义
 * - ta202_encode_task_stack: 编码任务栈空间
 * - ta202_encode_thread: 编码任务线程结构体
 * - ta202_encode_k_tid: 编码任务线程ID
 */
K_THREAD_STACK_DEFINE(ta202_encode_task_stack, TA202_ENCODE_STACK_SIZE);
struct k_thread ta202_encode_thread;
k_tid_t ta202_encode_k_tid;

/*
 * ==============================================================================
 * 数据缓冲区 - 音频数据传输存储
 * ==============================================================================
 */

/*
 * 主要SPI数据缓冲区
 * - 大小: 128KB (由TA202_RECORD_SPI_BUF_LEN定义)
 * - 用途: 存储从AAC206芯片通过SPI接收的编码音频数据
 * - 数据流向: AAC206 -> SPI接口 -> ta202_record_spi_buffer -> 上层处理
 */
char ta202_record_spi_buffer[TA202_RECORD_SPI_BUF_LEN];//SPIbuffer数据暂存区

/*
 * SPI测试数据
 * - 大小: 2字节
 * - 内容: 0x5a, 0x5a (测试模式数据)
 * - 用途: SPI通信测试和调试
 */
char spi_test[2]={0x5a,0x5a};
/*
 * ==============================================================================
 * 数据结构 - 数据接收状态管理
 * ==============================================================================
 */

/*
 * 数据接收结构体
 * 用于管理SPI数据接收的协议解析和状态跟踪
 *
 * 成员说明:
 * - len: 当前数据块的长度
 * - total: 总数据长度(协议中包含的预期总长度)
 * - ptr: 数据指针，指向当前要处理的数据位置
 * - total_flag: 总长度标志，指示是否已接收到完整的协议头
 */
struct data_recv_t{
    uint32_t len;
    uint32_t total;
    uint8_t *ptr;
    bool total_flag;
};
// static struct data_recv_t data_recv={0};
const struct device * spi_recv_dev=NULL;
struct spi_buf spi_send_buf[1]={
    {
        .buf = spi_test,
        .len = 2,
    },
};
struct spi_buf_set spi_send_buf_set={
    .buffers = &spi_send_buf[0],
    .count = 1,
};
struct spi_buf spi_recv_buf[1]={
    // .buf = &ta202_record_spi_buffer,
    // .len = TA202_RECORD_SPI_BUF_LEN,
    {
        .buf = &ta202_record_spi_buffer,
        .len = TA202_RECORD_SPI_BUF_LEN,
    },
};
struct spi_buf_set spi_recv_buf_set={
    .buffers = &spi_recv_buf[0],
    .count = 1,
};
static struct spi_config spi_recv_config={
    .frequency = 3000000,
    .operation = SPI_WORD_SET(8)|SPI_OP_MODE_MASTER|SPI_HOLD_ON_CS,//|SPI_MODE_CPHA|SPI_MODE_CPOL,//SPI_MODE_CPOL=0,SPI_MODE_CPOA=0,SPI_LINES_SINGLE不需要去修改
    .slave = 0,
    .cs = NULL,
};
struct spi_dt_spec spi_recv_spec={0};
void spi_init(void){
    // spi_recv_cs_crl.gpio_dev=device_get_binding(CONFIG_GPIO_A_NAME);
    spi_recv_spec.bus=device_get_binding(CONFIG_SPI_3_NAME);
    spi_recv_spec.config=spi_recv_config;
}
uint32_t get_spi_heap(uint8_t *spi_data,size_t len){
    // t_media_processor *processor = get_processor_struct();

    // int free_heap=len;
    //  int ret=0;

    // uint8_t compare_data[4]={0x5a,0x5a,0xa5,0xa5};
    // if (memcmp(&compare_data, spi_data, 2 * sizeof(char)) == 0&&data_recv.total_flag==false) {
    //     data_recv.total=(*spi_data+2)|(*(spi_data+3))<<8|(*(spi_data+4))<<16|(*(spi_data+5))<<24;
    //     data_recv.ptr=spi_data+6;
    //     data_recv.total_flag=true;
    // }
    // if(data_recv.total_flag!=true){
    //     printk("data not total !\n");
    //     memset(spi_data,0,len);
    //     return 0;
    // }
    // if(len>data_recv.total){
    //     data_recv.len=data_recv.total;
    // }
    // else{
    //     data_recv.len=len;
    // }
    // stream_write(processor->spi_pcm_stream , data_recv.ptr , data_recv.len);
    // printk("data_recv.len:%d,data_recv.total:%d\n",data_recv.len,data_recv.total);
    // data_recv.total-=data_recv.len;
    // return data_recv.total;
    return  0;
}
extern void user_stop_dma(const struct device *dev);
/*
 * ==============================================================================
 * TA202录音主任务 - 核心SPI数据传输和音频流管理
 * ==============================================================================
 *
 * 任务功能:
 * - 主要负责从AAC206芯片通过SPI接收编码后的音频数据
 * - 管理音频数据流从录音芯片到编码模块的传输
 * - 协调SPI传输时序和数据缓冲区管理
 *
 * 在音频数据流中的角色:
 * 1. 初始化AAC206芯片和SPI接口
 * 2. 等待录音启动条件满足
 * 3. 循环接收AAC206的编码音频数据
 * 4. 将数据传送到Opus编码模块处理
 * 5. 管理传输状态和错误处理
 *
 * 数据流向:
 * AAC206芯片 -> SPI接口 -> ta202_record_spi_buffer -> Opus流 -> WiFi/BLE -> App
 *
 * 任务流程:
 * 1. 初始化阶段：配置AAC206和SPI接口
 * 2. 等待阶段：等待录音启动信号
 * 3. 传输阶段：循环进行SPI数据接收和转发
 * 4. 清理阶段：录音结束时释放资源
 */
static void ta202_record_mian(void *p1, void *p2, void *p3)
{
    t_media_processor *processor = get_processor_struct();
    int ret=0;
    static uint8_t fist_while_flag=0x11;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
    
    // GPIO调试代码(已注释)
    // sys_write32(0x3103,0x40068044);//gpio_17
	// sys_write32(0x3103,0x40068078);//gpio_30
    
    /*
     * =========================================================================
     * 初始化阶段 - 配置AAC206芯片和SPI接口
     * =========================================================================
     */
    
    // 导入AAC206的SPI配置和初始化函数
    extern struct spi_dt_spec spi_spec_aac206;
    extern int aily_aac206_init();

	// 初始化AAC206芯片：配置SPI接口、加载固件、设置音频参数
	aily_aac206_init();
    
    /*
     * =========================================================================
     * 等待阶段 - 等待录音启动条件
     * =========================================================================
     */
    while(1){//等待MCU不录音
        printk("ta202_record_mian wait:%d,%d,%p\n\n",processor->record_state,processor->record_mode_falg,processor->spi_pcm_stream);
        
        // 检查录音启动条件：
        // 1. 录音状态为RECORD_ING(录音中)或RECORD_PAUSE(暂停)
        // 2. 录音模式不是0x11(本地模式)
        // 3. SPI PCM流已创建
        if((processor->record_state==RECORD_ING||processor->record_state==RECORD_PAUSE)&&processor->record_mode_falg!=0x11){
            if(processor->spi_pcm_stream!=NULL){//录音流存在
                printk("ta202_record_mian\n\n");
                
                // 检查SPI接口是否准备就绪
                if(spi_is_ready(&spi_spec_aac206)){//spi 准备就绪
                    printk("ta202_record_mian\n\n");
                    break;
                }
            }
        }
        os_sleep(10);//让出线程，避免忙等待
    }
    
    printk("ta202_record_mian ready\n\n");
    
    /*
     * =========================================================================
     * 主循环 - SPI数据传输和音频流处理
     * =========================================================================
     */
    while (1){
        // 信号量同步：根据传输状态获取相应的信号量
        if(processor->ta202_record_spi_state==1&&((fist_while_flag&0xf0)==0x10)){//线程获取信号量各获取一次
            printk("state1\n\n");
            k_sem_take(&ta202_spi_trans_in_sem,K_FOREVER);
            fist_while_flag&=0x0f;
        }
        else if(processor->ta202_record_spi_state==0&&((fist_while_flag&0x0f)==0x01))
        {
            printk("state2\n\n");
            k_sem_take(&ta202_spi_trans_out_sem,K_FOREVER);
            fist_while_flag&=0xf0;
        }
        else k_sem_take(&ta202_spi_trans_in_sem,K_FOREVER);
        
        // 根据SPI传输状态执行相应操作
        switch(processor->ta202_record_spi_state){
            case 0://SPI输出结束
                printk("state3\n\n");
                fist_while_flag=0x11;
                processor->ta202_record_spi_ok_to_pro_stop=1;
                
                pro_stop_ta202_record_task_stop();//关闭线程
                os_sleep(10);
                break;
                
            case 1://SPI输出开始
                processor->ta202_record_spi_ok_to_wait_stop=0;
                printk("start spi :%d",os_uptime_get_32());

                // 从AAC206芯片提取编码后的音频数据
                extern int aily_aac206_extract_data(uint8_t *buf, uint32_t buf_len);
                ret = aily_aac206_extract_data(ta202_record_spi_buffer, TA202_RECORD_SPI_BUF_LEN);

                // 检查Opus流是否有足够空间接收数据
                int space = stream_get_space(processor->opus_stream);
                if (space < ret)
                {
                    printk("space:%d\n",space);
                } 
                
                // 将接收到的音频数据写入Opus编码流
                printk("ret:%d\n",ret);
                int t= stream_write(processor->opus_stream , ta202_record_spi_buffer,ret);
                printk("write opus:%d\n",t);
                
                // 通知Opus写入模块有新数据可用
                k_sem_give(&processor->user_sem[OPUS_WRITE_SEM]);

                printk("stop spi :%d",os_uptime_get_32());

                processor->ta202_record_spi_ok_to_pro_stop=0;
                processor->ta202_record_spi_ok_to_wait_stop=1;
                break;
            default:break;
        }
        printk("state6\n\n");
    }
}
struct acts_spi_data {
    struct spi_context ctx;
    const struct device *dma_dev;
    struct k_sem dma_sync;
    uint8_t rxdma_chan;
    uint8_t txdma_chan;
};
void stop_202_spi(void){
    spi_release_dt(&spi_recv_spec);
    struct acts_spi_data *data = (struct acts_spi_data *)spi_recv_spec.bus->data;
    spi_context_complete(&data->ctx, 0);
}

/*
 * ==============================================================================
 * TA202编码主任务 - 音频信号预处理和PCM流转发
 * ==============================================================================
 *
 * 任务功能:
 * - 负责处理从SPI接收的音频数据，进行信号预处理
 * - 提供两种处理模式：带DRC(动态范围压缩)和不带DRC的直通模式
 * - 将处理后的PCM数据传送到音频流中供后续编码使用
 *
 * 在音频数据流中的角色:
 * 1. 接收来自录音任务缓冲区的音频数据
 * 2. 执行AGC(自动增益控制)和DRC处理(如果启用)
 * 3. 将处理后的PCM数据传送到音频流
 * 4. 协调与编码模块的数据传输
 *
 * 数据处理模式:
 * - DRC模式: 启用自动增益控制和动态范围压缩
 * - 直通模式: 不进行信号预处理，直接转发原始数据
 *
 * 音频处理流程:
 * SPI缓冲区 -> AGC/DRC处理 -> PCM数据重组 -> 音频流输出
 */
static void ta202_encode_mian(void *p1, void *p2, void *p3)
{
    t_media_processor *processor = get_processor_struct();
    int free_heap;
    int ret=-1;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
    
    #if(0)//DRC 启用模式 - 带自动增益控制和动态范围压缩
	// DRC(动态范围压缩)处理模式
    // 定义双麦克风输入缓冲区，每通道320个采样点
    short lpsData_mic0[320];
    short lpsData_mic1[320];
    // 输出缓冲区，交错存储双声道数据
    short temp_out_buffer[640];
    short *PcmBuf;
    
    while (1) {
        // 等待编码开始信号
        k_sem_take(&ta202_spi_encde_start_sem,K_FOREVER);
        
        // 将SPI缓冲区数据转换为PCM格式指针
        PcmBuf = (short *)ta202_record_spi_buffer;
        free_heap = TA202_RECORD_SPI_BUF_LEN;
        os_sleep(4);
        
        // 提升CPU性能等级，确保音频处理实时性
        dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "main");
        printk("start send :%d",os_uptime_get_32());
        
        // 设置写入状态标志，允许数据写入
        processor->ta202_record_spi_ok_to_write_stop=1;
        
        // 主处理循环：当还有数据且未收到停止信号时继续处理
        while(free_heap>0&&processor->ta202_record_spi_ok_to_write_stop==1){
            // 检查输出流空间，限制每次写入的数据量
            ret=stream_get_space(processor->spi_pcm_stream);
            if(ret>free_heap){ret=free_heap;}
            if(ret>1280){ret=1280;} // 限制最大写入量为1280字节

            // 从交错的PCM数据中分离双声道
			for (int i = 0; i < 320; i++)
			{
				lpsData_mic0[i] = PcmBuf[2*i];     // 左声道
				lpsData_mic1[i] = PcmBuf[2*i+1];   // 右声道
			}
            
            // AGC处理：自动增益控制，优化音频信号强度
            AGC_Process(lpsData_mic0, lpsData_mic1, lpsData_mic0, lpsData_mic1, 320);
            
            // 将处理后的双声道数据重新交错组合
            for (int j = 0; j < 320; j++) { // interlace output
                temp_out_buffer[2*j] = lpsData_mic0[j] ;
                temp_out_buffer[2*j+1] = lpsData_mic1[j] ;
            }
            
            // 将处理后的数据写入PCM流
            ret=stream_write(processor->spi_pcm_stream , (char *)temp_out_buffer, ret);
            
            // 移动PCM数据指针，处理下一批数据
            PcmBuf = PcmBuf+640;
            free_heap-=ret;
            
            // 等待写入信号，确保数据传输同步
            k_sem_take(&ta202_spi_trans_write_sem,K_FOREVER);
        }
        
        printk("stop send :%d",os_uptime_get_32());
        
        // 恢复正常的CPU性能等级
        dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "main");
        sys_wake_unlock(PARTIAL_WAKE_LOCK);
        
        // 设置写入完成状态
        processor->ta202_record_spi_ok_to_write_stop=2;
        
        // 挂起编码线程，等待下一次激活
        os_thread_suspend(ta202_encode_k_tid);
    }
    #else//没有DRC - 直通模式
    // 直通模式：不进行信号预处理，直接转发原始音频数据
    while (1) {
        // 等待编码开始信号
        k_sem_take(&ta202_spi_encde_start_sem,K_FOREVER);
        
        free_heap = TA202_RECORD_SPI_BUF_LEN;
        os_sleep(4);
        
        // 调试输出：显示SPI缓冲区前100字节数据
        extern void show_reg(u8_t *data, u16_t length);
        printk("data:");
        show_reg(ta202_record_spi_buffer,100);
        printk("\r\n");
        
        printk("start send :%d",os_uptime_get_32());
        processor->ta202_record_spi_ok_to_write_stop=1;
        
        // 直通模式主循环：直接将SPI数据转发到PCM流
        while(free_heap>0&&processor->ta202_record_spi_ok_to_write_stop==1){
            // 检查输出流空间并限制写入量
            ret=stream_get_space(processor->spi_pcm_stream);
            if(ret>free_heap){ret=free_heap;}
            if(ret>1280){ret=1280;}
            
            // 直接从SPI缓冲区写入PCM流，不进行信号处理
            ret=stream_write(processor->spi_pcm_stream , ta202_record_spi_buffer+(TA202_RECORD_SPI_BUF_LEN-free_heap) ,ret);
            free_heap-=ret;
            
            // 等待写入信号
            k_sem_take(&ta202_spi_trans_write_sem,K_FOREVER);
        }
        
        printk("stop send :%d",os_uptime_get_32());
        sys_wake_unlock(PARTIAL_WAKE_LOCK);
        processor->ta202_record_spi_ok_to_write_stop=2;
        os_thread_suspend(ta202_encode_k_tid);
    }
    #endif
}
/*
 * ==============================================================================
 * TA202录音任务启动函数 - 创建和配置录音线程
 * ==============================================================================
 *
 * 功能描述:
 * - 创建TA202录音主任务线程，负责SPI数据传输和音频流管理
 * - 配置线程栈空间、优先级和执行函数
 * - 在系统初始化时调用，建立录音任务运行环境
 *
 * 线程配置参数:
 * - 栈空间: ta202_record_task_stack (20KB)
 * - 线程函数: ta202_record_mian
 * - 优先级: TA202_RECORD_PRIORITY (12)
 * - 参数: NULL (不需要外部参数)
 * - 启动模式: K_NO_WAIT (立即启动)
 *
 * 返回值:
 * - 成功创建的线程ID，用于后续的线程管理操作
 *
 * 调用时机:
 * - 在pro_init_ta202_record_task_init()中调用
 * - 系统初始化阶段建立录音任务基础架构
 */
static k_tid_t start_ta202_record_task(void)
{
	return k_thread_create(&ta202_record_thread, ta202_record_task_stack, TA202_RECORD_STACK_SIZE, 
		(void(*) (void *, void *, void *)) ta202_record_mian, NULL, NULL, NULL, 
		TA202_RECORD_PRIORITY, 0, K_NO_WAIT);
}
static k_tid_t start_ta202_encode_task(void)
{
	return k_thread_create(&ta202_encode_thread, ta202_encode_task_stack, TA202_ENCODE_STACK_SIZE, 
		(void(*) (void *, void *, void *)) ta202_encode_mian, NULL, NULL, NULL, 
		TA202_ENCODE_PRIORITY, 0, K_NO_WAIT);
}
void pro_init_ta202_record_task_init(void){
    ta202_record_k_tid=start_ta202_record_task();
    k_thread_name_set(ta202_record_k_tid, "spi_record_thread");
    pro_stop_ta202_record_task_stop();
    ta202_encode_k_tid=start_ta202_encode_task();
    k_thread_name_set(ta202_encode_k_tid, "send_spi_to_encode_thread");
    os_thread_suspend(ta202_encode_k_tid);
    AGC_Init();
}
void pro_start_ta202_record_task_start(void){
    os_thread_resume(ta202_record_k_tid);
}

void pro_stop_ta202_record_task_stop(void){
    printk("pro_stop_ta202_record_task_stop\n\n");
    os_thread_suspend(ta202_record_k_tid);
}

////////////////////////信号量///////////////////////////////
void ta202_record_spi_trans_in_sem_give(void)
{
    k_sem_give(&ta202_spi_trans_in_sem);
}

void ta202_record_spi_trans_out_sem_give(void)
{
    k_sem_give(&ta202_spi_trans_out_sem);
}

void ta202_record_spi_trans_send_sem_give(void)
{
    k_sem_give(&ta202_spi_trans_send_sem);
}

void ta202_record_spi_trans_write_sem_give(void)
{
    k_sem_give(&ta202_spi_trans_write_sem);
}
