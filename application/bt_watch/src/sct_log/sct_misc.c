/*****************************************************************
Copyright ? SmartCores Co., Ltd. 2018-2999. All rights reserved.
File name:		sct_misc.c
Author:	Jeffen	Version:	1.0		Date:	2/15/2019
Description:	SCT数据转换的库函数
Others:			None
History:
	1.	Date:			2/15/2019
		Author:			Jeffen
		Modification:	Create
*****************************************************************/

#include "string.h"
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>

#include "sct_misc.h"

/**
*	@Description	高低字节交换
*	@param dst		目标数据指针
*	@param src		源数据指针
*	@param length	数据长度
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
void SwapByte(unsigned char * dst, unsigned char * src, int length)
{
	while(length--)
	{
		*dst = * (src + length);
		dst++;
	}
}


/**
*	@Description	高低字交换
*	@param dst		目标数据指针
*	@param src		源数据指针
*	@param length	数据长度
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
void SwapWord(unsigned short int * dst, unsigned short int * src, int length)
{
	while(length--)
	{
		*dst = * (src + length);
		dst++;
	}
}



/**
*	@Description	数据转换为十进制字符串
*	@param dest		目标数据指针
*	@param source	源数据
*	@param length	数据长度
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
void DataToDecStr(char * dest, unsigned long int source, int length)
{
	unsigned long int tmp = source;

	dest[length] = '\0';
	for(; length > 0; length--)
	{
		dest[length - 1] = tmp % 10 + '0';
		tmp /= 10;
	}
}


/**
*	@Description	u32数据转换为十进制字符串
*	@param num		源数据
*	@param str		目标数据指针
*	@param radix	目标进制，10:十进制，16:十六进制
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
char * uitoa(unsigned long int num, char * str, int radix)
{
	char string[] = "0123456789ABCDEF";
	char * ptr = str;
	char temp;
	unsigned char i, j;

	while(num)
	{
		*ptr++ = string[num % radix];
		num /= radix;
		if(num < radix)
		{
			*ptr++ = string[num];
			*ptr = '\0';
			break;
		}
	}
	j = ptr - str - 1;
	for(i = 0; i < (ptr - str) / 2; i++)
	{
		temp = str[i];
		str[i] = str[j];
		str[j--] = temp;
	}
	return str;
}


/**
*	@Description	s32数据转换为十进制字符串
*	@param num		源数据
*	@param str		目标数据指针
*	@param radix	目标进制，10:十进制，16:十六进制
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
char * sitoa(signed long int num, char * str, int radix)
{
	char string[] = "0123456789ABCDEF";
	char * ptr = str;
	char temp;
	unsigned char i, j;
	unsigned long int unum; 						//中间变量

	if(num < 0)
	{
		unum = -num;
		if(radix == 16) unum = 0xFFFFFFFF + num + 1;
	}
	else
		unum = num;
	while(unum)
	{
		*ptr++ = string[unum % radix];
		unum /= radix;
		if(unum < radix)
		{
			*ptr++ = string[unum];
			if(radix != 16) *ptr++ = '-';
			*ptr = '\0';
			break;
		}
	}
	j = ptr - str - 1;
	for(i = 0; i < (ptr - str) / 2; i++)
	{
		temp = str[i];
		str[i] = str[j];
		str[j--] = temp;
	}
	return str;
}


/**
*	@Description	数组转换为十六进制字符串
*	@param source	源数组指针
*	@param dest		目标字符串指针
*	@param length	数组长度
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
void ByteToHexStr(unsigned char * source, char * dest, int length)
{
	unsigned short int i;
	unsigned char highByte, lowByte;


	for(i = 0; i < length; i++)
	{
		highByte = source[i] >> 4;
		lowByte = source[i] &0x0f;
		highByte += 0x30;

		if(highByte > 0x39) dest[i * 2] = highByte + 0x07;
		else dest[i * 2] = highByte;

		lowByte += 0x30;
		if(lowByte > 0x39) dest[i * 2 + 1] = lowByte + 0x07;
		else dest[i * 2 + 1] = lowByte;
	}
}



/**
*	@Description	十六进制字符串转换为数组
*	@param source	源字符串指针
*	@param dest		目标数组指针
*	@param length	字符串长度
*	@return			None
*	@author 		Jeffen
*	@date			2/15/2019
*/
void HexStrToByte(const char * source, unsigned char * dest, int length)
{
	unsigned short int i;
	unsigned char highByte, lowByte;

	for(i = 0; i < length; i += 2)
	{
		highByte = toupper(source[i]);
		lowByte = toupper(source[i + 1]);

		if(highByte > 0x39) highByte -= 0x37;
		else highByte -= 0x30;

		if(lowByte > 0x39) lowByte -= 0x37;
		else lowByte -= 0x30;

		dest[i / 2] = (highByte << 4) | lowByte;
	}
	return;
}

/**
*	@Description	十六进制字符串转换为数组-在原始数据基础上修改
*	@param source	源字符串指针,替换源数据，后面补0
*	@param length	字符串长度
*	@return			None
*	@author 		Jeffen
*	@date			11/16/2020
*/
void HexStrToByte_self(unsigned char * source, int length)
{
	unsigned short int i;
	unsigned char highByte, lowByte;

	for(i = 0; i < length; i += 2)
	{
		highByte = toupper(source[i]);
		lowByte = toupper(source[i + 1]);

		if(highByte > 0x39) highByte -= 0x37;
		else highByte -= 0x30;

		if(lowByte > 0x39) lowByte -= 0x37;
		else lowByte -= 0x30;

		source[i / 2] = (highByte << 4) | lowByte;
	}
	i = length/2;
	memset(source+i, 0, i);
	return;
}

/**
*	@Description	数据滤波：s16数据去最大最小后的平均值
*	@param source	源数据的指针
*	@param length	字符串长度
*	@return			滤波结果
*	@author 		Jeffen
*	@date			8/28/2019
*/
#if USE_SCT_FILTER
signed short int SCT_Filter(signed short int * source, int length)
{
	int i;
	int tmp_sum=0;
	signed short int tmp_min=source[0],tmp_max=source[0];

	for(i = 0; i < length; i++)
	{
		tmp_sum += source[i];
		if(tmp_min>source[i])
			tmp_min = source[i];
		if(tmp_max<source[i])
			tmp_max = source[i];
	}
	tmp_sum = tmp_sum - tmp_min -tmp_max;
	tmp_sum = tmp_sum/(length-2);

	return tmp_sum;
}
#endif
