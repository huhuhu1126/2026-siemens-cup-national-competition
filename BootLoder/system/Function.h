/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：Function.h
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/

#ifndef __FUNCTION_H
#define __FUNCTION_H

#include "HeaderFiles.h"

typedef enum
{
    APP_STATE_IDLE = 0,
    APP_STATE_AUTO_SAMPLE,
    APP_STATE_BOOTLOADER
} app_state_t;

void System_Init(void);
void UsrFunction(void);
void APP_LEDTask(void);
void APP_OLEDTask(void);

void APP_SetState(app_state_t state);
app_state_t APP_GetState(void);
void APP_1msTick(void);

#endif

/****************************End*****************************/

