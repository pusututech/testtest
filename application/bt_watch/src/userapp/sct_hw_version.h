/**
*	@file sct_hw_version.h
*	@brief this header file will contain all required
*	definitions and functions for hardware version.
*
*	@author Andy Shi
*
*	@date 6/27/2019
*/

#ifndef __SCT_HW_VERSION_H__
#define __SCT_HW_VERSION_H__

#include <zephyr/types.h>


char *hw_version_get(void);
u16_t hw_version_string_len(void);

int  sys_hw_version_set(char hw_major, char hw_minor, u32_t hw_date,  char bom_major, char bom_minor);
char *sys_version_get(void);

#endif
