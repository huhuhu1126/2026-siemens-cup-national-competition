#ifndef __ALARM_H
#define __ALARM_H

#include "HeaderFiles.h"

#define ALARM_MAX_RECORDS 10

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

#endif
