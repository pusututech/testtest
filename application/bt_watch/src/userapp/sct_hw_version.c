/**
*	@file sct_hw_version.c
*	@brief this source file will contain all required
*	definitions and functions for hardware version.
*
*	@author Andy Shi
*
*	@date 6/27/2019
*/


#include <drivers/nvram_config.h>
//#include "sct_misc.h"

#include "sct_hw_version.h"

extern int snprintf(char * , size_t , const char *, ...) ;

#define HW_VER_KEY	"HW_VER"  	// 5.0.190626.1.0

char hw_version[] = "0.0.001231.0.0";

/**
* 	This method will be used to read hw_version number.
*	硬件版本号为4字节数字，在DIS中以string形式显示出来.
* 	@author Andy Shi
* 	@param none 	
* 	@date 6/26/2019
*/
char *hw_version_get(void)
{	
	nvram_config_get_factory(HW_VER_KEY,hw_version,sizeof(hw_version)-1);
	
	return hw_version;
}

u16_t hw_version_string_len(void)
{	
	return sizeof(hw_version)-1;
}


/**
* 	This method will be used to write hw_version number.
*	硬件版本号为4字节数字，此函数用于工厂模式中写入硬件版本号.
* 	@author Andy Shi
* 	@param ver	硬件版本号, hw version number 	
* 	@date 6/26/2019
*/

int  sys_hw_version_set(char hw_major, char hw_minor, u32_t hw_date,  char bom_major, char bom_minor)
{		
	snprintf(hw_version, sizeof(hw_version), "%d.%d.%06d.%d.%d", hw_major, hw_minor, hw_date, bom_major, bom_minor);
	return nvram_config_set_factory(HW_VER_KEY,hw_version,sizeof(hw_version)-1);	
}



/**
* 	This method will be used to read hw_version number in HEX String.
*	硬件版本号为4字节数字，此函数获取HEX形式字符串，长度8个字符.
*   将硬件版本号转成dec后，最高两位是基本版本号，后面的数字为版本日期
*	
* 	@author Andy Shi
* 	@param none 	
* 	@date 2/15/2019

void hw_version_string_get(char *c)
{	u32_t ver;
	unsigned char source[4];

	ver = hw_version_get();
	source[0]=ver;
	source[1]=ver>>8;
	source[2]=ver>>16;
	source[3]=ver>>24;	
	ByteToHexStr(source, c,4);
}
*/


