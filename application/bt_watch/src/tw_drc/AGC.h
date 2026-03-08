#ifndef _AGC_H_
#define _AGC_H_


extern void AGC_Init(void);
extern void AGC_Process(short* monoInBuf, short* monoInBuf1, short* monoOutBuf, short* monoOutBuf1, int tickSize);

#endif

