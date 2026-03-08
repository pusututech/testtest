#ifndef __MY_FS_H__
#define __MY_FS_H__
#include <msg_manager.h>
#include "noise_cancel.h"
#include <os_common_api.h>
#include <mem_manager.h>
#include <fs/fs.h>
// #include "ff.h"

#define RECORD_TIME_USER_RTC 1

typedef struct t_file{
	uint8_t index;
	char name[124];
	unsigned int time;
	bool have_data;
} my_file;

typedef struct fs_file_in_t{
	uint8_t free_ratio;
	uint8_t used_ratio;
	// #if(0)
	uintptr_t total_space;
	uintptr_t free_space;
	uintptr_t used_space;
	// #else
	// uint64_t total_space;
	// uint64_t free_space;
	// uint64_t used_space;
	// #endif
}fs_file_info;

typedef struct t_hard_version{
	
	char board_vers[20];
	
}hard_version;


typedef struct t_soft_version{
	char fw_vers[20];
	char wifi_vers[20];
	char mcu_vers[20];

}soft_version;

typedef struct t_version{
	// hard_version hard;
	soft_version soft;
}version;

void model_write_file(void);

void create_folder(const char *folder_path);
uint8_t file_is_exist(const char *folder_path);
void create_folder_chmod(const char *folder_path);
int check_my_file_null(my_file *file);
unsigned int get_record_time(unsigned int start_record_time);
int list_and_delete(const char *dir_path, const char *file_to_delete);
int check_and_delete_file(const char *file_name);

int emmc_get_file(uint8_t in);
int delete_file(my_file *file,uint8_t index);
int delete_file_from_name(my_file *file,uint8_t *name,uint8_t len);
int modify_file_name(my_file *file,uint8_t index,char* new_name);

int send_file_data(my_file *file,uint8_t num_file,uint8_t *send_ptr);
int send_one_file_data(my_file *file,uint8_t file_index,uint8_t *send_ptr);
int open_file_send(uint8_t file_index);
int open_file_send_from_name(uint8_t *file_name,uint8_t file_name_len);
uint8_t set_file_time(uint8_t *file_name);
void get_free_space(void);

int delete_path(void);
int delete_record_file_txt(void) ;
void check_record_file_(void) ;
void fs_part_202(void);
void fs_part_stop_to_app(uint8_t type);
void factory_init(void);

void factory_set(void);
void factory_set2(void);
void fs_destroy_stream(io_stream_t handle);

void user_rtc_set_alam(bool enable);
void user_rtc_init(void);
int get_file_info(void);
int get_file_size(int *boot_len,int *fw_len);
int get_file_exist(char *path,char *file);
void get_send_version(char *send);
uint8_t nvram_config_setmoren(void);
#endif

