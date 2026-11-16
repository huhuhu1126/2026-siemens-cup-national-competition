#ifndef __ALARM_H
#define __ALARM_H

#include "HeaderFiles.h"

#define ALARM_MAX_RECORDS 10
#define ALARM_STORE_ADDR  0x001000U   /* 告警记录 Flash 存储地址（SPI Flash，独立扇区，预留）*/

typedef struct
{
    uint32_t timestamp;
    uint8_t channel;      // 0 = CH0, 1 = CH1
    float threshold;
    float value;
} alarm_record_t;

void Alarm_Init(void);
void Alarm_Task(void);

uint8_t Alarm_GetRecordCount(void);
alarm_record_t *Alarm_GetRecord(uint8_t index);

void Alarm_SetActiveReport(uint8_t enable);
uint8_t Alarm_GetActiveReport(void);

void Alarm_Clear(void);

/* 告警记录 Flash 持久化（赛题 2.4 第5条，预留 API）。
 * 当前实现为空桩——初赛告警频繁擦写 Flash 影响寿命，默认不启用。
 * 如需启用断电不丢：在 Alarm_AddRecord 末尾调 Alarm_SaveToFlash()，
 * System_Init 的 Alarm_Init 后调 Alarm_LoadFromFlash()。*/
void Alarm_SaveToFlash(void);
void Alarm_LoadFromFlash(void);

#endif
