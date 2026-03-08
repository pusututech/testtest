
#ifndef __APP_BUTTONS_H
#define __APP_BUTTONS_H

#include <zephyr/types.h>

void buttons_init(void);
void KEY_interrupt_en(_Bool en);
void Power_KEY_interrupt_en(void);
void led_ctrl(_Bool en);
void buzzer_ctrl(void);

void set_202_valid(char in);
void set_202_power_onoff(char in);
void user_system_init(void);
void user_system_init_previous(uint16_t reboot_type, uint8_t reason);
//void str_to_acsll(u8_t  *s_inchar, u8_t s_len, u8_t  *a_outtxt);
//unsigned char AsciiToHex( const unsigned char ch);



#endif

