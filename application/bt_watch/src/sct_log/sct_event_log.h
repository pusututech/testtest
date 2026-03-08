
#ifndef __SCT_EVENT_LOG_H__
#define __SCT_EVENT_LOG_H__

//#include "NVRAM_API.h"
#include "stream.h"
#define  EN_EVENT_PRINT 0

#define USERAPP_USELOG 1
#define EVENT_LOG_START_ADDR 0x20e000
#define EVENT_LOG_END_ADDR (EVENT_LOG_START_ADDR+0x100000)

typedef enum
{
    USER_LOG_WRITE_SRV_CMD_WRITE = 0x02,
    USER_LOG_WRITE_SRV_CMD_GET_FILE_SIZE = 0x05,
} user_log_write_srv_cmd_t;

#if(USERAPP_USELOG==0)
void event_err_code_save(char type,uint8_t code);
#else
void event_type_code_save(char type,uint8_t code);
#endif
void event_code_save(char type,uint8_t code,uint8_t *data, uint8_t len);
void event_logger_init(void);
void event_logger_reset(void);
void event_save(void *data, uint8_t len);
void event_read(uint32_t offset,void *events, uint8_t nBytes);
#if EN_EVENT_PRINT
//void EVENT_MES_ERR(uint8_t code);
void print_event_log(void);
#endif
uint32_t get_event_log_addr(void);
int flash_force_read(uint32_t offset,void *data, uint8_t nBytes);
int myFlash_write(const struct device * dev, off_t offset, const void * data, size_t len);
int event_all_log_read(void *data, uint32_t nBytes);

io_stream_t coredump_log_stream_open(void);
int coredump_log_stream_close(void);

int log_write_srv_init(void);
int log_write_surplus_data(void);
#endif
