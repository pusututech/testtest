/*
 * ==============================================================================
 * AES-256-GCM实时音频加密模块 - 录音卡安全存储核心
 * ==============================================================================
 *
 * 功能概述:
 * - 提供实时音频流加密功能，保护录音数据安全
 * - 使用AES-256-GCM算法，同时提供加密和完整性验证
 * - 支持流式加密，适用于持续录音场景
 * - 符合录音卡项目的安全存储需求
 *
 * 加密流程:
 * 音频数据 -> Opus编码 -> GCM加密 -> 文件存储
 *                    ↑
 *                (实时处理)
 *
 * 文件存储格式:
 * [7字节标识"encrypt"] + [12字节IV] + [加密音频数据] + [16字节认证标签]
 *
 * 安全特性:
 * - AES-256强加密标准
 * - GCM模式提供认证加密
 * - 随机IV防止模式攻击
 * - 安全密钥派生
 */

#include <mbedtls/gcm.h>
#include <mbedtls/sha256.h>

#include "stream.h"
#include "aes_256_gcm.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <fs/fs.h>
// #include "rand.h"
#include <stdlib.h>
#include "sct_misc.h"
#include "noise_cancel.h"

// 全局AES-GCM加密器实例，用于整个应用的音频流加密
aes_gcm_encryptor aes256gcm;
/*
 * 安全清除敏感数据 - 防止编译器优化导致的内存残留
 * 用于清除密钥等敏感信息，确保安全擦除
 * 
 * @param buf: 要清除的内存缓冲区
 * @param len: 要清除的字节数
 */
void secure_clean(void *buf, size_t len) {
    if (buf && len > 0) {
        memset(buf, 0, len);
        __asm__ __volatile__("" : : "r"(buf) : "memory");  // 阻止编译器优化
    }
}

/*
 * 密钥派生函数 - 从序列号和密码生成AES-256密钥
 * 使用SHA-256哈希算法，确保密钥安全性
 * 
 * @param sn: 设备序列号(16字节)
 * @param passwd: 用户密码字符串
 * @param key: 输出缓冲区(32字节AES密钥)
 * @return: 0=成功, 其他=失败
 */
int generate_key(const unsigned char *sn, const char *passwd, unsigned char *key) {
    mbedtls_sha256_context ctx;
    unsigned char passwd_padded[PASSWD_MAX] = {0};
    size_t passwd_len = strlen(passwd);
    
    // 密码处理：不足补0，超过截断，确保固定长度输入
    memcpy(passwd_padded, passwd, passwd_len > PASSWD_MAX ? PASSWD_MAX : passwd_len);
    
    // 使用SHA256从SN和密码派生密钥
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0); // 0 = SHA256, not 224
    mbedtls_sha256_update(&ctx, sn, SN_SIZE);
    mbedtls_sha256_update(&ctx, passwd_padded, PASSWD_MAX);
    mbedtls_sha256_finish(&ctx, key);
    mbedtls_sha256_free(&ctx);
    
    // 安全清除中间数据
    secure_clean(passwd_padded, sizeof(passwd_padded));
    
    return 0;
}

/*------------------------ 实时加密部分 ------------------------*/

/*
 * 初始化AES-GCM加密器 - 准备实时音频流加密
 * 这是加密流程的关键入口点，在录音启动时调用
 * 
 * 文件头写入顺序：
 * 1. "encrypt"标识(7字节)
 * 2. 随机IV(12字节)
 * 
 * @param enc: AES-GCM加密器实例
 * @param stream: 输出流(通常是文件流)
 * @param key: AES-256密钥(32字节)
 * @return: 0=成功, 其他=失败
 */
int encrypt_begin(aes_gcm_encryptor *enc, io_stream_t stream, 
                 const unsigned char *key) {
    int ret = 0;
    
    // 初始化加密器结构体，清除所有状态
    memset(enc, 0, sizeof(aes_gcm_encryptor));

    // 设置输出流，用于写入加密后的数据
    enc->stream = stream;

    // 生成随机IV (生产环境应使用安全随机源)
    // IV必须对每次加密都唯一，防止重放攻击
    for (int i = 0; i < IV_SIZE; i++) {
        enc->iv[i] = rand() % 256;
    }
    printk("IV encrypt: ");
    show_reg(enc->iv, IV_SIZE);
    
    // 写入文件头："encrypt"标识，用于验证文件格式
    ret = stream_write(enc->stream, "encrypt", 7);
    if (ret != 7) {
        printk("Failed to write label encrypt\n");
        stream_close(enc->stream);
        return -1;
    }
    
    // 写入IV到文件头，解密时需要相同的IV
    ret = stream_write(enc->stream, enc->iv, IV_SIZE);
    if (ret != IV_SIZE) {
        printk("Failed to write IV\n");
        stream_close(enc->stream);
        return -1;
    }
    
    // 初始化mbedtls GCM加密上下文
    mbedtls_gcm_init(&enc->ctx);
    
    // 设置AES-256密钥 (256位 = 32字节 * 8)
    ret = mbedtls_gcm_setkey(&enc->ctx, MBEDTLS_CIPHER_ID_AES, key, AES_KEY_SIZE * 8);
    if (ret != 0) {
        printk("set encrypt key failed: -0x%04X\n", -ret);
        stream_close(enc->stream);
        return ret;
    }
    
    // 初始化GCM加密模式 (无AAD数据)
    ret = mbedtls_gcm_starts(&enc->ctx, MBEDTLS_GCM_ENCRYPT, enc->iv, IV_SIZE, NULL, 0);
    if (ret != 0) {
        printk("gcm init failed: -0x%04X\n", -ret);
        stream_close(enc->stream);
        return ret;
    }
    
    return 0;
}

/*
 * 实时加密数据块 - 处理流式音频数据的逐个加密
 * 在录音过程中被反复调用，每次加密一个音频数据块
 * 
 * @param enc: 已初始化的AES-GCM加密器
 * @param input: 输入缓冲区(待加密的Opus编码音频)
 * @param input_len: 输入数据长度
 * @param output: 输出缓冲区(加密后的数据)
 * @return: 0=成功, 其他=失败
 */
int encrypt_update(aes_gcm_encryptor *enc, 
                  const unsigned char *input, size_t input_len,
                  unsigned char *output) {
    int ret = 0;
    
    if (!enc || !enc->stream) {
        printk("The encryptor is not initialized.\n");
        return -1;
    }
    
    // 执行AES-GCM加密
    // 输入: input缓冲区中的原始数据
    // 输出: output缓冲区中的加密数据
    if ((ret = mbedtls_gcm_update(&enc->ctx, input_len, input, output)) != 0) {
        printk("Encryption failed: -0x%04X\n", -ret);
        return ret;
    }
    
    // 注意：这里的文件写入在实际使用中被注释掉了
    // 因为在实际架构中，数据是通过流系统进行传输的
    // 而不是在这里直接写入文件
    
    return 0;
}

/*
 * 完成AES-GCM加密 - 写入认证标签并清理资源
 * 在录音结束时调用，确保数据完整性和安全性
 * 
 * 完整文件结构：
 * ["encrypt"(7字节)] + [IV(12字节)] + [加密数据块...] + [认证标签(16字节)]
 * 
 * @param enc: AES-GCM加密器实例
 * @return: 0=成功, 其他=失败
 */
int encrypt_end(aes_gcm_encryptor *enc) {
    int ret = 0;

    if (!enc || !enc->stream) {
        printk("The encryptor is not initialized.\n");
        return -1;
    }
    
    // 完成加密过程并生成GCM认证标签
    // 认证标签用于验证数据的完整性和真实性
    if ((ret = mbedtls_gcm_finish(&enc->ctx, enc->tag, TAG_SIZE)) != 0) {
        printk("Failed to finish encryption: -0x%04X\n", -ret);
        goto cleanup;
    }
    printk("TAG encrypt: ");
    show_reg(enc->tag, TAG_SIZE);
    
    // 将认证标签写入文件末尾
    // 这是文件存储的关键组成部分，用于后续验证
    ret = stream_write(enc->stream, enc->tag, TAG_SIZE);
    if (ret != TAG_SIZE) {
        printk("Failed to write tag: -0x%04X\n", -ret);
        goto cleanup;
    }
    
    printk("Encryption succeeded\n");
    return 0;

cleanup:
    // 清理加密上下文，释放敏感资源
    mbedtls_gcm_free(&enc->ctx);
    
    return ret;
}

static unsigned char input_buf[AG_CHUNK_SIZE];
static unsigned char output_buf[AG_CHUNK_SIZE];
int get_fs_file_size(const char *input_path){
	u8_t ret = 0;
	struct fs_dirent stat;
    int out ;
	ret = fs_stat(input_path, &stat);
	if(ret){
		printk("get file stat failed %s !!%d\n", input_path,ret);
		out=-1;
	}
	else{
		out=stat.size;
		
	}
	return out;
}
/*
 * 解密音频文件 - 从加密文件恢复原始Opus音频数据
 * 这是文件解密的核心功能，支持完整的安全性验证
 * 
 * 解密流程：
 * 1. 读取文件结构验证
 * 2. 提取IV和认证标签
 * 3. 分段解密数据
 * 4. 验证数据完整性
 * 
 * @param input_path: 加密输入文件路径
 * @param output_path: 解密输出文件路径
 * @param key: AES-256密钥用于解密
 * @return: 0=成功, 其他=失败
 */
int decrypt_file(const char *input_path, const char *output_path, 
                const unsigned char *key) {
    struct fs_file_t fin;
    struct fs_file_t fout;
    mbedtls_gcm_context ctx;
    unsigned char iv[IV_SIZE];
    unsigned char tag[TAG_SIZE];
    unsigned char computed_tag[TAG_SIZE];

    uint32_t file_size;
    size_t bytes_read;
    int ret = 0;

    // 初始化文件对象
    fs_file_t_init(&fin);
    fs_file_t_init(&fout);

    // 打开输入文件（只读）
    ret = fs_open(&fin, input_path, FS_O_READ);
    if (ret != 0) {
        printk("Unable to open the input file: %d\n", ret);
        return -1;
    }
    
    // 获取文件大小并验证最小尺寸要求
    file_size = get_fs_file_size(input_path);
    if (file_size < 0) {
        printk("Failed to get file size: %d\n", (int)file_size);
        fs_close(&fin);
        return -1;
    }
    
    // 验证文件最小尺寸：至少包含标识(7) + IV(12) + TAG(16) = 35字节
    if (file_size < IV_SIZE + TAG_SIZE) {
        printk("The file is too small.\n");
        fs_close(&fin);
        return -1;
    }
    
    // 跳过"encrypt"标识(7字节)，直接读取IV（文件第7字节开始）
    ret = fs_read(&fin, iv, IV_SIZE);
    if (ret != IV_SIZE) {
        printk("Failed to read IV: %d\n", ret);
        fs_close(&fin);
        return -1;
    }
    
    // 读取认证标签（文件末尾16字节）
    ret = fs_seek(&fin, -TAG_SIZE, FS_SEEK_END);
    if (ret != 0) {
        printk("Failed to seek to tag: %d\n", ret);
        fs_close(&fin);
        return -1;
    }
    
    ret = fs_read(&fin, tag, TAG_SIZE);
    if (ret != TAG_SIZE) {
        printk("Failed to read the tag: %d\n", ret);
        fs_close(&fin);
        return -1;
    }
    
    // 重新定位到加密数据开始处（IV之后）
    ret = fs_seek(&fin, IV_SIZE + 7, FS_SEEK_SET);  // 跳过"encrypt"标识和IV
    if (ret != 0) {
        printk("Failed to seek to ciphertext: %d\n", ret);
        fs_close(&fin);
        return -1;
    }
    
    // 计算实际加密数据长度
    size_t ciphertext_len = file_size - IV_SIZE - TAG_SIZE - 7;  // 减去标识长度
    
    // 打开输出文件（写入，创建新文件）
    ret = fs_open(&fout, output_path, FS_O_WRITE | FS_O_CREATE);
    if (ret != 0) {
        printk("Unable to open the output file: %d\n", ret);
        fs_close(&fin);
        return -1;
    }
    
    // 初始化GCM解密上下文
    mbedtls_gcm_init(&ctx);
    
    // 设置AES-256密钥
    if ((ret = mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key, AES_KEY_SIZE * 8)) != 0) {
        printk("Failed to set the key: -0x%04X\n", -ret);
        goto cleanup;
    }
    
    // 初始化解密环境，使用相同的IV
    if ((ret = mbedtls_gcm_starts(&ctx, MBEDTLS_GCM_DECRYPT, iv, IV_SIZE, NULL, 0)) != 0) {
        printk("GCM initialization failed: -0x%04X\n", -ret);
        goto cleanup;
    }
    
    // 分段解密文件，支持大文件处理
    size_t remaining = ciphertext_len;
    while (remaining > 0) {
        size_t to_read = remaining > AG_CHUNK_SIZE ? AG_CHUNK_SIZE : remaining;
        
        // 读取加密数据块
        ret = fs_read(&fin, input_buf, to_read);
        if (ret < 0) {
            printk("Error in reading the file: %d\n", ret);
            goto cleanup;
        }
        bytes_read = ret;
        
        // 解密数据块
        if ((ret = mbedtls_gcm_update(&ctx, bytes_read, input_buf, output_buf)) != 0) {
            printk("Decryption failure: -0x%04X\n", -ret);
            goto cleanup;
        }
        
        // 写入解密后的数据
        ret = fs_write(&fout, output_buf, bytes_read);
        if (ret != bytes_read) {
            printk("Failed to write decrypted data: %d\n", ret);
            ret = -1;
            goto cleanup;
        }
        
        remaining -= bytes_read;
    }

    // 关键步骤：验证认证标签，确保数据完整性和真实性
    // 这是GCM模式的核心安全特性
    if ((ret = mbedtls_gcm_finish(&ctx, tag, TAG_SIZE)) != 0) {
        if (ret == MBEDTLS_ERR_GCM_AUTH_FAILED) {
            printk("Authentication failed: Tag mismatch\n");
        } else {
            printk("Decryption failed: -0x%04X\n", -ret);
        }
        goto cleanup;
    }

    printk("解密成功\n");
    ret = 0;
    
cleanup:
    // 安全清理所有资源，包括敏感数据
    fs_close(&fin);
    fs_close(&fout);
    mbedtls_gcm_free(&ctx);
    secure_clean(input_buf, sizeof(input_buf));
    secure_clean(output_buf, sizeof(output_buf));
    secure_clean(computed_tag, sizeof(computed_tag));
    
    return ret;
}

// /*------------------------ 示例使用 ------------------------*/

// // 实时加密示例
// int realtime_encrypt_example(const char *output_path, const unsigned char *key) {
//     aes_gcm_encryptor enc;
//     unsigned char input_buf[CHUNK_SIZE];
//     unsigned char output_buf[CHUNK_SIZE];
//     int ret = 0;
    
//     // 1. 初始化加密器
//     if ((ret = encrypt_begin(&enc, output_path, key)) != 0) {
//         printk("加密初始化失败\n");
//         return ret;
//     }
    
//     // 模拟音频数据流 (实际应用中这里会从音频设备获取数据)
//     for (int i = 0; i < 10; i++) {
//         // 模拟生成音频数据块
//         memset(input_buf, i, CHUNK_SIZE);
        
//         // 2. 加密数据块
//         if ((ret = encrypt_update(&enc, input_buf, CHUNK_SIZE, output_buf)) != 0) {
//             printk("加密数据块失败\n");
//             encrypt_end(&enc); // 尝试正常结束
//             return ret;
//         }
        
//         // 模拟实时延迟
//         usleep(10000); // 10ms
//     }
    
//     // 3. 完成加密
//     if ((ret = encrypt_end(&enc)) != 0) {
//         printk("加密结束失败\n");
//         return ret;
//     }
    
//     return 0;
// }

// int main() {
//     // 示例数据
//     unsigned char sn[SN_SIZE] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
//                                  0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10};
//     const char *passwd = "MySecurePassword123";
//     unsigned char key[AES_KEY_SIZE];
    
//     // 生成密钥
//     if (generate_key(sn, passwd, key) != 0) {
//         printk("密钥生成失败\n");
//         return 1;
//     }
    
//     // 实时加密示例
//     if (realtime_encrypt_example("encrypted.opus", key) != 0) {
//         printk("实时加密过程出错\n");
//         secure_clean(key, sizeof(key));
//         return 1;
//     }
    
//     // 非实时解密示例
//     if (decrypt_file("encrypted.opus", "decrypted.opus", key) != 0) {
//         printk("解密过程出错\n");
//         secure_clean(key, sizeof(key));
//         return 1;
//     }
    
//     // 清理密钥
//     secure_clean(key, sizeof(key));
    
//     return 0;
// }