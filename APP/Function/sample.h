#ifndef __SAMPLE_H
#define __SAMPLE_H

#include "HeaderFiles.h"

void Sample_Init(void);

float Sample_GetCH0(void);
float Sample_GetCH1(void);
float Sample_GetCH2(void);

/* CH2/PT100 预留接口（国赛不考察 PT100，当前返回 0）。
 * 若现场恢复 PT100 通道：实现 get_temper() 后，Sample_GetCH2/GetCH2Temperature
 * 返回换算后的温度℃，SetCH2Enabled 控制是否参与告警/上报。*/
void  Sample_SetCH2Enabled(uint8_t enable);
float Sample_GetCH2Temperature(void);

void Sample_SetCH0Ratio(float ratio);
void Sample_SetCH1Ratio(float ratio);

float Sample_GetCH0Ratio(void);
float Sample_GetCH1Ratio(void);

void Sample_SetDacValue(uint16_t value);
uint16_t Sample_GetDacValue(void);


void Sample_SetDacValue(uint16_t value);
uint16_t Sample_GetDacValue(void);

#endif
