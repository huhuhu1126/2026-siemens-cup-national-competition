/************************************************************
 * 文件：AD3344.h
 * 功能：GD30AD3344 自检/调试驱动（国赛 4-20mA / 0-10V 采样板）
 * 平台：GD32F470 + GD30AD3344（SPI）
 *
 * ★本驱动独占 SPI0/PA4-7/PB0（PT100 通道已移除，国赛不考察）。
 *
 * ★硬件连接：
 *     SPI0: SCK=PA5, MISO=PA6, MOSI=PA7   CS=PA4   DRDY=PB0（备用）
 *
 * ★本次调试聚焦通道：
 *     AIN0 ← 第1路 0-10V（前端经运放调理后送入）
 *     AIN1 ← 4-20mA 电流（前端经采样电阻+运放调理后送入）
 *     （AIN2/AIN3 暂不调试）
 *
 * ★数据格式（手册 Rev1.1）：
 *   转换结果 16 位二进制补码，+FS=0x7FFF, 0V=0x0000, -FS=0x8000。
 *   本驱动用 (int16_t)raw 正确符号扩展。
 *   配置位域宏严格对齐手册，LSB = FSR/2^16。
 ************************************************************/

#ifndef __AD3344_H__
#define __AD3344_H__

#include "HeaderFiles.h"

/* ===================== 引脚定义 ===================== */
#define ADS_CS_PORT            GPIOA
#define ADS_CS_PIN             GPIO_PIN_4
#define ADS_SPI                SPI0
#define ADS_DRDY_PORT          GPIOB
#define ADS_DRDY_PIN           GPIO_PIN_0

/* ===================== 配置寄存器位域宏（严格按手册 Rev1.1）===================== */
/*   [15]   OS         （1=启动单次转换；始终读回0）
 *   [14:12]MUX[2:0]   通道选择
 *   [11:9] PGA[2:0]   增益/满量程
 *   [8]    MODE       （0=连续，1=掉电/单次）
 *   [7:5]  DR[2:0]    数据速率
 *   [4]    Reserved
 *   [3]    PULL_UP_EN DOUT/DRDY 上拉使能
 *   [2:1]  NOP[1:0]   （必须=01 才能写配置）
 *   [0]    Reserved   （总是读回1）*/

/* OS —— 位15 */
#define ADS_OS_START           0x8000U

/* MUX[2:0] —— 位14:12 */
#define ADS_MUX_AIN0_AIN1      0x0000U  /* 000 差分（默认）*/
#define ADS_MUX_AIN0_AIN3      0x1000U  /* 001 */
#define ADS_MUX_AIN1_AIN3      0x2000U  /* 010 */
#define ADS_MUX_AIN2_AIN3      0x3000U  /* 011 */
#define ADS_MUX_AIN0_GND       0x4000U  /* 100 单端 AIN0 */
#define ADS_MUX_AIN1_GND       0x5000U  /* 101 单端 AIN1 */
#define ADS_MUX_AIN2_GND       0x6000U  /* 110 单端 AIN2 */
#define ADS_MUX_AIN3_GND       0x7000U  /* 111 单端 AIN3 */

/* PGA[2:0] —— 位11:9。FSR/LSB 见数据手册表3 */
#define ADS_PGA_6144           0x0000U  /* 000 ±6.144V LSB=187.5uV */
#define ADS_PGA_4096           0x0200U  /* 001 ±4.096V LSB=125uV   */
#define ADS_PGA_2048           0x0400U  /* 010 ±2.048V LSB=62.5uV (默认)*/
#define ADS_PGA_1024           0x0600U  /* 011 ±1.024V LSB=31.25uV */
#define ADS_PGA_0512           0x0800U  /* 100 ±0.512V LSB=15.625uV*/
#define ADS_PGA_0256           0x0A00U  /* 101 ±0.256V LSB=7.8125uV*/

/* MODE —— 位8 */
#define ADS_MODE_CONTINUOUS    0x0000U
#define ADS_MODE_SINGLE        0x0100U  /* 默认 */

/* DR[2:0] —— 位7:5 */
#define ADS_DR_6_25SPS         0x0000U
#define ADS_DR_12_5SPS         0x0020U
#define ADS_DR_25SPS           0x0040U
#define ADS_DR_50SPS           0x0060U
#define ADS_DR_100SPS          0x0080U  /* 默认 */
#define ADS_DR_250SPS          0x00A0U
#define ADS_DR_500SPS          0x00C0U
#define ADS_DR_1000SPS         0x00E0U

/* PULL_UP_EN —— 位3 */
#define ADS_PULLUP_ENABLE      0x0008U
/* NOP[1:0]=01 —— 位2:1 */
#define ADS_NOP_WRITE          0x0002U

/* 上电默认值（手册 7.6.2）*/
#define ADS_CONFIG_DEFAULT     0x058BU

/* ===================== LSB（V），用于电压换算 ===================== */
/* ★实测验证（2026-08-08）：电压换算用 LSB = FSR / 2^15，不是 / 2^16。
 *   依据：10V输入→AIN0脚实测3.0V→raw=16032，反推 LSB=187.5uV = 6.144/32768。
 *   手册"公式4 LSB=FSR/2^16"指的是码值步进，电压换算要用 2^15
 *   （16位补码有符号范围 ±32768 对应 ±FSR）。
 *   各档 LSB（V）= FSR/32768：
 *     ±6.144V → 187.5uV, ±4.096V → 125uV, ±2.048V → 62.5uV, ±1.024V → 31.25uV */
#define ADS_LSB_6144           (6.144f / 32768.0f)   /* 187.5uV */
#define ADS_LSB_4096           (4.096f / 32768.0f)   /* 125uV   */
#define ADS_LSB_2048           (2.048f / 32768.0f)   /* 62.5uV  */
#define ADS_LSB_1024           (1.024f / 32768.0f)   /* 31.25uV */

/* ===================== 前端增益（实测标定）===================== */
/* 定义 AD3344 输入脚电压 → 端子实际电压的换算关系。
 * 实测（2026-08-08）：5V→1.5V、10V→3.0V，两点增益均 = 0.30。
 *   v_ad  = AD3344 输入脚电压（V）
 *   v_in  = v_ad / AIN0_GAIN      （端子实际电压，V）
 * 国赛现场如需微调，改这两个宏即可。*/
#define AIN0_GAIN               0.30f               /* v_ad / v_in */
#define AIN0_GAIN_INV           (1.0f / AIN0_GAIN)  /* v_in / v_ad = 3.333 */

/* AIN2（0-10V 第2路）：与 AIN0 相同的调理电路，增益同为 0.30。
 * 实测（2026-08-09）：独立 10V 输入 → AIN2 脚 3.0V，与 AIN0 一致。*/
#define AIN2_GAIN               0.30f
#define AIN2_GAIN_INV           (1.0f / AIN2_GAIN)

/* AIN3（0-10V 第3路，预留）：默认复用相同调理电路增益 0.30。
 * ★国赛未接线标定，如启用需用已知信号重新标定此宏。*/
#define AIN3_GAIN               0.30f
#define AIN3_GAIN_INV           (1.0f / AIN3_GAIN)

/* AIN1（4-20mA 电流路）：电流经调理电路转为电压送入 AD3344。
 *   4mA → 0.4V，20mA → 2.0V，即 v_ad = 0.1 × I(mA)
 *   反推：I(mA) = v_ad × AIN1_K + AIN1_B
 * 实测（2026-08-09）：斜率 AIN1_K=10 准确，恒定偏置 +0.18mA（运放直流偏移），
 *   故 AIN1_B = -0.18 修正。
 * 断线检测：I < 3.5mA 判定断线（国赛要求）。*/
#define AIN1_K                  10.0f           /* v_ad → I 斜率 */
#define AIN1_B                  (-0.18f)        /* 零点偏置修正（mA）*/
#define AIN1_BREAK_THRESHOLD    3.5f            /* 断线电流阈值 mA */
#define AIN1_BREAK_DEBOUNCE_CNT 3               /* 连续 N 次低于阈值才确认断线 */

/* ===================== 对外接口 ===================== */
void        AD3344_PortInit(void);
uint16_t    AD3344_SPI_Xfer16(uint16_t tx);
void        AD3344_StartSingle(uint16_t mux, uint16_t pga, uint16_t dr);
int16_t     AD3344_ReadPolling(uint16_t mux, uint16_t pga, uint16_t dr,
                               float pga_lsb, float *volt);
uint16_t    AD3344_ReadbackConfig(uint16_t write_cfg);
float       AD3344_PGA2LSB(uint16_t pga);
const char *AD3344_MUX2Str(uint16_t mux);

/* ★正式采样接口（AIN0 电压路，已标定）★
 * 读取 AIN0 并换算为端子实际电压（0-10V）。
 * 返回端子电压（V）；若只需 AD3344 脚电压，传 v_ad 非 NULL 取出。*/
float       AD3344_GetVoltage_AIN0(float *v_ad);

/* ★正式采样接口（AIN2 电压路，已标定）★
 * 读取 AIN2 并换算为端子实际电压（0-10V 第2路）。
 * 与 AIN0 相同的调理电路，增益 0.30。*/
float       AD3344_GetVoltage_AIN2(float *v_ad);

/* ★预留接口（AIN3 电压路，第4路）★
 * 读取 AIN3 并换算为端子实际电压。MUX 宏与增益已具备（默认复用 0.30）。
 * ★国赛未标定：采样板若实际接线 AIN3，需用已知信号重新标定增益宏后启用。*/
float       AD3344_GetVoltage_AIN3(float *v_ad);

/* ★正式采样接口（AIN1 电流路，已标定）★
 * 读取 AIN1 并换算为端子实际电流（4-20mA）。
 * 返回电流（mA）；is_break 非 NULL 时输出断线状态（1=断线）。*/
float       AD3344_GetCurrent_AIN1(volatile uint8_t *is_break);

/* ★三路批量采样接口★
 * 一次调用完成 AIN0/AIN1/AIN2 三路采样与换算（AIN3 未实现，国赛不使用）。
 * 参数均可传 NULL 忽略对应通道。总耗时约 60ms（3 路 × 20ms 单次转换）。
 *   v0     : 输出 AIN0 端子电压（0-10V），V
 *   i1     : 输出 AIN1 端子电流（4-20mA），mA
 *   brk    : 输出 AIN1 断线状态（1=断线）
 *   v2     : 输出 AIN2 端子电压（0-10V 第2路），V
 * 返回：采样是否完成（始终为 1，保留返回值以便扩展错误码）。*/
uint8_t     AD3344_SampleAll(float *v0, float *i1, uint8_t *brk, float *v2);

/* 自检主函数：串口分级诊断，返回失败位掩码（0=全通过）*/
uint32_t    AD3344_SelfTest(void);

/* AIN0 连续采样（死循环，仅供调试观察/标定）*/
void        AD3344_Sample2_Loop(void);

#endif /* __AD3344_H__ */
