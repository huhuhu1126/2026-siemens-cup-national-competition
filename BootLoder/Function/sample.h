#ifndef __SAMPLE_H
#define __SAMPLE_H

#include "HeaderFiles.h"

void Sample_Init(void);

float Sample_GetCH0(void);
float Sample_GetCH1(void);
float Sample_GetCH2(void);

void Sample_SetCH0Ratio(float ratio);
void Sample_SetCH1Ratio(float ratio);

float Sample_GetCH0Ratio(void);
float Sample_GetCH1Ratio(void);

void Sample_SetDacValue(uint16_t value);
uint16_t Sample_GetDacValue(void);


void Sample_SetDacValue(uint16_t value);
uint16_t Sample_GetDacValue(void);

#endif
