#ifndef AILY_AAC206_H
#define AILY_AAC206_H

#define  SYNTIANT_TRACE_DEBUG
// #define  SPI_TRANS_DEBUG

/* SPI rate */
#define DEFAULT_SPI_RATE                1*1000*1000//actually it is 12.8Mhz or maybe adjust speed later
#define SPI_READ_DELAY                  4

#define LOAD_SPLIT_SIZE 1024
/** maximum transfer size on the device */
#define SYNTIANT_MAX_BLOCK_SIZE         (LOAD_SPLIT_SIZE * 2)//2048//(128)//maybe adjust bigger size
#define TRANSFER_BLOCK_SIZE             (SYNTIANT_MAX_BLOCK_SIZE+16)

/** maximum tank buffer size on the device */
#define SAMPLE_TANK_SIZE_MS             4000//maybe adjust bigger size
#define ALGO_CONFIG_WINSTEP             20
#define ID_111                          111

/* Set based on DSP FW by watching address of gDbg2 */
#define DEBUG_DBG2_ADDR               (0x300846d0)
#define DEBUG_DBG_ADDR                (0x30083030)
#define DEBUG_CNT_ADDR                (0x30082924)
#define SYNTIANT_AFE                   0x53594E54

#define CUSTOM_MUTLI_INPUT_ALGO_CONFIG_SIGNATURE    0x04030201
#define CUSTOM_MUTLI_INPUT_ALGO_CONFIG_MAX_SIZE     32
#define CUSTOM_MUTLI_INPUT_ALGO_CONFIG_EXEC_TYPE    1

void aily_aac206_init(void);
int aily_aac206_read(void);
uint32_t aily_aac206_extract_data(uint8_t *buf, uint32_t buf_len);
void aily_aac206_deinit(void);
#endif
