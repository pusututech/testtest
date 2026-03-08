
#include "app_buttons.h"

#include <soc.h>
#include <zephyr/types.h>

#include "kernel.h"
#include <device.h>
#include <drivers/gpio.h>

#include <stddef.h>
#include <string.h>
#include "errno.h"
#include <sys/printk.h>
#include <zephyr.h>
#include <drivers/nvram_config.h>

#include "msg_manager.h"
#include <soc_gpio.h>
#include "board_cfg.h"
#include "userapp.h"
#include "user_app_led.h"
#include "wkt.h"
#include "mcu_ta202.h"
#include "soc_gpio.h"
#include "sys_wakelock.h"
#include "factory_mode.h"
#include "hotplug_manager.h"
#include "power_manager.h"
#include "drivers/power_supply.h"
#include "soc_regs.h"
//#include "gpio_utils.h"
//#include "app_buttons.h"

extern void report_key_event(void);
extern u32_t beeing;

#define APP_BUTTON_DBUG
#ifdef APP_BUTTON_DBUG
extern void printk(const char *fmt, ...);
#define btn_print(x ...)	{printk("[BTN]%s:",__func__);printk(x);printk("\r\n");}
#else
#define btn_print(x ...)	;
#endif
struct k_delayed_work key_dy,key_long;
// struct k_delayed_work wio_work;
struct k_delayed_work wio1_work;
const struct device * dev_gpio=NULL;
const struct device * ta202_spi_trans_gpio=NULL;
const struct device * wio_dev = NULL;
const struct device * led_gpio=NULL;
const struct device * wio1_dev = NULL;

static struct gpio_callback KEY_interrupt_cb;
static struct gpio_callback TA202_interrupt_cb;
// static struct gpio_callback WIO_interrupt_cb;
static struct gpio_callback WIO1_interrupt_cb;
void scan_key_cb(struct k_work *work)
{
	// if(gpio_pin_get(dev_gpio, 19))
	// {
	// 	ai_key_send(1);send_ai_key_led_tc(key_down);
	// }
	// else {
	// 	ai_key_send(0);send_ai_key_led_tc(key_up);
	// }
	printk("ai_key \n");
	if(gpio_pin_get(dev_gpio, 74%32))
	{
		printk("ai_key_down:short\n");
		ai_key_send(5);
	}
	else {
		printk("ai_key_up:short\n");
		ai_key_send(6);
	}
}
uint8_t long_key_flag=0;
void scan_key_long_cb(struct k_work *work)
{
	// t_media_processor *processor = get_processor_struct();
		if(long_key_flag){
			if(gpio_pin_get(dev_gpio, 74%32))
			{
				ai_key_send(3);//send_ai_key_led_tc(key_down);
				printk("ai_key_down:long\n");
			}
			if(!gpio_pin_get(dev_gpio, 74%32)){
				ai_key_send(4);//send_ai_key_led_tc(key_up);
				printk("ai_key_up:long\n");
			}
		}
		long_key_flag=0;
	// else{
	// 	if(!gpio_pin_get(dev_gpio, 19)){
	// 		ai_key_send(0);send_ai_key_led_tc(key_up);
	// 		printk("ai_key_up:long\n");
	// 	}
	// }
}
void KEY_int_callback(const struct device * gpiob, struct gpio_callback * cb, u32_t pins)  
{
	// static uint32_t time_key=0;
	// if(gpio_pin_get(dev_gpio, 74%32))
	// {
	// 	printk("ai_key_down\n");
	// 	time_key=os_uptime_get_32();
	// 	k_delayed_work_submit(&key_long, K_MSEC(1000));
	// 	long_key_flag=1;
	// }else{
	printk("ai_key_up9999999999999\n");
	// 	if(os_uptime_get_32()-time_key<1000){//短按释放
	// 		k_delayed_work_submit(&key_dy, K_MSEC(10));
	// 		long_key_flag=0;
	// 	}
	// 	else {//长按释放
	// 		k_delayed_work_submit(&key_long, K_MSEC(10));
	// 		long_key_flag=1;
	// 	}
	// }
	k_delayed_work_submit(&key_dy, K_MSEC(10));
}
void TA202_SPI_trans_callback(const struct device * gpiob, struct gpio_callback * cb, u32_t pins)  
{
	t_media_processor *processor = get_processor_struct();
	extern void k_sem_dma_spi_give(void);
	uint32_t vad_tm;
	// static char cnt=0;
	// cnt++;
	// if(gpio_pin_get(ta202_spi_trans_gpio, 59%32)==1){//计算时间然后签名
	if(gpio_pin_get(ta202_spi_trans_gpio, dev_avc206_awake%32)==1){//计算时间然后签名
		printk("SPI in\n");
		if(processor->record_mode_falg!=0x11){
			if(processor->record_state==RECORD_ING||processor->record_state==RECORD_PAUSE){
				ta202_record_spi_trans_in_sem_give();
				vad_tm=get_record_time(2);//获取录音时间
				printk("vad_tm:%u,time:%d\n",vad_tm,vad_tm - processor->vad_sign_val);
				if(vad_tm - processor->vad_sign_val >= VAD_SIGN_MAXVAL){
					if(processor->vad_sign_falg==0){
						if((processor->record_vad_time)>2*(processor->user_mode==2?64000:32000)){
							processor->vad_sign_falg=1;
							processor->record_sign_tpye=2;
							k_sem_give(&processor->user_sem[RECORD_SIGN_FILE_SEM]);
						}

					}
				}
				else{processor->vad_sign_falg=0;}
				processor->vad_sign_val=vad_tm;
				sys_wake_lock(PARTIAL_WAKE_LOCK);
				if(processor->user_dwork_flag[RESET_202_RECORD]==1){
					if(!k_delayed_work_cancel(&processor->user_dwork[RESET_202_RECORD])){
						printk("cancel user_dwork[RESET_202_RECORD] ok\n");
						event_type_code_save(0XA0,0x44);//取消重发
						sys_wake_unlock(FULL_WAKE_LOCK);
						processor->user_dwork_flag[RESET_202_RECORD]=0;
						printk("cancel user_dwork[RESET_MCU_STATE] %s\n", k_delayed_work_cancel(&processor->user_dwork[RESET_MCU_STATE])?"fail Not reset,":"succeed");
					}
				}
			}
		}
	}
	// else if(gpio_pin_get(ta202_spi_trans_gpio, 59%32)==0){
	else if(gpio_pin_get(ta202_spi_trans_gpio, dev_avc206_awake%32)==0){
		printk("SPI out\n");
		// k_sem_dma_spi_give();
		// processor->ta202_record_spi_state=2;
		ta202_record_spi_trans_send_sem_give();
	}
	// if(processor->ta202_record_falg==0){
	// 	if(gpio_pin_get(ta202_spi_trans_gpio, 59)==1){
	// 		printk("SPI in\n");
	//		processor->ta202_record_spi_state=1;
	// 		ta202_record_spi_trans_in_sem_give();
	// 	}
	// 	else if(gpio_pin_get(ta202_spi_trans_gpio, 59)==0){
	// 		printk("SPI out\n");
	// 		processor->ta202_record_spi_state=0;
	// 		ta202_record_spi_trans_out_sem_give();
	// 	}
	// }
}
// void send_wio_cb(struct k_work *work)
// {
// 	extern int bt_manager_ble_adv_start(void);
// 	extern void bt_manager_ble_adv_stop(void);
// 	if(gpio_pin_get(wio_dev, 0))
// 	{
// 		// gpio_pin_interrupt_configure(wio_dev, 0, GPIO_INT_LEVEL_LOW);
		
// 		wio_key_send(1);
// 		gpio_pin_interrupt_configure(wio_dev, 0, GPIO_INT_EDGE_FALLING);
// 		gpio_add_callback(dev_gpio, &KEY_interrupt_cb);
// 		bt_manager_ble_adv_start();
// 	}
// 	else {
// 		// gpio_pin_interrupt_configure(wio_dev, 0, GPIO_INT_LEVEL_HIGH);
// 		wio_key_send(0);
// 		gpio_pin_interrupt_configure(wio_dev, 0, GPIO_INT_EDGE_RISING);//GPIO_INT_EDGE_RISING//GPIO_INT_EDGE_FALLING
// 		gpio_remove_callback(dev_gpio, &KEY_interrupt_cb);
// 		bt_manager_ble_adv_stop();
// 	}
// }
// void wio_irq_callback(const struct device * gpiob, struct gpio_callback * cb, u32_t pins)
// {
// 	if(gpio_pin_get(wio_dev, 0))
// 	{
// 		printk("wio_key_up\n");
// 		gpio_pin_interrupt_configure(wio_dev, 0, GPIO_INT_EDGE_FALLING);
		
// 	}else{
// 		printk("wio_key_down\n");
// 		gpio_pin_interrupt_configure(wio_dev, 0, GPIO_INT_EDGE_RISING);//GPIO_INT_EDGE_RISING//GPIO_INT_EDGE_FALLING
// 	}
// 	k_delayed_work_submit(&wio_work, K_MSEC(10));
// }

// static void led_init(void){

// 	sys_write32(0x3040,0x40068054);
// 	sys_write32(0x3040,0x40068068);
// 	sys_write32(0x3040,0x4006806C);

// 	SET_GPIO_HIGH(dev_rf_sw);
// 	SET_GPIO_HIGH(26);
// 	SET_GPIO_HIGH(dev_motor);
// }

void wio1_irq_callback(const struct device * gpiob, struct gpio_callback * cb, u32_t pins)
{
	if(gpio_pin_get(wio_dev, 1))
	{
		printk("dip key press\n");
		gpio_pin_interrupt_configure(wio1_dev, 1, GPIO_INT_EDGE_BOTH);
	}else{
		printk("dip key press\n");
		gpio_pin_interrupt_configure(wio1_dev, 1, GPIO_INT_EDGE_BOTH);//GPIO_INT_EDGE_RISING//GPIO_INT_EDGE_FALLING
	}
	k_delayed_work_submit(&wio1_work, K_MSEC(10));
}
void send_wio1_cb(struct k_work *work)
{
	t_media_processor *processor = get_processor_struct();
	if(gpio_pin_get(wio_dev, 1))
	{
		processor->dip_key_state=1;
		dip_state_send(1);
		printk("wio_key_up\n");
	}
	else {
		processor->dip_key_state=0;
		dip_state_send(0);
		printk("wio_key_down\n");
	}
}
void buttons_init(void)
{
	t_media_processor *processor = get_processor_struct();
	// k_delayed_work_init(&key_dy, scan_key_cb);
	// k_delayed_work_init(&key_long, scan_key_long_cb);
	k_delayed_work_init(&wio1_work, send_wio1_cb);
	// // 拨码开关按键触发键
	// if(dev_gpio==NULL)
	// 	dev_gpio=device_get_binding(CONFIG_GPIO_C_NAME);

	// sys_write32(0x2503080,0x40068128);//gpio_74
	// printk("gpio_74:%x\n", GET_GPIO_CTL(74));

	// gpio_init_callback(&KEY_interrupt_cb, KEY_int_callback, BIT(10)); 
	// printk("gpio_74:%x\n", GET_GPIO_CTL(74));

	// gpio_add_callback(dev_gpio, &KEY_interrupt_cb);

	//ta202唤醒功能触发按键
	if(ta202_spi_trans_gpio==NULL)
		ta202_spi_trans_gpio=device_get_binding(CONFIG_GPIO_B_NAME);

	sys_write32(0x2503080,GPION_CTL(dev_avc206_awake));//POWER
	printk("gpio_59:%x\n", GET_GPIO_CTL(dev_avc206_awake));

	gpio_init_callback(&TA202_interrupt_cb, TA202_SPI_trans_callback , BIT(dev_avc206_awake%32));//存在的问题，是否这样？？
	printk("gpio_59:%x\n", GET_GPIO_CTL(dev_avc206_awake));

	// gpio_add_callback(ta202_spi_trans_gpio, &TA202_interrupt_cb);

	// led_init();
	sys_s3_wksrc_set(SLEEP_WK_SRC_GPIO);

	// k_delayed_work_init(&wio_work, send_wio_cb);

	// printk("wio_irq_test \n");
	if(wio_dev == NULL)
		wio_dev = device_get_binding(CONFIG_WIO_NAME);


	if(wio1_dev == NULL){
		wio1_dev = device_get_binding(CONFIG_WIO_NAME);
	}
	sys_write32(0x2503180,0x40068304);//wio1中断
	printk("wio1:%x\n",sys_read32(0x40068304));

	gpio_init_callback(&WIO1_interrupt_cb, wio1_irq_callback , BIT(1));
	printk("gpio_59:%x\n", sys_read32(0x40068304));
	processor->dip_key_state=gpio_pin_get(wio_dev, 1);
	dip_state_send(processor->dip_key_state);
	gpio_add_callback(wio1_dev, &WIO1_interrupt_cb);

	// if(wio_dev == NULL){ 
	// 	printk("wio_irq_test dev get fail \n");
	// 	return ; 
	// }
	// printk("wio_irq_test 0x40068300:%x\n",sys_read32(0x40068300));
	// gpio_pin_configure(wio_dev, 0, GPIO_INPUT); 
	// gpio_init_callback(&WIO_interrupt_cb , wio_irq_callback, BIT(0));
	// gpio_add_callback(wio_dev , &WIO_interrupt_cb);
	// printk("wio_irq_test 0x40068300:%x\n",sys_read32(0x40068300));
	// sys_write32(sys_read32(0x40068300) | (1<<10), 0x40068300);
	// printk("wio_irq_test 0x40068300:%x\n",sys_read32(0x40068300));
	// sys_write32(sys_read32(0x40068300) &~ (1<<11), 0x40068300);
	// printk("wio_irq_test 0x40068300:%x\n",sys_read32(0x40068300));
	// k_delayed_work_submit(&wio_work, K_MSEC(1000));
}

void set_key_valid(char in){
	if(in){
		gpio_add_callback(dev_gpio, &KEY_interrupt_cb);;
	}
	else{
		gpio_remove_callback(dev_gpio, &KEY_interrupt_cb);;
	}
}

void set_202_power_onoff(char in){
	static uint8_t power_on_state=0;
	if(ta202_spi_trans_gpio!=NULL){
		if(in==1&&!power_on_state){
			gpio_add_callback(ta202_spi_trans_gpio, &TA202_interrupt_cb);;
			SET_GPIO_HIGH(16);
			printk("set 202 power !\n");
			event_type_code_save(0xA0,0X02);
			power_on_state=1;
		}
		else if(in==0&&power_on_state){
			gpio_remove_callback(ta202_spi_trans_gpio, &TA202_interrupt_cb);;
			SET_GPIO_LOW(16);
			printk("set 202 no power !\n");
			event_type_code_save(0xA0,0X03);
			power_on_state=0;
		}
	}
}

static bool get_wio0_state(void){
	bool out ;
	if(wio_dev == NULL)
		wio_dev = device_get_binding(CONFIG_WIO_NAME);
	if(gpio_pin_get(wio_dev, 0)){
		out=true;
	}else out =false;
	return out ;
}
extern void key_motor_task_start(uint8_t mode);
extern void power_on_record(void);
static uint8_t uart_cmd[3];
static uint8_t check;
// extern void send_data_to_app(uint8_t *data, uint16_t length);
// static uint8_t uart_cmd[9];
void user_system_init(void){
	t_media_processor *processor = get_processor_struct();
	uint32_t wio_ctl=sys_read32(WIO0_CTL);
	sys_write32(0x2503180,WIO0_CTL);//gpio_59
	printk("wio_ctl data :%x\n",wio_ctl);
	printk("lradc data wio0:%x\n",sys_read32(LRADC1_DATA));
	os_sleep(2);
	if(wio_dev == NULL)
		wio_dev = device_get_binding(CONFIG_WIO_NAME);
	bool wio_state=gpio_pin_get(wio_dev, 0);
	printk("pin get %d\n",wio_state);
	sys_write32(wio_ctl,WIO0_CTL);//gpio_59
	if(wio_state){
		processor->charge_state=get_state_power();
		if(processor->ble_mac_ctl[0]==1){
			if(processor->charge_state==BAT_CHG_EVENT_DC5V_IN){
				if(processor->batt_level==100){
					led_set_clour(Green,1);//先亮绿灯再说
				}else if(processor->batt_level<100&&processor->batt_level>=90){
					led_set_clour(White,1);//先亮白灯再说
				}
				else{
					led_set_clour(Red,1);//先亮红灯再说
				}
				send_led_tc();
			}else{
				if(check==0){
					if(processor->batt_level<=10){
						printk("start power low 10 \n");
						led_set_clour(Red,1);//先亮红灯再说
						send_ai_key_led_tc(app_binding_success_power_low);
					}else{
						printk("start power over 10\n");
						led_set_clour(White,1);//先亮白灯再说
						send_ai_key_led_tc(app_binding_success_power_high);
					}
				}
			}
		}else{
			if(processor->batt_level<=10){
				printk("start power low 10 \n");
				led_set_clour(Red,1);//先亮红灯再说
				send_ai_key_led_tc(app_binding_low);
			}else{
				printk("start power over 10\n");
				led_set_clour(White,1);//先亮白灯再说
				send_ai_key_led_tc(app_binding_wait);
			}
		}
		SET_GPIO_LOW(16);//关电
	}
	else{//开始检测
		if(processor->onoff_reboot_falg==1){
			if(processor->ble_mac_ctl[0]==1){
				if(processor->batt_level<=10){
					printk("start power low 10 \n");
					led_set_clour(Red,1);//先亮红灯再说
					send_ai_key_led_tc(app_binding_success_power_low);
				}else{
					printk("start power over 10\n");
					led_set_clour(White,1);//先亮白灯再说
					send_ai_key_led_tc(app_binding_success_power_high);
				}
			}else{
				if(processor->batt_level<=10){
					printk("start power low 10 \n");
					led_set_clour(Red,1);//先亮红灯再说
					send_ai_key_led_tc(app_binding_low);
				}else{
					printk("start power over 10\n");
					led_set_clour(White,1);//先亮白灯再说
					send_ai_key_led_tc(app_binding_wait);
				}
			}
		}else{
			if(check==6){
				printk("start power record\n");
				SET_GPIO_HIGH(16);
				os_sleep(50);
				if(!get_wio0_state()){
					set_202_power_onoff(1);//202供电
					processor->user_dwork_flag[TA202_1S_SET]=1;
					k_delayed_work_submit(&processor->user_dwork[TA202_1S_SET], K_MSEC(1));
						uart_cmd[0] = 0x01; uart_cmd[1] = 0x46; uart_cmd[2] = 0x50; // 5小时
						processor->user_mode = 2;
						send_data_to_app(uart_cmd, 3);
				}
			}
		}
	}
}

void user_system_init_previous(uint16_t reboot_type, uint8_t reason){
	t_media_processor *processor = get_processor_struct();
	uint32_t wio_ctl=sys_read32(WIO0_CTL);
	sys_write32(0x2503180,WIO0_CTL);//gpio_59
	printk("wio_ctl data :%x\n",wio_ctl);
	printk("lradc data wio0:%x\n",sys_read32(LRADC1_DATA));
	os_sleep(2);
	if(wio_dev == NULL)
		wio_dev = device_get_binding(CONFIG_WIO_NAME);
	bool wio_state=gpio_pin_get(wio_dev, 0);
	printk("pin get %d\n",wio_state);
	sys_write32(wio_ctl,WIO0_CTL);//gpio_59
	processor->reboot_type=reboot_type;
	processor->reason=reason;
	printk("reboot type:%d,reason :%d\n",reboot_type,reason);
	printk("batt_level:%d\n",processor->batt_level);
	if(wio_state){
		if(reboot_type==2&&reason==5){//充电器开机
			if(processor->batt_level==100){
				led_set_clour(Green,1);//先亮绿灯再说
				check=1;
			}else if(processor->batt_level<100&&processor->batt_level>10){
				led_set_clour(Green,1);//先亮白灯再说
				check=2;
			}
			else{
				led_set_clour(Red,1);//先亮红灯再说
				check=3;
			}
			send_led_tc();
		}
		else if(reboot_type==2&&reason==1){//wio开机
			if(processor->ble_mac_ctl[0]==1){
				if(processor->batt_level<=10){
					printk("start power low 10 \n");
					led_set_clour(Red,1);//先亮红灯再说
					send_ai_key_led_tc(app_binding_success_power_low);
					check=4;
				}else{
					printk("start power over 10\n");
					led_set_clour(White,1);//先亮白灯再说
					send_ai_key_led_tc(app_binding_success_power_high);
					check=5;
				}
			}else{
				check=6;
				// if(processor->batt_level<=10){
				// 	printk("start power low 10 \n");
				// 	led_set_clour(Red,1);//先亮红灯再说
				// 	send_ai_key_led_tc(app_binding_low);
				// }else{
				// 	printk("start power over 10\n");
				// 	led_set_clour(White,1);//先亮白灯再说
				// 	send_ai_key_led_tc(app_binding_wait);
				// }

			}
		}
	}else{
		if(reboot_type==3){//长按硬件复位
			processor->onoff_reboot_falg=1;
			check=7;
		}
	}
}