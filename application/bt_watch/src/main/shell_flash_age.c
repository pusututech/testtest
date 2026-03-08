/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <shell/shell.h>
#include <init.h>
#include <storage/disk_access.h>
#include <fs/fs.h>
#include <inttypes.h>
#include <limits.h>
#include <kernel.h>
#include <sys/printk.h>
#include <logging/log.h>
#include <ff.h>
#include <diskio.h>

LOG_MODULE_REGISTER(age_flash_shell, LOG_LEVEL_INF);

#define PRINT_RATIO             200
#define ASCII_DISP_CHAR_NUM     95
#define SECTOR_SIZE             512
#define MAX_RW_BUF              (128 * SECTOR_SIZE)
#define FATFS_AGE_SIZE_DEFAULT  (50 * 1024 * 1024)
#define FLASH_DEV_STRS          "sd","spinor","spinand",
#define DISK_PDRV_STRS		    "SD","NOR","NAND",
#define FATFS_MOUNT_STRS        "/SD:","/NOR:","/NAND:",
#define FATFS_FILE_STRS         "/SD:/ageTTTxx.txt","/NOR:/ageTTxx.txt","/NAND:/ageTxx.txt",

//static const char* const dev_str[]   = {FLASH_DEV_STRS};
static const char* const pdrv_str[]  = {DISK_PDRV_STRS};
static const char* const mount_str[] = {FATFS_MOUNT_STRS};
static const char* const file_str[]  = {FATFS_FILE_STRS};

static u8_t age_wbuf[MAX_RW_BUF] = {0};
static u8_t age_rbuf[MAX_RW_BUF] = {0};

static FATFS fat_fs = {0};

/* mounting info */
static struct fs_mount_t mp = {
	.type = FS_FATFS,
	.fs_data = &fat_fs,
};

static unsigned int srand_seed = 1;

static void shell_srand(unsigned int s)
{
	srand_seed = s;
}

static int shell_rand(void)
{
	#define OUTPUT_BITS (0x7fffffffU)
	#define MULTIPLIER (1103515245U)
	#define INCREMENT (12345U)

	srand_seed = (MULTIPLIER * srand_seed + INCREMENT) & OUTPUT_BITS;

	return srand_seed;
}

static void rand_get(uint8_t *output, uint32_t len)
{
	uint32_t use_len;
    int rnd;

    while (len > 0)
    {
        use_len = len;
        if (use_len > sizeof(int))
            use_len = sizeof(int);

        rnd = shell_rand();
        memcpy(output, &rnd, use_len);
        output += use_len;
        len -= use_len;
    }
}

static int disk_get_info(const char *disk_pdrv, uint32_t *sector_count, uint32_t *sector_size)
{
	u64_t memory_size_mb;

	if (disk_access_ioctl(disk_pdrv, DISK_IOCTL_GET_SECTOR_COUNT, sector_count)) {
		printk("Unable to get sector count\n");
		return -1;
	}
	printk("Sector count %u\n", *sector_count);

	if (disk_access_ioctl(disk_pdrv, DISK_IOCTL_GET_SECTOR_SIZE, sector_size)) {
		printk("Unable to get sector size\n");
		return -1;
	}
	printk("Sector size %u\n", *sector_size);

	memory_size_mb = (u64_t)(*sector_count) * (*sector_size);
	printk("Memory Size(MB) %u\n", (u32_t)(memory_size_mb>>20));

	return 0;
}

static int disk_init(const char *disk_pdrv, uint32_t *sector_count, uint32_t *sector_size)
{
	if (disk_pdrv == NULL) {
		printk("Disk_pdrv is NULL\n");
		return -ENOEXEC;
	}

	if (disk_access_init(disk_pdrv) != 0) {
		printk("%s storage init ERROR!\n", disk_pdrv);
		return -1;
	}

	if (disk_get_info(disk_pdrv, sector_count, sector_size) != 0) {
		printk("%s get info failed\n", disk_pdrv);
		return -1;
	}

	return 0;
}

static int disk_compare_rw(const char *disk_pdrv,
                           uint8_t *wbuf,
                           uint8_t *rbuf,
                           uint32_t start_sector,
                           uint32_t num_sector)
{
	int ret;

	ret = disk_access_write(disk_pdrv, wbuf, start_sector, num_sector);
	if (ret < 0) {
		printk("disk write error, start_sector=0x%08x\n", start_sector);
		return -1;
	}

	ret = disk_access_read(disk_pdrv, rbuf, start_sector, num_sector);
	if (ret < 0) {
		printk("disk read error, start_sector=0x%08x\n", start_sector);
		return -1;
	}

	if(memcmp(wbuf, rbuf, num_sector)){
		printk("disk write and read not the same, start_sector=0x%08x\n", start_sector);
		return -1;
	}

	return 0;
}

static int fatfs_compare_rw(struct fs_file_t *file,
                            uint8_t *wbuf,
                            uint8_t *rbuf,
                            uint32_t start,
                            uint32_t size)
{
	int ret;

	ret = fs_seek(file, start, FS_SEEK_SET);
	if (ret < 0) {
		printk("disk seek error, start_addr=0x%08x\n", start);
		return -1;
	}

	ret = fs_write(file, wbuf, size);
	if (ret < 0) {
		printk("disk write error, start_addr=0x%08x\n", start);
		return -1;
	}

	ret = fs_seek(file, start, FS_SEEK_SET);
	if (ret < 0) {
		printk("disk seek error, start_addr=0x%08x\n", start);
		return -1;
	}

	ret = fs_read(file, rbuf, size);
	if (ret < 0) {
		printk("disk read error, start_addr=0x%08x\n", start);
		return -1;
	}

	if(memcmp(wbuf, rbuf, size)){
		printk("write and read are not the same, start_addr=0x%08x\n", start);
		return -1;
	}

	return 0;
}

static int age_disk_test(const char *disk_pdrv,
                         uint8_t *wbuf,
                         uint8_t *rbuf,
                         uint32_t age_start_sector,
                         uint32_t age_num_sector)
{
	uint32_t log_count;
	uint32_t log_start;
	uint32_t log_sectors;
	uint32_t start;
	uint32_t sectors;
	int ret;

	log_start = age_start_sector;
	log_count = 0;
	log_start = 0;
	log_sectors = 0;

	for (start = age_start_sector; start < age_num_sector; start += sectors) {
		/* random numbers of sector */
		shell_srand(k_cycle_get_32());
		sectors = shell_rand() % (MAX_RW_BUF / SECTOR_SIZE) + 1;
		/* check randow sectors valid */
		if ((start + sectors) > (age_start_sector + age_num_sector)) {
			sectors = age_start_sector + age_num_sector - start;
		}
		rand_get(wbuf, sectors * SECTOR_SIZE);
		memset(rbuf, 0x00, sectors * SECTOR_SIZE);
		/* write and read disk, then compare */
		ret = disk_compare_rw(disk_pdrv, wbuf, rbuf, start, sectors);
		if (ret < 0) {
			printk("age disk test fail\n");
			return -1;
		}
		log_sectors += sectors;
		if (!(++log_count % PRINT_RATIO)) {
			printk("age disk, finish start=0x%08x, num_sector=0x%08x\n", log_start, log_sectors);
			log_start += log_sectors;
			log_sectors = 0;
		}
	}

	return 0;
}

static int age_fatfs_test(struct fs_file_t *file,
                          const char *file_str,
                          uint8_t *wbuf,
                          uint8_t *rbuf,
                          uint32_t age_size)
{
	uint32_t log_count;
	uint32_t log_start;
	uint32_t log_rw_size;
	uint32_t start;
	uint32_t rw_size;
	int ret;

	log_start = 0;
	log_count = 0;
	log_start = 0;
	log_rw_size = 0;

	ret = fs_open(file, file_str, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
	if (ret < 0) {
		printk("open %s fail\n", file_str);
	}

	for (start = 0; start < age_size; start += rw_size) {
		/* random rw_size for write and read */
		srand(k_cycle_get_32());
		rw_size = shell_rand() % MAX_RW_BUF + 1;
		/* check random rw_size valid */
		if ((start + rw_size) > age_size) {
			rw_size = age_size - start;
		}
		rand_get(wbuf, rw_size);
		memset(rbuf, 0x00, rw_size);
		ret = fatfs_compare_rw(file, wbuf, rbuf, start, rw_size);
        if (ret < 0) {
			printk("age fatfs test fail\n");
		}
		log_rw_size += rw_size;
		if (!(++log_count % PRINT_RATIO)) {
			printk("age %s, finish start=0x%08x, size=0x%08x\n", file_str, log_start, log_rw_size);
			log_start += log_rw_size;
			log_rw_size = 0;
		}
	}

	ret = fs_close(file);
	if (ret < 0) {
		printk("close %s fail\n", file_str);
		return -1;
	}

	return 0;
}

static int cmd_age_disk(const struct shell *shell, size_t argc, char **argv)
{
	const char *disk_pdrv  = NULL;
	uint32_t partition_sector_count = 0; /* total sector numbers in medium */
	uint32_t partition_sector_size  = 0; /* one sector has Nbytes in medium */
	uint32_t age_start_sector = 0; /* the start sector for age test */
	uint32_t age_num_sector   = 0; /* the sector numbers for age test */
	uint32_t age_repeat_cnt   = 0; /* repeat Ncounts for age test */
	bool age_always_flag = false; /* flag of keeping aging all the time */
	uint32_t arg_strtol[4];
	uint32_t age_cnt = 0;
	int ret = 0;

	if (strcmp(argv[0], "SD") == 0) {
		disk_pdrv = pdrv_str[0];
	} else if (strcmp(argv[0], "NOR") == 0) {
		disk_pdrv = pdrv_str[1];
	} else if (strcmp(argv[0], "NAND") == 0) {
		disk_pdrv = pdrv_str[2];
	} else {
		shell_error(shell, "Unsupported medium for age disk test");
		return -ENOEXEC;
	}

	arg_strtol[1] = strtol(argv[1], NULL, 0);
	arg_strtol[2] = strtol(argv[2], NULL, 0);
	arg_strtol[3] = strtol(argv[3], NULL, 0);

	ret = disk_init(disk_pdrv, &partition_sector_count, &partition_sector_size);
	if (ret < 0) {
		shell_error(shell, "%s disk init failed", disk_pdrv);
		return -1;
	}

	switch (argc) {
	case 1:
		age_start_sector = 0;
		age_num_sector   = partition_sector_count;
		age_repeat_cnt   = 0;
		break;
	case 2:
		if (arg_strtol[1] < partition_sector_count) {
			age_start_sector = arg_strtol[1];
		} else {
			shell_error(shell, "the [<start sector>] is out of range of the partition");
			return -1;
		}
		age_num_sector   = partition_sector_count - age_start_sector;
		age_repeat_cnt   = 0;
		break;
	case 3:
		if (arg_strtol[1] < partition_sector_count) {
			age_start_sector = arg_strtol[1];
		} else {
			shell_error(shell, "the [<start sector>] is out of range of the partition");
			return -1;
		}
		if ((arg_strtol[2] + age_start_sector) <= partition_sector_count) {
			age_num_sector = arg_strtol[2];
		} else {
			shell_error(shell, "the [<sector num>] is out of range of the partition");
			return -1;
		}
		age_repeat_cnt = 0;
		break;
	case 4:
		if (arg_strtol[1] < partition_sector_count) {
			age_start_sector = arg_strtol[1];
		} else {
			shell_error(shell, "the [<start sector>] is out of range of the partition");
			return -1;
		}
		if ((arg_strtol[2] + age_start_sector) <= partition_sector_count) {
			age_num_sector = arg_strtol[2];
		} else {
			shell_error(shell, "the [<sector num>] is out of range of the partition");
			return -1;
		}
		if (arg_strtol[3] >= 0) {
			age_repeat_cnt = arg_strtol[3];
		} else {
			shell_error(shell, "the [<repeat count>] is not valid");
			return -1;
		}
		break;
	default:
		shell_error(shell, "input param error");
		return -1;
	}

	if (age_repeat_cnt == 0) {
		age_always_flag = true;
	}

	shell_print(shell, "executing age disk test...");

	do {
		shell_print(shell, "disk: %s, start: 0x%08x, sectors: 0x%08x, seqNo:%d",
		 disk_pdrv, age_start_sector, age_num_sector, age_cnt++);
		ret = age_disk_test(disk_pdrv, age_wbuf, age_rbuf, age_start_sector, age_num_sector);
		if (ret < 0) {
			shell_error(shell, "error! quit disk age test");
			return -1;
		}
	} while (age_always_flag || (--age_repeat_cnt > 0));

	shell_print(shell, "execute age disk %s, start 0x%08x, sectors 0x%08x, repeat %d times, result: ok",
						argv[0], arg_strtol[1], arg_strtol[2], arg_strtol[3]);

	return 0;
}

static int cmd_age_fatfs(const struct shell *shell, size_t argc, char **argv)
{
	const char *disk_pdrv  = NULL;
	const char *disk_mount  = NULL;
	uint32_t partition_sector_count = 0; /* total sector numbers in medium */
	uint32_t partition_sector_size  = 0; /* one sector has Nbytes in medium */
	uint32_t age_size       = 0;  /* the size for age test */
	uint32_t age_repeat_cnt = 0;  /* repeat Ncounts for age test */
	bool age_always_flag = false; /* flag of keeping aging all the time */
	uint16_t filename_no = 0;     /* used for producing different file */
	struct fs_file_t fs_file = {0};
	struct fs_file_t *file = &fs_file;
	char file_name[18];
	uint32_t arg_strtol[3];
	uint32_t age_cnt = 0;
	int ret = 0;

	if (strcmp(argv[0], "SD") == 0) {
		disk_pdrv  = pdrv_str[0];
		disk_mount = mount_str[0];
		memcpy(file_name, file_str[0], 18);
	} else if (strcmp(argv[0], "NOR") == 0) {
		disk_pdrv  = pdrv_str[1];
		disk_mount = mount_str[1];
		memcpy(file_name, file_str[1], 18);
	} else if (strcmp(argv[0], "NAND") == 0) {
		disk_pdrv  = pdrv_str[2];
		disk_mount = mount_str[2];
		memcpy(file_name, file_str[2], 18);
	} else {
		shell_error(shell, "Unsupported medium for age fatfs test");
		return -ENOEXEC;
	}

	arg_strtol[1] = strtol(argv[1], NULL, 0);
	arg_strtol[2] = strtol(argv[2], NULL, 0);

	mp.mnt_point = disk_mount;
	if (fs_mount(&mp) < 0) {
		shell_error(shell, "mount %s failed", disk_mount);
		fs_unmount(&mp);
		return -1;
	}

	if (disk_get_info(disk_pdrv, &partition_sector_count, &partition_sector_size) < 0) {
		shell_error(shell, "cannot access disk %s, quit!", disk_pdrv);
		return -1;
	}

	switch (argc) {
	case 1:
		age_size         = FATFS_AGE_SIZE_DEFAULT;
		age_repeat_cnt   = 0;
		break;
	case 2:
		if (arg_strtol[1] < (partition_sector_count - 2) * SECTOR_SIZE) {
			age_size = arg_strtol[1];
		} else {
			shell_error(shell, "the [<file size>] is out of range of the partition");
			return -1;
		}
		age_repeat_cnt   = 0;
		break;
	case 3:
		if (arg_strtol[1] < (partition_sector_count - 2) * SECTOR_SIZE) {
			age_size = arg_strtol[1];
		} else {
			shell_error(shell, "the [<file size>] is out of range of the partition");
			return -1;
		}
		if (arg_strtol[2] >= 0) {
			age_repeat_cnt = arg_strtol[2];
		} else {
			shell_error(shell, "the [<repeat count>] is not valid");
			return -1;
		}
		break;
	default:
		shell_error(shell, "input param error");
		return -1;
	}

	if (age_repeat_cnt == 0) {
		age_always_flag = true;
	}

	shell_print(shell, "executing age fatfs test...");

	do {
		/* produce a new filename according to filename_no */
		file_name[11] = (uint8_t)(filename_no % 100 / 10  + '0');
		file_name[12] = (uint8_t)(filename_no % 100 % 10  + '0');
		filename_no++;
		shell_print(shell, "filename: %s, size: 0x%08x, seqNo:%d", file_name, age_size, age_cnt++);
		/* setup the file and run age test */
		ret = age_fatfs_test(file, file_name, age_wbuf, age_rbuf, age_size);
		if (ret < 0) {
			shell_error(shell, "error! quit fatfs age test");
			fs_unmount(&mp);
			return -1;
		}
		/* delete the file for avoid the whole disk full */
		ret = fs_unlink(file_name);
		if (ret < 0) {
			shell_error(shell, "delete %s fail! quit fatfs age test", file_name);
			fs_unmount(&mp);
			return -1;
		}
	} while (age_always_flag || (--age_repeat_cnt > 0));

	fs_unmount(&mp);

	shell_print(shell, "execute age fatfs %s 0x%08x size, repeat %d times, result: ok",
						argv[0], arg_strtol[1], arg_strtol[2]);

	return ret;
}

static int cmd_age_flash(const struct shell *shell, size_t argc, char **argv)
{
	return 0;
}

/* medium type: sdnand/spinand/spinor */
SHELL_STATIC_SUBCMD_SET_CREATE(sub_disk_interface,
	SHELL_CMD_ARG(SD,   NULL, "age test, syntax:- age disk SD [<start sector>] [<sector num>] [<repeat count>]", cmd_age_disk, 1, 3),
	SHELL_CMD_ARG(NOR,  NULL, "age test, syntax:- age disk NOR [<start sector>] [<sector num>] [<repeat count>]", cmd_age_disk, 1, 3),
	SHELL_CMD_ARG(NAND, NULL, "age test, syntax:- age disk NAND [<start sector>] [<sector num>] [<repeat count>]", cmd_age_disk, 1, 3),
	SHELL_SUBCMD_SET_END
);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_fatfs_interface,
	SHELL_CMD_ARG(SD,   NULL, "age test, syntax:- age fatfs SD [<file size>] [<repeat count>]", cmd_age_fatfs, 1, 2),
	SHELL_CMD_ARG(NOR,  NULL, "age test, syntax:- age fatfs NOR [<file size>] [<repeat count>]", cmd_age_fatfs, 1, 2),
	SHELL_CMD_ARG(NAND, NULL, "age test, syntax:- age fatfs NAND [<file size>] [<repeat count>]", cmd_age_fatfs, 1, 2),
	SHELL_SUBCMD_SET_END
);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_flash_interface,
	SHELL_CMD_ARG(NOR,  NULL, "age test, syntax:- age flash NOR [<start addr>] [<size>] [<repeat count>]", cmd_age_flash, 1, 3),
	SHELL_CMD_ARG(NAND, NULL, "age test, syntax:- age flash NAND [<start addr>] [<size>] [<repeat count>]", cmd_age_flash, 1, 3),
	SHELL_SUBCMD_SET_END
);

/* access type: disk/fatfs/flash */
SHELL_STATIC_SUBCMD_SET_CREATE(sub_flash,
	SHELL_CMD(disk, &sub_disk_interface,   "[disk]", NULL),
	SHELL_CMD(fatfs, &sub_fatfs_interface, "[fatfs]", NULL),
	SHELL_CMD(flash, &sub_flash_interface, "[flash]", NULL),
	SHELL_SUBCMD_SET_END
);

/* test type: age */
SHELL_CMD_REGISTER(age,  &sub_flash, "Age test commands",  NULL);
