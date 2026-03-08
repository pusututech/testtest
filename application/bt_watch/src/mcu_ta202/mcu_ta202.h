#ifndef _MCU_TA202_H
#define _MCU_TA202_H
#include <soc.h>
#include <drivers/gpio.h>
#include <file_stream.h>

#include <os_common_api.h>
#include <mem_manager.h>
#include "fs/fs_interface.h"
#include "app_buttons.h"
#include "sct_event_log.h"
#define SET_MCU_STATE(a,b)   	do { \
									printk("SET_MCU_STATE %d %d\n",a,b);\
									if(a&&b) event_type_code_save(0XA0,0x40);\
									else if(a&&!b) event_type_code_save(0XA0,0x41);\
									else if(!a&&b) event_type_code_save(0XA0,0x42);\
									else if(!a&&!b) event_type_code_save(0XA0,0x43);\
								} while (0)

#define RET_MCU					do { \
									printk("reset mcu\n");\
								} while (0)

#define MOTOR_SARTE_1S			do { \
									SET_GPIO_LOW(dev_motor); \
									os_sleep(10); \
									SET_GPIO_HIGH(dev_motor); \
									os_sleep(300); \
									SET_GPIO_LOW(dev_motor); \
								} while (0)
								
#define MOTOR_STOP_300MS		do { \
									SET_GPIO_LOW(dev_motor); \
									os_sleep(10); \
									SET_GPIO_HIGH(dev_motor); \
									os_sleep(100); \
									SET_GPIO_LOW(dev_motor); \
									os_sleep(100); \
									SET_GPIO_HIGH(dev_motor); \
									os_sleep(100); \
									SET_GPIO_LOW(dev_motor); \
								} while (0)
	
typedef enum{
	POWER_ON_S,
	RECORD_START_S,
	MCU_SLEEP_S,
	OTA_S,
	NUMBER_S,
}record_202_state_t;

#define POWER_ON_MODE 			SET_MCU_STATE(1,1)
#define RECORD_START_MODE 		SET_MCU_STATE(0,0)
#define MCU_SLEEP_MODE 			SET_MCU_STATE(0,1)
#define OTA_MODE 				SET_MCU_STATE(1,0)

#define TA202_START_TIME		400
#define TA202_1S_TIME			1000
#define APP_TA202_1S_TIME			550
extern struct spi_dt_spec spi_recv_spec;
void uart_rev_ver_init(void);

void uart_send_poweron(uint8_t *data,uint8_t len,uint8_t record_continue, uint32_t time);
uint8_t * uart_recv_ver_get(void);
void pro_start_ta202_ota_task_start(void);
void pro_stop_ta202_ota_task_stop(void);


uint32_t get_spi_heap(uint8_t *spi_data,size_t len);

/// @brief 		
/// @param  	
void pro_init_ta202_record_task_init(void);
void pro_start_ta202_record_task_start(void);
void pro_stop_ta202_record_task_stop(void);

void ta202_record_spi_trans_in_sem_give(void);
void ta202_record_spi_trans_out_sem_give(void);
void ta202_record_spi_trans_send_sem_give(void);
void ta202_record_spi_trans_write_sem_give(void);
#endif    
