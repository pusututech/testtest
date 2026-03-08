// #include <os_common_api.h>
// #include <stdio.h>
// #include <string.h>
// #include <file_stream.h>
// #include <stream.h>
// #include <media_player.h>
// #include <audio_system.h>

// #include <audio_track.h>
// #include <audio_record.h>
// #include <ringbuff_stream.h>
// #include <ringbuff_stream_out.h>
// #include <file_stream.h>
// #include "noise_cancel.h"
// #include <property_manager.h>
// #include <sus.h>
// #include "sys_wakelock.h"
// #include <sys_manager.h>
// #include "hotplug_manager.h"
// #include "audio_record_t.h"
// #include "wkt.h"
// #include <kernel.h>
// #include "sys_clock.h"
// #include <userapp.h>
// #include "ff.h"
// #include <drivers/rtc.h>
// #include "mcu_ta202.h"













// #define RECORD_THREAD_STACK_SIZE			2048
// #define RECORD_THREAD_PRIORITY 			9

// K_THREAD_STACK_DEFINE(record_thread_task_stack, RECORD_THREAD_STACK_SIZE);
// struct k_thread user_record_thread;
// k_tid_t record_thread_k_tid;

// static void record_thread(void *p1, void *p2, void *p3){
//     t_media_processor *processor = get_processor_struct();
//     int ret=0;
//     uint8_t send_data[3];
// 	ARG_UNUSED(p1);
// 	ARG_UNUSED(p2);
// 	ARG_UNUSED(p3);
// 	SYS_LOG_INF("record_thread started\n");

//     while (1){
//         k_sem_take(&processor->user_sem[RECORD_SEM], K_FOREVER);
//         switch (processor->record_state)
//         {
//             case RECORD_IDLE:
//                 k_sem_take(&processor->user_sem[RECORD_START_SEM], K_FOREVER);
//                 ret = noise_cancel_start(processor->record_path);
//                 if(ret==1){
//                     send_data[1]=1;				
//                     processor->record_state=RECORD_ING;
//                     send_led_tc();
//                 }
//                 else{
//                     send_data[1]=0;
//                     check_and_delete_file(record_file);
//                 }
//                 send_data[0]=1;
//                 send_data[2]=processor->record_state;
//                 sus_notify(send_data,3);
//                 break;
//             case RECORD_ING:
//                 if(processor->pro_record_state==RECORD_IDLE){
//                     k_sem_take(&processor->user_sem[RECORD_STOP_SEM], K_FOREVER);
//                     ret=noise_cancel_stop();
//                     if(ret==1){send_data[1]=1;}
//                 }
//                 else if(processor->pro_record_state==RECORD_PAUSE){
//                     k_sem_take(&processor->user_sem[RECORD_PAUSE_SEM], K_FOREVER);
//                     noise_cancel_pause();
//                     if(ret==1){
//                         send_data[2]=1;
//                         processor->record_state=processor->pro_record_state;
//                         send_led_tc();
//                     }
//                     else {send_data[2]=0;}
//                 }
//                 else{send_data[2]=0;}
//                 send_data[0]=2;
//                 send_data[1]=processor->pro_record_state;
//                 sus_notify(send_data,3);
//             break;
//             case RECORD_PAUSE:
//                 if(processor->pro_record_state==RECORD_IDLE){
//                     k_sem_take(&processor->user_sem[RECORD_STOP_SEM], K_FOREVER);
//                     noise_cancel_stop();
//                 }
//                 else if(processor->pro_record_state==RECORD_ING){
//                     k_sem_take(&processor->user_sem[RECORD_RESUME_SEM], K_FOREVER);
//                     noise_cancel_resume();
//                 }
//             break;
//             default:
//             break;
//         }
//     }

// k_tid_t start_record_thread_task(void)
// {
// 	return k_thread_create(&user_record_thread, record_thread_task_stack, RECORD_THREAD_PRIORITY, 
// 		(void(*) (void *, void *, void *)) record_thread, NULL, NULL, NULL, 
// 		RECORD_THREAD_PRIORITY, 0, K_NO_WAIT);
// }


