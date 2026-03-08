/** @file
 *  @brief serial uart Service 
 */

/*
 * Copyright (c) 2018 Smartcores (Jiaxing) Technology Co., Ltd.
 *
 * 
 */
#ifndef _AES_256_GCM_H
#define _AES_256_GCM_H

#include <mbedtls/gcm.h>
#include "stream.h"
#ifdef CONFIG_USER_AES_256_GCM

#endif

#define AES_KEY_SIZE 32       // 256 bits
#define IV_SIZE 12            // 12字节 IV
#define TAG_SIZE 16           // 16字节认证标签
#define SN_SIZE 16            // 设备SN长度
#define PASSWD_MAX 16         // 密码最大长度
#define AG_CHUNK_SIZE 1024    // 分段处理大小

// 加密上下文结构体
typedef struct {
    mbedtls_gcm_context ctx;
    unsigned char iv[IV_SIZE];
    unsigned char tag[TAG_SIZE];
    io_stream_t stream;
} aes_gcm_encryptor;

int encrypt_begin(aes_gcm_encryptor *enc, io_stream_t stream, 
                 const unsigned char *key);

int encrypt_update(aes_gcm_encryptor *enc, 
                  const unsigned char *input, size_t input_len,
                  unsigned char *output);
int encrypt_end(aes_gcm_encryptor *enc);
int decrypt_file(const char *input_path, const char *output_path, const unsigned char *key);
extern aes_gcm_encryptor aes256gcm;
#endif    /* _AES_256_GCM_H */
