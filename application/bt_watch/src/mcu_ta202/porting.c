
#include "porting.h"
#include "noise_cancel.h"
#include "userapp.h"
#include <stream.h>
// #include "types.h"
#include "os_common_api.h"
#include <drivers/console/uart_pipe.h>
#include <sys/ring_buffer.h>
static int fd = -1;
extern struct ring_buf ringbuf_OTA;
#ifdef WINDOWS
static HANDLE openserial(const char *dev) {
	return CreateFile(dev, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
}
#endif





static int Read(void *buf, int size)
{
#ifdef WINDOWS
    DWORD read = 0;
    ReadFile((void *)fd, buf, size, &read, NULL);
    return read;
#endif
#ifdef LINUX
    return read(fd, buf, size);
#endif
	int ret=0;
	ret = ring_buf_get(&ringbuf_OTA,(uint8_t *)buf, size);
	if(ret>0){
		return 1;
	}
	else return 0;
}

static int Write(const void *buf, int size)
{
#ifdef WINDOWS
    DWORD write = 0;
    WriteFile((void *)fd, buf, size, &write, NULL);
	return write;
#endif
#ifdef LINUX
    return write(fd, buf, size);
#endif
return uart_pipe_send(buf, size);
// return 0;
}

int read_flash(const unsigned char *filename, char* buffer, int len)
{
	t_media_processor *processor = get_processor_struct();
	int ret;
	ret = fs_open(&processor->fs_ta202_ota, filename, FS_O_READ);
	if (ret) {
		printk("read flash ret:%d\n",ret);
		return ret;
	}
	fs_read(&processor->fs_ta202_ota, buffer, len);
	fs_close(&processor->fs_ta202_ota);
	return ret;
}

void reboot_chip(void)
{
    printf("please reboot chip\n");
}

int uart_read_nonblock(uint8_t *ch, int timeout_ms)
{
    uint64_t start_time, current_time;

    start_time = os_uptime_get();
    current_time = start_time;
    while (current_time < start_time + timeout_ms) {
        if (uart_read(ch, 1) == 1){
            printf("ch = %c\n", *ch);
            return 1;
        }
        else
            current_time = get_time_ms();
		os_sleep(1);
    }
    return -1;
}

int uart_try_read(uint8_t *buf, int size)
{
#ifdef WINDOWS
	void *filehandle = (void *)fd;
	DWORD read = 0;
	COMMTIMEOUTS cmt;
	// 读操作立即返回
	cmt.ReadIntervalTimeout         = MAXDWORD;
	cmt.ReadTotalTimeoutMultiplier  = 0;
	cmt.ReadTotalTimeoutConstant    = 0;
	cmt.WriteTotalTimeoutMultiplier = 500;
	cmt.WriteTotalTimeoutConstant   = 2000;

	if(!SetCommTimeouts(filehandle, &cmt)) {
		return -1;
	}
	ReadFile(filehandle, buf, size, &read, NULL);
	return read;
#endif
#ifdef LINUX
    struct termios opt;

	if (tcgetattr(fd, &opt) == -1) {
        return false;
	}

	opt.c_cc[VTIME] = 0;
	opt.c_cc[VMIN]  = 0;
	if (tcsetattr(fd, TCSANOW, &opt) != 0) {
	return false;
	}
	return read(fd, buf, size);
#endif
	return Read(buf, size);
}


int uart_read(uint8_t *buf, int len)
{
    return Read(buf, len);
}

int uart_write(const uint8_t *buf, int len)
{
	// printk("uart_write:  %d\n", len);
	// extern  void show_reg(u8_t *data, u16_t length);
	// show_reg((u8_t *)buf, len);
	// printk("\n");
    return Write(buf, len);
}

int uart_init(char *com)
{
#ifdef WINDOWS
    void *filehandle;
    char devname[32];
	if (com != NULL) {
		int PortNum = -1;
		if(sscanf(com,"COM%d",&PortNum) == 0){
			printf("error: open serial com name is %s\n", com);
			return false;
		}
		if(PortNum < 10){
			sprintf(devname, "%s", com);
		}else{
			sprintf(devname, "\\\\.\\%s", com);
			strcpy(serial_name, devname);
		}
        filehandle = CreateFile(devname, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
        fd = (int)filehandle;
		if(filehandle == INVALID_HANDLE_VALUE){
			printf("open serial %s failed, please check.\n", com);
			return false;
		}
	}
	if (config(57600, 8, 1, 'N') <= 0) {
		printf("config uart error!\n");
		return -1;
	}
	return fd;
#endif
#ifdef LINUX
    if (fd >= 0 )
		close(fd);
    fd = -1;
    fd = open(com, O_RDWR);
	if (fd < 0) {
		printf("open uart dev faild!\n");
		return -1;
	}
	if (config(57600, 8, 1, 'N') <= 0) {
		printf("config uart error!\n");
		return -1;
	}
	return fd;
#endif
return 0	;
}

int uart_close(void)
{

    if (fd >= 0)
#ifdef WINDOWS
        CloseHandle((void *)fd);
#endif
#ifdef LINUX
        close(fd);
#endif
    fd = -1;
	return 0;
}

uint64_t get_time_ms(void){
	return os_uptime_get();
}