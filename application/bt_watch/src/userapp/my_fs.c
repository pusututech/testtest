#include <os_common_api.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <srv_manager.h>
#include "app_defines.h"
#include "stdio.h"
#include <bt_manager.h>
#include <fs/fs.h>
//#include "noise_cancel.h"
#include "userapp.h"
#include "sus.h"
#include <my_fs.h>
#include <sct_hw_version.h>
#include "ff.h"
#include <drivers/rtc.h>
#include "hotplug_manager.h"
#include "wifi_con.h"
#include "alarm_manager.h"
#include "sys_wakelock.h"
#include <file_stream.h>
#include <stream.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_track.h>
#include <audio_record.h>
#include <ringbuff_stream.h>
#include <ringbuff_stream_out.h>
#include <file_stream.h>
#include <wkt.h>
#include "tw_spi.h"
#include "task_wdt_manager.h"
#ifdef CONFIG_USER_AES_256_GCM
#include "aes_256_gcm.h"
#endif
extern char record_file[124+13];

#define SOFT_VERSION "1.0.0"
extern int nvram_config_set(const char *name, const void *data, int len);
extern void ver_send(void);
uint8_t app_cmd[2],app_cmd1[3],app_cmd2[3];
void model_write_file(void){
	t_media_processor *processor = get_processor_struct();
	uint8_t uart_cmd[11];
	uint8_t sign_info[100];
	memset(sign_info,0,sizeof(sign_info));
	struct fs_dirent stat;
	int ret;

	if(processor->FW3085_Ver[0]!=0&&processor->TL8711_Ver[0]!=0&&processor->MCU_202_Ver[0]!=0){
		printf("pro create MODEL.txt");
		ret = fs_stat("/SD:/MODEL.txt", &stat);
		if(ret== -2){//没有文件,创建文件
			printf("create MODEL.txt");
			io_stream_t stream = file_stream_create((void *)"/SD:/MODEL.txt");
			if (!stream)
				return ;
			if (stream_open(stream, MODE_IN_OUT)) {
				stream_destroy(stream);
				return ;
			}
			uart_cmd[0]='V';
			uart_cmd[1]=processor->FW3085_Ver[1];
			uart_cmd[2]=processor->FW3085_Ver[2];
			uart_cmd[3]=processor->FW3085_Ver[3];
			uart_cmd[4]='.';
			uart_cmd[5]=processor->TL8711_Ver[1];
			uart_cmd[6]=processor->TL8711_Ver[3];
			uart_cmd[7]='.';
			uart_cmd[8]=processor->MCU_202_Ver[1];
			uart_cmd[9]=processor->MCU_202_Ver[3];
			uart_cmd[10]='\0';
			sprintf(sign_info,"Model Name :ARP301\r\nFW Version :%s\r\nSerial Number:%s\r\n",uart_cmd,&processor->manufacturer_data[8]);
			stream_write(stream, sign_info, strlen(sign_info));
			stream_close(stream);
			stream_destroy(stream);
		}
	}
}
void create_folder(const char *folder_path) {

	int err;
	struct fs_dirent stat;

    err = fs_stat(folder_path, &stat);
	if(err== -2){//创建文件夹

    	err = fs_mkdir(folder_path);
		if (err) {
	        printk("Error creating folder %s: %d\n", folder_path, err);
	    } else {
	        printk("Folder %s created successfully.\n", folder_path);
	    }
	}
	else{//文件夹已存在
		printk("folder %s: %d is exist\n", folder_path, err);
	}
}

uint8_t file_is_exist(const char *folder_path){
	int err;
	struct fs_dirent stat;

    err = fs_stat(folder_path, &stat);
	if(err== -2){//文件不存在
		return 0;
	}
	else{//文件已存在
		printk("file %s: %d is exist,file size:%d\n", folder_path, err,stat.size);
		return 1;
	}
}
void create_folder_chmod(const char *folder_path) {

	int err;
	struct fs_dirent stat;

    err = fs_stat(folder_path, &stat);
	if(err== -2){//创建文件夹

    	err = fs_mkdir(folder_path);
		if (err) {
	        printk("Error creating folder %s: %d\n", folder_path, err);
	    } else {
	        printk("Folder %s created successfully.\n", folder_path);
			f_chmod(folder_path, AM_HID, AM_HID);
	    }
	}
	else{//文件夹已存在
		printk("folder %s: %d is exist\n", folder_path, err);
	}
}
int list_and_delete(const char *dir_path, const char *file_to_delete)
{
    struct fs_dirent dirent;
    struct fs_dir_t dir={0};
    int ret=0;
	char file[124+13];
    ret = fs_opendir(&dir, dir_path);
    if (ret < 0) {
        printk("Failed to open directory: %d\n", ret);
        return ret ;
    }

	printk("File_to_delete:%s\r\n",file_to_delete);
	sprintf(file,"/SD:/record%s",file_to_delete);//目录存储文件

    while ((fs_readdir(&dir,&dirent))== 0) {
		if (dirent.name[0] == '\0'){//文件结束
			break;
		}
        printk("File: %s\n", dirent.name);
		ret=strcmp(dirent.name, &file_to_delete[1]);
        if (ret == 0) {
            ret = fs_unlink(file);
            if (ret < 0) {
                printk("Failed to delete file: %d\n", ret);
            } else {
                printk("File deleted successfully.\n");
				break;
            }
        }
		else {
			ret=-1;
		}
    }

    fs_closedir(&dir);
	return ret;
}

// 根据文件名判断文件大小是否为空，为空则删除文�?
int check_and_delete_file(const char *file_name) {
	char file[124+13];

	sprintf(file,"/SD:/record%s",file_name);//目录存储文件
    struct fs_dirent stat;
    int err = fs_stat(file, &stat);
    if (err) {
        // 文件不存在或其他错误
        printk("Error getting file stats for %s: %d\n", file, err);
        return err;
    }

    if (stat.size == 0) {
        // 文件大小为空，删除
        err = fs_unlink(file);
        if (err) {
            printk("Error deleting file %s: %d\n", file, err);
        } else {
            printk("File %s is empty and has been deleted.\n", file);
        }
		err = -1;
    } else {
        printk("File %s is not empty, size is %d bytes.\n", file, stat.size);

    }
	return err;
}

// int flash_get_file(const char *file_name) {
// 	char file[50];

// 	sprintf(file,"/SD:/record%s",file_name);//目录存储文件
//     struct fs_dirent stat;
//     int err = fs_stat(file, &stat);
//     if (err) {
//         // 文件不存在或其他错误
//         printk("Error getting file stats for %s: %d\n", file, err);
//         return err;
//     }

//     if (stat.size == 0) {
//         // 文件大小为空，删除文
//         err = fs_unlink(file);
//         if (err) {
//             printk("Error deleting file %s: %d\n", file, err);
//         } else {
//             printk("File %s is empty and has been deleted.\n", file);
//         }
//     } else {
//         printk("File %s is not empty, size is %d bytes.\n", file, stat.size);
//     }
// 	return err;
// }
int emmc_get_file(uint8_t in){//my_file *file
	t_media_processor *processor = get_processor_struct();
	printk("num:%d\r\n",processor->num_file);
	#if 0
		struct fs_dirent dirent;
		struct fs_dir_t dir={0};
		int ret=0;
		int i=0;
		// char file[50];
		// processor->record_path="/SD:/record";
		// create_folder(processor->record_path);
	
		ret = fs_opendir(&dir,processor->record_path);
		if (ret < 0) {
			printk("Failed to open directory: %d\n", ret);
			return ret ;
		}
	//	printk("File_to_delete:%s\r\n",file_to_delete);
	//	sprintf(file,"/NOR:/record%s",file_to_delete);
	
		while ((fs_readdir(&dir,&dirent))== 0) {
			if (dirent.name[0] == '\0') {
				processor->num_file=i;
				printk("num:%d",processor->num_file);
				break;
			}
			processor->record_file_toil[i].name[0]='/';
			memcpy(&processor->record_file_toil[i].name[1],dirent.name,strlen(dirent.name));
			processor->record_file_toil[i].name[strlen(dirent.name)+2]='\0';
			processor->record_file_toil[i].index=i;
			processor->record_file_toil[i].time=dirent.size/4000;
			processor->record_file_toil[i].have_data=true;
			printk("name: %s,size:%d,time:%d s\n", dirent.name,dirent.size,processor->record_file_toil[i].time);
			i++;
		}
		fs_closedir(&dir);
		return ret;
	#else
		// char file[50];
		io_stream_t record_file = NULL;
		struct fs_dirent dirent;
		struct fs_dir_t dir={0};
		int i=0;
		int flag=0;
		// sprintf(file,"/SD:/record_file.bin");
		const char *file="/SD:/record_file.bin";
		uint8_t unlink_file[300];
		int ret=0;
		if(in==1){//写入信息
			if(fs_unlink(file)){
				printk("delete file:%s fail\r\n",file);
			}
			else{
				printk("delete file:%s ok\r\n",file);
			}
			record_file = file_stream_create(file);
			if (record_file==NULL){
				printk("Failed to create file: %s\n",file);
				return -1;
			}
			else{
				printk("create file:%s ok\r\n",file);
			}
			if (stream_open(record_file, MODE_IN_OUT)) {
				stream_close(record_file);
				stream_destroy(record_file);
				printk("Failed to open file: %s\n",file);
				return -1;
			}
			if(stream_write(record_file, (uint8_t *)processor->record_file_toil, sizeof(my_file)*CONFIG_FS_FATFS_NUM_FILES)>0){
				printk("write succeed\r\n");
				ret=stream_write(record_file, &processor->num_file, 1);
				if(ret==1){
					printk("write num succeed:%d\r\n",processor->num_file);
				}
				// for(ret=0;ret<CONFIG_FS_FATFS_NUM_FILES;ret++){
				// 	printk("ret:%d,index:%d,name:%s,time:%dms,num:%d\r\n",ret,
				// 		processor->record_file_toil[ret].index,
				// 		processor->record_file_toil[ret].name,
				// 		processor->record_file_toil[ret].time,
				// 		processor->num_file);
				// }
			}
			if(record_file) {
				stream_close(record_file);
				stream_destroy(record_file);
			}
			return 0;
		}
		else if(in==0){//读取信息
			// while (max_retry--) {
			// 	ret = fs_open(&processor->record_file_f, file, FS_O_READ|FS_O_WRITE);
			// 	printk("record file is busy, retrying:%d\n",ret);
			// 	k_sleep(K_MSEC(100));  // 延迟100ms后重试
			// }
			ret = fs_open(&processor->record_file_f, file, FS_O_READ);
			if (ret) {
				printk("record file open failed %s !!,%d\n", file,ret);
				printk("flie num:%d\n",processor->num_file);
					record_file = file_stream_create(file);
					if (record_file==NULL){
						printk("Failed to create file: %s\n",file);
						goto out1;
						
					}
					else{
						printk("create file:%s ok\r\n",file);
					}
					if (stream_open(record_file, MODE_IN_OUT)) {
						stream_close(record_file);
						stream_destroy(record_file);
						printk("Failed to open file: %s\n",file);
						goto out1;
					}
					if(stream_write(record_file, (uint8_t *)processor->record_file_toil, sizeof(my_file)*CONFIG_FS_FATFS_NUM_FILES)>0){
						printk("write succeed\r\n");
						ret=stream_write(record_file, &processor->num_file, 1);
						if(ret==1){
							printk("write flie num:%d\n",processor->num_file);
						}
					}
					if(record_file) {
						stream_close(record_file);
						stream_destroy(record_file);
					}
				goto retry;
			}
			else{
				printk("record file open succeed %s !!\n", file);
			}
			// if(fs_read(&processor->record_file_f, (uint8_t *)processor->record_file_toil, sizeof(my_file)*CONFIG_FS_FATFS_NUM_FILES)>0){
			// 	printk("read succeed\r\n");
			// 	ret=fs_read(&processor->record_file_f, &processor->num_file, 1);
			// 	if(ret==1){
			// 		printk("flie num:%d\n",processor->num_file);
			// 	}
			// 	// for(ret=0;ret<CONFIG_FS_FATFS_NUM_FILES;ret++){
			// 	// 	printk("ret:%d,index:%d,name:%s,time:%dms,num:%d\r\n",ret,
			// 	// 		processor->record_file_toil[ret].index,
			// 	// 		processor->record_file_toil[ret].name,
			// 	// 		processor->record_file_toil[ret].time,
			// 	// 		processor->num_file);
			// 	// }
			// 	if(fs_unlink(file)){
			// 		printk("delete file:%s fail\r\n",file);
			// 	}
			// 	else{
			// 		printk("delete file:%s ok\r\n",file);
			// 	}
			// }
			fs_close(&processor->record_file_f);
			retry:
			// char file[50];
			// processor->record_path="/SD:/record";
			// create_folder(processor->record_path);
			ret = fs_opendir(&dir,processor->record_path);
			if (ret < 0) {
				printk("Failed to open directory: %d\n", ret);
				goto out1;
			}
		//	printk("File_to_delete:%s\r\n",file_to_delete);
		//	sprintf(file,"/NOR:/record%s",file_to_delete);
			while ((fs_readdir(&dir,&dirent))== 0) {
				if (dirent.name[0] == '\0') {
					printk("flie num:%d\n",processor->num_file);
					break;
				}
				if(strstr(dirent.name, ".asr")!=NULL){
					printk("file:%s\r\n",dirent.name);
					for(i=0;i<processor->num_file;i++){
						if(strcmp(dirent.name, &processor->record_file_toil[i].name[1])==0){
							printk("file:%s",dirent.name);
							flag=1;
							break;//文件列表已经找到了;
						}
						else{
							flag=0;
						}
					}
					if(processor->num_file==0){
						flag=0;
					}
					if(flag==0){
						printk("pro delete file\r\n");
						if(dirent.size!=0){
							processor->record_file_toil[processor->num_file].name[0]='/';
							if(strlen(dirent.name)<123){
								memcpy(&processor->record_file_toil[processor->num_file].name[1],dirent.name,strlen(dirent.name));
								processor->record_file_toil[processor->num_file].name[strlen(dirent.name)+2]='\0';
								processor->record_file_toil[processor->num_file].index=i;
								processor->record_file_toil[processor->num_file].time=dirent.size/4000;
								processor->record_file_toil[processor->num_file].have_data=true;
								printk("name: %s,size:%d,time:%d s\n", dirent.name,dirent.size,processor->record_file_toil[i].time);
								processor->num_file++;
							}
						}
						else if(dirent.size==0){
							sprintf(unlink_file,"/SD:/record/%s",dirent.name);

							ret=fs_unlink(unlink_file);
							if(ret){
								printk("delete file:%s fail:ret=%d\r\n",unlink_file,ret);
							}
							else{
								printk("delete file:%s ok:ret=%d\r\n",unlink_file,ret);
							}
						}
						flag=1;
					}
				}
			}
			fs_closedir(&dir);
			if(fs_unlink(file)){
				printk("out to delete file fail\r\n");
			}
			else{
				printk("out to delete file ok\r\n");
			}
			return 0;
			out1:
			printk("err go out to delete file \r\n");
			if(fs_unlink(file)){
				printk("delete file fail\r\n");
			}
			else{
				printk("delete file ok\r\n");
			}
			return -1;

		}else if(in==2){
			#if(0)
			ret = fs_opendir(&dir,processor->record_path);
			if (ret < 0) {
				printk("Failed to open directory: %d\n", ret);
				return ret ;
			}
			i=0;
			while ((fs_readdir(&dir,&dirent))== 0) {
				if (dirent.name[0] == '\0') {
					break;
				}
				i++;
			}
			if(i==0){//文件夹为空
				i = fs_stat(file, &dirent);
				if(i== -2){//文件不存在
					i=1;
				}
				else{
					i=0;
				}
			}
			else i=0;
			fs_closedir(&dir);
			return i;
			#else 
			return 0;
			#endif
		}
	#endif
	return 0;
}

//根据序列号删除文�?
int delete_file(my_file *file,uint8_t index)
{
	int ret=-1,i;
	t_media_processor *processor = get_processor_struct();

	for(i=0;i<CONFIG_FS_FATFS_NUM_FILES;i++)
	{
		if(file[i].have_data){
			if(file[i].index==index)
			{
				ret=list_and_delete(processor->record_path,file[i].name);
				if(ret<0){//删除失败
					printk("delete failed\r\n");
					return ret;
				}
				else{//删除成功
					printk("delete succeed\r\n");
					processor->num_file--;
					file[i].have_data=false;
				}
			}
			if(ret>=0&&file[i].index>0)//删除成功
			{
				file[i].index--;
			}
			printk("file index:%d,name:%s\r\n",file[i].index,file[i].name);
		}
	}
	return ret;
}

int delete_file_from_name(my_file *file,uint8_t *name,uint8_t len)
{
	// int ret=-1,i;
	int ret=-1;
	char file_name[124+13];
	t_media_processor *processor = get_processor_struct();
	snprintf(file_name,len+2,"/%s",name);
	ret=list_and_delete(processor->record_path,file_name);
	if(ret<0){//删除失败
		printk("delete failed\r\n");
		return ret;
	}
	else{//删除成功
		printk("delete succeed\r\n");
		check_record_file_();
		// if(strstr(name, ".asr")!=NULL){
		// 	for(i=0;i<CONFIG_FS_FATFS_NUM_FILES;i++)
		// 	{
		// 		if(strncmp(&file[i].name[1],name,len)==0){
		// 			memset(&file[i],0,sizeof(my_file));
		// 			processor->num_file--;
		// 			printk("delete opus succeed\r\n");
		// 			break;
		// 		}
		// 	}
		// }
	}
	return ret;
}

int wifi_delete_file_from_name(uint8_t *name,uint8_t len){ 
	t_media_processor *processor = get_processor_struct();
	return delete_file_from_name(processor->record_file_toil,name,len);
}

int modify_file_name(my_file *file,uint8_t index,char* new_name){
	
	int ret=-1,i;
	t_media_processor *processor = get_processor_struct();
	char file_new[50]={0},file_old[50]={0};

	for(i=0;i<CONFIG_FS_FATFS_NUM_FILES;i++)
	{
		if(file[i].have_data){
			if(file[i].index==index)
			{
//				sprintf(file_old,"%s/%s",&file[i].name[1]);
				printk("new:%s\n",new_name);
				sprintf(file_old,"%s/%s",processor->record_path,&file[i].name[1]);

				sprintf(file_new,"%s/%s",processor->record_path,new_name);
				printk("new:%s,old:%s\n",file_new,file_old);

				ret=fs_rename(file_old,file_new);
				if(ret<0){
					printk("modify failed:%s\r\n",file_new);
					return ret;
				}
				else{
					printk("modify succeed\r\n");
					strcpy(&file[i].name[1], new_name);
					ret=set_file_time(file[i].name);
					if(ret!=0){
						printk("set time failed\r\n");
					}
				}
			}
			printk("file index:%d,name:%s\r\n",file[i].index,file[i].name);
		}
	}
	return ret;
}	

int get_file_info(void){//my_file *file
	t_media_processor *processor = get_processor_struct();

    struct fs_dirent dirent;
    struct fs_dir_t dir={0};
    int ret=0;
//	char file[50];
    ret = fs_opendir(&dir, processor->record_path);
    if (ret < 0) {
        printk("Failed to open directory: %d\n", ret);
        return ret ;
    }
//	printk("File_to_delete:%s\r\n",file_to_delete);
//	sprintf(file,"/NOR:/record%s",file_to_delete);

    while ((fs_readdir(&dir,&dirent))== 0) {
		if (dirent.name[0] == '\0') {
			break;
		}
        printk("File name: %s\n", dirent.name);
		printk("File time: %dms\n\r\n", dirent.size/record_bps);//file_size * 8 / bitrate
    }

    fs_closedir(&dir);
	return ret;
}

int get_file_size(int *boot_len,int *fw_len){//my_file *file
    struct fs_dirent dirent;
    struct fs_dir_t dir={0};
    int ret=0;
//	char file[50];
// "SD:/ta202_ota/grus.boot"
    ret = fs_opendir(&dir, "/SD:/ta202_ota");
    if (ret < 0) {
        printk("Failed to open directory: %d\n", ret);
        return ret ;
    }
//	printk("File_to_delete:%s\r\n",file_to_delete);
//	sprintf(file,"/NOR:/record%s",file_to_delete);

    while ((fs_readdir(&dir,&dirent))== 0) {
		if (dirent.name[0] == '\0') {
			break;
		}
        else if(!strcmp(dirent.name,"grus.boot")){
           *boot_len=dirent.size;
        }
        else if(!strcmp(dirent.name,"mcu_ota.bin")){
           *fw_len=dirent.size;
        }
        printk("File name: %s\n", dirent.name);
		printk("File time: %dms\n\r\n", dirent.size);
    }

    fs_closedir(&dir);
	return ret;
}

int get_file_exist(char *path,char *file){//my_file *file
    struct fs_dirent dirent;
    struct fs_dir_t dir={0};
    int ret=0;
//	char file[50];
// "SD:/ta202_ota/grus.boot"
    ret = fs_opendir(&dir, path);
    if (ret < 0) {
        printk("Failed to open directory: %d\n", ret);
        return ret ;
    }
//	printk("File_to_delete:%s\r\n",file_to_delete);
//	sprintf(file,"/NOR:/record%s",file_to_delete);
    while ((fs_readdir(&dir,&dirent))== 0) {
		ret=-1;
		if (dirent.name[0] == '\0') {
			break;
		}
        else if(!strcmp(dirent.name,file)){
			ret=0;
            break;
        }
    }

    fs_closedir(&dir);
	return ret;
}


int send_file_data(my_file *file,uint8_t num_file,uint8_t *send_ptr)
{
	int len=0,lensum=0;
#ifdef CONFIG_DJ_CUSTOMER
	uint8_t file_temp[300];
	struct fs_dirent stat;
#endif
	static int i=0,j=0;
    uint8_t send_file_ptr=0;
	send_ptr+=1;
	for(;i<num_file;i++)
	{
		for(;j<CONFIG_FS_FATFS_NUM_FILES;j++)
		{
			if(file[j].have_data)//存在文件
			{
				// if(i==file[j].index)
				{goto sumlen;}
			}
		}
		sumlen:
	#ifndef CONFIG_DJ_CUSTOMER
		printk("gj\n");
		len=4+strlen(&file[file[j].index].name[1]);
			*send_ptr=file[j].index;
			*(send_ptr+1)=(uint8_t)((file[file[j].index].time)>>8);
			*(send_ptr+2)=(uint8_t)((file[file[j].index].time));
			*(send_ptr+3)=len-4;
			strcpy(send_ptr+4,&file[file[j].index].name[1]);
			send_ptr+=len;
			lensum+=len;
		send_file_ptr++;
		j++;
		if(send_file_ptr==13){
			 i++;
			break;
		}
	#else
		printk("dj\n");
		sprintf(file_temp,"/SD:/record%s",file[file[j].index].name);//目录存储文件
		fs_stat(file_temp, &stat);
		len=4+strlen(&file[file[j].index].name[1])+4;
			*send_ptr=file[j].index;
			*(send_ptr+1)=(uint8_t)((file[file[j].index].time)>>8);
			*(send_ptr+2)=(uint8_t)((file[file[j].index].time));
			*(send_ptr+3)=len-8;
			strcpy(send_ptr+4,&file[file[j].index].name[1]);
			*(send_ptr+len-4)=(uint8_t)((stat.size)>>24);
			*(send_ptr+len-3)=(uint8_t)((stat.size)>>16);
			*(send_ptr+len-2)=(uint8_t)((stat.size)>>8);
			*(send_ptr+len-1)=(uint8_t)((stat.size));
			send_ptr+=len;
			lensum+=len;
		send_file_ptr++;
		j++;
		if(send_file_ptr==10){
			 i++;
			break;
		}
	#endif

	}
	if(i==num_file){i=0;j=0;}
	*(send_ptr-lensum-1)=send_file_ptr;
	return lensum;
}

/*
 * send_one_file_data - 发送单个文件完整信息（通过BLE传输）
 *
 * @file: 文件管理结构体数组指针
 * @file_index: 要发送的特定文件索引
 * @send_ptr: 发送缓冲区指针
 *
 * 在完整数据流中的位置：
 * 文件存储 -> 单个文件信息提取 -> BLE协议封装 -> 蓝牙传输 -> APP
 *
 * 功能说明：
 * 1. 根据文件索引在文件数组中查找对应记录
 * 2. 提取该文件的索引、时间戳、文件名信息
 * 3. 按BLE协议格式封装成数据包
 * 4. 通常用于APP请求查看特定文件详情时
 *
 * 协议格式：
 * [文件索引(1字节)][时间戳高字节(1字节)][时间戳低字节(1字节)][名称长度(1字节)][文件名称字符串]
 *
 * 返回值：
 * 成功 - 封装的数据总长度
 * 失败 - -1 (文件不存在或未找到)
 */
int send_one_file_data(my_file *file,uint8_t file_index,uint8_t *send_ptr)
{
	int len=0;
	int j=0;
	// 遍历文件数组查找目标文件
	for(j=0;j<CONFIG_FS_FATFS_NUM_FILES;j++)
	{
		if(file[j].have_data)
		{
			if(file_index==file[j].index)
			{goto sumlen;}
		}
	}
	return -1;  // 文件未找到
	sumlen:
	// 计算数据总长度：4字节头部 + 文件名字符串长度
	len=4+strlen(&file[j].name[1]);

	// 组装BLE协议数据包
	*send_ptr=file[j].index;               // 文件索引
	*(send_ptr+1)=((file[j].time))<<8;     // 时间戳高字节
	*(send_ptr+2)=((file[j].time));        // 时间戳低字节
	*(send_ptr+3)=len-4;                   // 文件名称长度
	strcpy(send_ptr+4,&file[j].name[1]);   // 文件名称字符串
	return len;  // 返回总数据长度
}
int check_my_file_null(my_file *file)
{
	int i;

	for(i=0;i<CONFIG_FS_FATFS_NUM_FILES;i++)
	{
		if(file[i].have_data==false)//没有数据
		{
			return i;
		}
	}
	return -1;
}
int open_file_send(uint8_t file_index){
	
	t_media_processor *processor = get_processor_struct();
	char file[25],file_out[50];
	u8_t ret = 0;
	if(processor->record_send_file_state==0&&processor->record_state==RECORD_IDLE){
		
		ret=send_one_file_data(processor->record_file_toil,file_index,(uint8_t*)file);
		if(ret<0) return 0;
		sprintf(file_out,"/SD:/record/%s",&file[4]);//目录存储文件
		ret = fs_open(&processor->fs_send_file, file_out, FS_O_READ);
		if (ret) {
			SYS_LOG_ERR("file open failed %s !!\n", file_out);
			return 0;
		}
	//printk("bsp:%d\r\n\r\n\r\n\r\n",init_param.capture_bit_rate);
		processor->record_send_file_state=1;
		printk("processor->record_send_file_state =1,resion 1\n");
		return 1;
	}
	else return 0 ;
}

int open_file_send_from_name(uint8_t *file_name,uint8_t file_name_len){
	t_media_processor *processor = get_processor_struct();
	u8_t ret = 0;
	struct fs_dirent stat;
	if(processor->record_send_file_state==0){
		memset(processor->fs_send_file_path_name,0,50);
		snprintf(processor->fs_send_file_path_name,file_name_len+13,"/SD:/record/%s",file_name);//目录存储文件
			ret = fs_close(&processor->fs_send_file);
			if (ret) {
				printk("wifi send file close failed\n");
			}
			ret = fs_open(&processor->fs_send_file, processor->fs_send_file_path_name, FS_O_READ);
			if (ret) {
				printk("ble send file open failed %s !!,%d\n", processor->fs_send_file_path_name,ret);
				return 0;
			}
			ret = fs_stat(processor->fs_send_file_path_name, &stat);
			if(ret){
				printk("ble send file stat failed %s !!%d\n", processor->fs_send_file_path_name,ret);
			}
			else{
				processor->fs_send_file_size=stat.size;
				printk("File %s size is %d bytes.\n", processor->fs_send_file_path_name, stat.size);
			}
			k_delayed_work_submit(&processor->delay_set_file_send, K_MSEC(100));
		return 1;
	}
	else return 0 ;
}

unsigned int get_record_time(unsigned int start_record_time)
{
	t_media_processor *processor = get_processor_struct();
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	uint32_t out=0;
	rtc_get_time(rtc, &processor->rtc_tm);
	print_rtc_time(&processor->rtc_tm);
	rtc_tm_to_time( &processor->rtc_tm,&processor->record_tm);
	processor->record_tm-=28800;
	printk("record_tm:%d\r\n",processor->record_tm);
	if(start_record_time==0){
		out=processor->record_tm;
	}
	else if(start_record_time==1){
		out=processor->record_tm - processor->start_record_time;
	}
	else if(start_record_time==2){
		out=(processor->record_tm - processor->start_record_time)*1000+processor->rtc_tm.tm_ms;
	}else if(start_record_time==3){
		out=((processor->record_vad_time)/(processor->user_mode==2?64000:32000));
	}
    return out;
}

uint8_t set_file_time(uint8_t *file_name){
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);

	struct rtc_time time={0};
	int ret=0;
	char file_out[50];
	FILINFO fno;  // 文件信息结构体
	FIL file;     // 文件对象
	// FATFS fs;     // 文件系统对象
	sprintf(file_out,"SD:/record%s",file_name);//目录存储文件
	ret = rtc_get_time(rtc, &time);
	time.tm_year += 1900;
	time.tm_mon += 1;
	if (ret) {
		SYS_LOG_ERR("get time error ret=%d\n", ret);
		return -1;
	}
	// ret = f_mount(&fs, "SD:", 1);
    // if (ret != FR_OK) {
    //     printf("mount err:%u\n", ret);
    //     return -1;
    // }
    ret = f_open(&file,file_out, FA_READ|FA_WRITE);
    if (ret != FR_OK) {
        printf("open err:%u\n", ret);
        return -1;
    }

    // 设置要修改的时间戳((year - 1980) << 9) | (month << 5) | day;
    fno.fdate = ((time.tm_year-1980)<<9)|(time.tm_mon<<5)|time.tm_mday;
    fno.ftime = (time.tm_hour<<11)|(time.tm_min<<5)|(time.tm_sec>>1);
	printk("fdate:%d,ftime:%d\r\n",fno.fdate,fno.ftime);
	ret=f_utime(file_out,&fno);
	f_close(&file);
	// f_mount(&fs, "SD:", 1);
	if(ret!=0){
		printk("set file time error ret=%d\n",ret);
		return -1;
	}
	return 0;
}

void get_free_space(void){
	#if (0)
	t_media_processor *processor = get_processor_struct();
	FRESULT res;
	DWORD free_clusters;
	FATFS *pfs;
	// 获取文件系统的空闲簇数量
	res = f_getfree("SD:", &free_clusters, &pfs); 

	if (res == FR_OK) {
		// 计算总簇数和每簇大小（这些信息通常可以从文件系统结构中获得）
		DWORD total_clusters = pfs->n_fatent - 2; // 总簇数减去两个保留簇
		DWORD sectors_per_cluster = pfs->csize; // 每簇的扇区数
		DWORD bytes_per_sector = 512; // 假设扇区大小为512字节，根据实际情况调整

		// 计算总空间、空闲空间和已用空间
		processor->fs_info.total_space = (total_clusters * sectors_per_cluster * bytes_per_sector)/ 1024;
		processor->fs_info.free_space = (free_clusters * sectors_per_cluster * bytes_per_sector)/ 1024;
		processor->fs_info.used_space = ((total_clusters - free_clusters) * sectors_per_cluster * bytes_per_sector)/ 1024;
		processor->fs_info.free_ratio = (processor->fs_info.free_space *100 )/ processor->fs_info.total_space ;
		processor->fs_info.used_ratio = (processor->fs_info.used_space *100 )/ processor->fs_info.total_space ;

		printf("Total space: %lu KB\n", processor->fs_info.total_space );
		printf("Free space: %lu KB\n", processor->fs_info.free_space );
		printf("Used space: %lu KB\n", processor->fs_info.used_space );
		printf("Free ratio: %d%%\n", processor->fs_info.free_ratio );
		printf("Used ratio: %d%%\n", processor->fs_info.used_ratio );
	} else {
		printf("Error in getting free space: %d\n", res);
	}
	#else 
		#if(0)

			t_media_processor *processor = get_processor_struct();
			struct fs_statvfs stat;
			int ret = fs_statvfs("/SD:", &stat);

			if (ret < 0) {
				printk("Failed to statvfs: %d\n", ret);
				return;
			}
			printk("FAT32 Disk Usage:\n");
			printk("f_bsize: %lu\n", stat.f_bsize);
			printk("f_frsize: %lu\n", stat.f_frsize);
			printk("f_blocks: %lu\n", stat.f_blocks);
			printk("f_bfree: %lu\n", stat.f_bfree);
			// 计算总空间、已用空间、剩余空间（单位：字节）
			processor->fs_info.total_space =(stat.f_blocks) * (stat.f_frsize/ 1024);  // 总空间
			processor->fs_info.free_space = (stat.f_bfree) * (stat.f_frsize/ 1024);    // 剩余空间
			processor->fs_info.used_space = (processor->fs_info.total_space - processor->fs_info.free_space);       // 已用空间
			processor->fs_info.free_ratio = (uint8_t)((processor->fs_info.free_space *100 )/ processor->fs_info.total_space );
			processor->fs_info.used_ratio = (uint8_t)((processor->fs_info.used_space *100 )/ processor->fs_info.total_space );
			printk("FAT32 Disk Usage:\n");
			printf("Total space: %lu KB\n", processor->fs_info.total_space );
			printf("Free space: %lu KB\n", processor->fs_info.free_space );
			printf("Used space: %lu KB\n", processor->fs_info.used_space );
			printf("Free ratio: %d%%\n", processor->fs_info.free_ratio );
			printf("Used ratio: %d%%\n", processor->fs_info.used_ratio );
		#else 
			t_media_processor *processor = get_processor_struct();
			struct fs_statvfs stat;
			int ret = fs_statvfs("/SD:", &stat);

			if (ret < 0) {
				printk("Failed to statvfs: %d\n", ret);
				return;
			}

			// 计算空间（单位 KB）
			uint64_t total_kb = ((uint64_t)stat.f_blocks * stat.f_frsize) / 1024;
			uint64_t free_kb  = ((uint64_t)stat.f_bfree * stat.f_frsize) / 1024;
			uint64_t used_kb  = total_kb - free_kb;

			processor->fs_info.total_space = (uint32_t)total_kb;
			processor->fs_info.free_space  = (uint32_t)free_kb;
			processor->fs_info.used_space  = (uint32_t)used_kb;

			processor->fs_info.free_ratio  = (uint8_t)((free_kb * 100) / total_kb);
			processor->fs_info.used_ratio  = (uint8_t)((used_kb * 100) / total_kb);
			printf("Total space: %lu KB\n", processor->fs_info.total_space );
			printf("Free space: %lu KB\n", processor->fs_info.free_space );
			printf("Used space: %lu KB\n", processor->fs_info.used_space );
			printf("Free ratio: %d%%\n", processor->fs_info.free_ratio );
			printf("Used ratio: %d%%\n", processor->fs_info.used_ratio );
		#endif


	#endif
}

int delete_path(void) {
    struct fs_dirent dirent;
    struct fs_dir_t dir={0};
	t_media_processor *processor = get_processor_struct();
    int ret=0;
	char file[512];
    ret = fs_opendir(&dir, processor->record_path);
    if (ret < 0) {
        printk("Failed to open directory: %d\n", ret);
        return ret ;
    }

    while ((fs_readdir(&dir,&dirent))== 0) {
		if (dirent.name[0] == '\0') {//文件结束
			break;
		}
        printk("File: %s\n", dirent.name);
		sprintf(file,"%s/%s",processor->record_path,dirent.name);//目录存储文件
		ret = fs_unlink(file);
		if (ret < 0) {
			printk("Failed to delete file: %d\n", ret);
		} else {
			printk("File deleted successfully.\n");
		}
    }
    fs_closedir(&dir);
	// fs_unlink(processor->record_path);
	return ret;
}
static char file[124+12];
void check_record_file_(void) {

	int j=0;
	struct fs_dirent stat;
    int err = -1;
	t_media_processor *processor = get_processor_struct();
	for(j=0;j<CONFIG_FS_FATFS_NUM_FILES;j++)
	{
		if(processor->record_file_toil[j].have_data)
		{
			sprintf(file,"/SD:/record%s",processor->record_file_toil[j].name);//目录存储文件
			err=fs_stat(file, &stat);
			printk("check %s:%d\n", file, err);
			if (err==-2) {//文件不存在
				processor->record_file_toil[j].have_data=false;
				processor->num_file--;
			}
		}
	}
}

int delete_record_file_txt(void) {
	char file[124+13];
	sprintf(file,"/SD:/record_file.txt");//目录存储文件
    struct fs_dirent stat;
    int err = fs_stat(file, &stat);
    if (err) {
        // 文件不存在或其他错误
        printk("Error getting file stats for %s: %d\n", file, err);
        return err;
    }

    if (stat.size == 0) {
        // 文件大小为空，删除
        err = fs_unlink(file);
        if (err) {
            printk("Error deleting file %s: %d\n", file, err);
        } else {
            printk("File %s is empty and has been deleted.\n", file);
        }
		err = -1;
    } else {
        printk("File %s is not empty, size is %d bytes.\n", file, stat.size);

    }
	return err;
}

uint8_t nvram_config_setmoren(void){
	int ret=-1;
	t_media_processor *processor = get_processor_struct();
	processor->usb_safe_state=0;
	ret=nvram_config_set("usb_safe_state",&processor->usb_safe_state,1);
	if(ret<0){
		printk("set usb_safe false !\r\n");
		return 1;
	}
	processor->dev_ota_state_falg=0;
	ret=nvram_config_set("dev_ota_state_falg",&processor->dev_ota_state_falg,1);
	if(ret<0){
		printk("set dev_ota_state_falg false !\r\n");
		return 1;
	}
	processor->record_gain[0]=2;//7db
	processor->record_gain[1]=4;//24db
	ret=nvram_config_set("record_gain",&processor->record_gain,2);
	if(ret<0){
		printk("set record_gain false !\r\n");
		return 1;
	}
	return 0;
}
void fs_part_202(void){
	t_media_processor *processor = get_processor_struct();
	// printk("fs_part_202:%d\r\n",processor->record_vad_time);
	if(((processor->record_vad_time)/(processor->user_mode==2?64000:32000))>=(processor->max_record_time)){
		processor->ver_sign_vad_write=1;
		processor->record_sign_tpye=0;
		k_sem_give(&processor->user_sem[RECORD_SIGN_FILE_SEM]);
		event_type_code_save('U','G');//文件分片
		processor->fs_port_falg=1;
		fs_part_write();
		processor->pro_record_time=(processor->record_vad_time)/(processor->user_mode==2?64000:32000);
		fs_part_stop_to_app(1);
		fs_part_stop_to_app(2);
		// app_cmd[0]=0x02;app_cmd[1]=0x00;
		// send_data_to_app(app_cmd,2);
	}
}
static uint8_t send_data[50];
void fs_part_stop_to_app(uint8_t type){
	t_media_processor *processor = get_processor_struct();
	io_stream_t enc_out_stream=NULL;
	uint8_t file[255];
	int ret=-1;
	if(type==1){
		if(processor->record_sign_stream){
			printk("stop record sign\n");
			close_stream(processor->record_sign_stream);
			processor->record_sign_stream = NULL;
		}
		if (processor->enc_out_stream){
		#ifdef CONFIG_USER_AES_256_GCM
			ret =encrypt_end(&aes256gcm);
			if(ret!=0){
				printk("encrypt end err %d\n", ret);
			}
		#endif
			printk("stop enc out len %d\n", stream_get_length(processor->enc_out_stream));
			close_stream(processor->enc_out_stream);
			processor->enc_out_stream = NULL;
		}
		ret=check_and_delete_file(record_file);
		if(ret==0){
			ret=check_my_file_null(processor->record_file_toil);
			if(ret<0){
				printk("file number is full\r\n");
				send_data[0]=2;
				send_data[1]=RECORD_IDLE;
				send_data[2]=2;
				sus_notify(send_data,3);
			}
			else{
				processor->record_file_toil[ret].index=ret;
				processor->record_file_toil[ret].time=processor->pro_record_time;
				strcpy(processor->record_file_toil[ret].name, record_file);
				processor->record_file_toil[ret].have_data=true;
				processor->num_file++;
				printk("up ret:%d,index:%d,name:%s,time:%dms,num:%d\r\n",ret,
					processor->record_file_toil[ret].index,
					processor->record_file_toil[ret].name,
					processor->record_file_toil[ret].time,
					processor->num_file);
				send_data[0]=2;
				send_data[1]=RECORD_IDLE;
				if(processor->fs_port_falg==1){
					send_data[2]=3;
				}else if(processor->fs_port_falg==0){
					send_data[2]=1;
				}
#if(1)
				if(processor->record_mode_falg!=0x10){
					send_data[3]=(uint8_t)((processor->pro_record_time)>>8);
					send_data[4]=(uint8_t)((processor->pro_record_time));
					strncpy(&send_data[5],&processor->record_file_toil[ret].name[1],strlen(&processor->record_file_toil[ret].name[1]));
					sus_notify(send_data,strlen(&processor->record_file_toil[ret].name[1])+5);
				}
				else{
					sus_notify(send_data,3);
				}

#else
				send_data[3]=processor->record_file_toil[ret].index;
				strncpy(&send_data[4],&processor->record_file_toil[ret].name[1],strlen(&processor->record_file_toil[ret].name[1]));
				sus_notify(send_data,strlen(&processor->record_file_toil[ret].name[1])+4);
#endif
				ret=set_file_time(processor->record_file_toil[ret].name);
				if(ret!=0){
					printk("set file time fail:%d\r\n",ret);
				}
				processor->pro_record_time=0;
			}
		}
		else if(ret==-1){
			send_data[0]=2;
			send_data[1]=RECORD_IDLE;
			send_data[2]=2;
			event_type_code_save('E','1');
			sus_notify(send_data,3);
		}else if(ret==-2){
			if(processor->record_mode_falg!=0x10){
				send_data[0]=2;
				send_data[1]=RECORD_IDLE;
				send_data[2]=2;
				event_type_code_save(0xA0,0x47);
				sus_notify(send_data,3);
			}else{
				send_data[0]=2;
				send_data[1]=RECORD_IDLE;
				send_data[2]=1;
				event_type_code_save(0xA0,0x48);
				sus_notify(send_data,3);
			}
		}
	}
	else if(type==2){
		if(processor->fs_port_falg==1){
			//通知应用app再次录音
			if(check_rtc_time_file()<0){
				printk("file create fail \n");
				return;
			}
			sprintf(file,"%s%s",processor->record_path,record_file);
			enc_out_stream = open_file_stream(file, MODE_IN_OUT);

			processor->record_sign_stream=open_file_stream(processor->record_sign_file, MODE_IN_OUT);
			printk("create file stream\n");
			if (!enc_out_stream) {
				printk("stream open failed (%s)\n", record_file);
			}else {
				processor->enc_out_stream=enc_out_stream;
				event_type_code_save('U','H');//文件分片创建文件
			}
			processor->record_vad_time=0;
			processor->vad_sign_val=0;
			processor->fs_port_falg=0;
			send_data[0]=1;
			send_data[1]=1;
			send_data[2]=processor->record_state;
			memcpy(&send_data[3],&record_file[1],strlen(record_file)-1);
			sus_notify(send_data,3+strlen(record_file)-1);
		}
	}
}

void factory_init(void){
	t_media_processor *processor = get_processor_struct();

	if(processor->factory_mode=='1'){//工厂模式默认打开wifi
		printk(	"wifi_power_on\r\n");
		// factory_set();
		factory_set2();
		k_delayed_work_submit(&processor->user_dwork[FACTORY_SET], K_SECONDS(2));
	}
	else{
		if(processor->usb_safe_state==1){
			printk("Udisk open\r\n");
			memset(app_cmd1,0,sizeof(app_cmd1));
			app_cmd1[0]=0xe4;app_cmd1[1]=0x01;
			send_data_to_app(app_cmd1,2);
		}
		if(processor->MCU_202_Ver_state==1||processor->TL8711_Ver_state==1){
			ver_send();
		}
	}
}

void factory_set(void){
	// processor->report_ble_test=1;
	ota_state_send(1);
	// factory_set2();
}
void factory_set2(void){
	// send_data[0]=0xf3;send_data[1]=0x01;
	// send_data_to_app(send_data,2);
	t_media_processor *processor = get_processor_struct();
	sys_wake_lock(FULL_WAKE_LOCK);
	if(processor->wifi_power_state==0){
		sys_wake_lock(FULL_WAKE_LOCK);
		WIFI_POWER_ON;
		processor->wifi_power_state=1;
		processor->wifi_wifo_state = wifi_transfer_func_start(20,processor->factory_mode);
		if(processor->wifi_wifo_state==0){
			printk("wifi_powe start\n");
			printk("wifi on\n");
		}
		else{
		// 	processor->wifi_power_state=0;
		// 	sys_wake_unlock(FULL_WAKE_LOCK);
		// 	WIFI_POWER_OFF;
		// 	wifi_func_stop();
			printk("wifi_powe fail:%d\n",processor->wifi_wifo_state);
		}
	}
	else if(processor->wifi_power_state==1){
		if(processor->TL8711_Ver_state==3){
			processor->TL8711_Ver_state=0;
		}
	}
}

void set_record_send_file_state(int val)
{
    t_media_processor *processor = get_processor_struct();
    processor->record_send_file_state = val;
}
int wifi_delete_file_from_filename(uint8_t *name, uint8_t len)
{
    t_media_processor *processor = get_processor_struct();
    return delete_file_from_name(processor->record_file_toil,name,len);
}
uint8_t* get_id_and_sn(void)
{
    t_media_processor *processor = get_processor_struct();
    return &processor->manufacturer_data[8];
}
void fs_destroy_stream(io_stream_t handle){
	if(handle){
		if(handle->state==0){//处于空闲
			return ;
		}else{
			stream_close(handle);
			stream_destroy(handle);
		}
	}
}
void WIFI_RF_OFF(void) {
	t_media_processor *processor = get_processor_struct();
	if(processor->hw_dev=='0'){
		// do {SET_GPIO_HIGH(dev_rf_sw);} while (0);
		processor->wifi_rf_state=0;
	}else if(processor->hw_dev=='1'){

	}
}
void WIFI_RF_ON(void) {
	t_media_processor *processor = get_processor_struct();
	if(processor->hw_dev=='0'){
		// do {SET_GPIO_LOW(dev_rf_sw);} while (0);
		// processor->wifi_rf_state=1;
	}else if(processor->hw_dev=='1'){

	}
}
void user_rtc_set_alam(bool enable){
	t_media_processor *processor = get_processor_struct();
	const struct device *rtc = device_get_binding(CONFIG_RTC_0_NAME);
	struct rtc_alarm_status sts;

	printk("rtc-enable%d:%x,%x\n",enable,sys_read32(0x4000C024),sys_read32(0x4000C000));
	rtc_get_time(rtc, &processor->rtc_power_off_config.alarm_time);
	print_rtc_time(&processor->rtc_power_off_config.alarm_time);

	if(enable){
		processor->rtc_power_off_config.alarm_time.tm_sec+=20;
		user_rtc_acts_set_alarm(rtc,&processor->rtc_power_off_config,enable);
	}
	else{
		user_rtc_acts_set_alarm(rtc,NULL,enable);
	}
	rtc_get_alarm(rtc, &sts);
	printk("sts:%d\n",sts.is_on);
	print_rtc_time(&sts.alarm_time);

	printk("rtc-enable%d:%x,%x\n",enable,sys_read32(0x4000C024),sys_read32(0x4000C000));

}

static version my_vers={
	// .hard={
	// 	.board_vers="0.0.001231.0.0",
	// },
	.soft={
		.mcu_vers="1.0.0",
		.wifi_vers="1.0.0",
		.fw_vers=SOFT_VERSION,
	},
};

version *get_version(void){
	return &my_vers;
}

void get_send_version(char *send){
	version *vers=get_version();
	// strcpy(vers->hard.board_vers,hw_version_get());
	// strcpy(vers->soft.fw_vers,sys_version_get());
	sprintf(send,"%s,%s,%s",
		vers->soft.mcu_vers,
		vers->soft.wifi_vers,
		vers->soft.fw_vers
	);

	printk("version:%s\r\n",send);
}

