/************************************************************
 * 版权：2025CIMC Copyright。
 * 文件：Function.h
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
 * 整理: 2026/08/13     清理无引用声明（休眠空壳/软延时/时钟配置/复位标志）
************************************************************/

#ifndef __FUNCTION_H
#define __FUNCTION_H

typedef enum
{
    COMM_MODE_FACTORY = 0,
    COMM_MODE_NORMAL = 1
} comm_mode_t;

#include "HeaderFiles.h"

/* ==================== 按键动作集中映射（现场按丝印改这里） ==================== */
#define KEY_ACT_FACTORY     1
#define KEY_ACT_NORMAL      2
#define KEY_ACT_SAVE_TF     3
#define KEY_ACT_RESET       4

/* ==================== 国赛行为配置宏（现场可改） ==================== */
/* 1=告警判据用 AD3344（AIN0 电压 / AIN1 电流），0=板载 CH0/CH1 */
#ifndef ALARM_SOURCE_AD3344
#define ALARM_SOURCE_AD3344     1
#endif
/* 1=国赛共存模式保留上电心跳（延迟 2s 且等总线空闲），0=关闭 */
#ifndef COEXIST_BOOT_HEARTBEAT
#define COEXIST_BOOT_HEARTBEAT  1
#endif

typedef enum
{
    APP_STATE_IDLE = 0,
    APP_STATE_AUTO_SAMPLE,
    APP_STATE_BOOTLOADER
} app_state_t;

void System_Init(void);
void UsrFunction(void);

void APP_SetState(app_state_t state);
app_state_t APP_GetState(void);
void APP_SetCommMode(comm_mode_t mode);
comm_mode_t APP_GetCommMode(void);
void APP_1msTick(void);

/* 开机设备信息打印（USART0/printf，上电调用一次）。
 * 子函数可单独调用，便于国赛现场分段复现。*/
void System_PrintBootInfo(void);
void System_PrintAD3344(void);
void System_PrintModbus(void);
void System_PrintStorage(void);

/* AD3344 采样结果全局量（Function.c 定义，供 alarm.c / Modbus 映射读取）*/
extern volatile float    g_ad3344_ain0_v;
extern volatile float    g_ad3344_ain2_v;
extern volatile float    g_ad3344_ain1_i;
extern volatile uint8_t  g_ad3344_ain1_break;
extern volatile uint8_t  g_device_fault;

#endif

/****************************End*****************************/
