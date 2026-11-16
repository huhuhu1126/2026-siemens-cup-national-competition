#ifndef __REPORT_H
#define __REPORT_H

#include "HeaderFiles.h"

void Report_Init(void);
void Report_Start(void);
void Report_Stop(void);
uint8_t Report_IsRunning(void);

void Report_1msTick(void);
void Report_Task(void);
void Report_SetInterval(uint32_t interval);

#endif
