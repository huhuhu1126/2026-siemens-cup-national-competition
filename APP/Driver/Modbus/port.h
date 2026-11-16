/*
 * FreeModbus Libary: BARE Port
 * Copyright (C) 2006 Christian Walter <wolti@sil.at>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * File: $Id$
 */

#ifndef _PORT_H
#define _PORT_H

/* 禁用 Modbus 库内部的 assert() 断言。
 * 本工程使用 MicroLIB，标准库不提供 __aeabi_assert 实现，启用 assert 会
 * 导致链接报错 L6218E: Undefined symbol __aeabi_assert。此处先于
 * <assert.h> 定义 NDEBUG，使 assert 宏在预处理阶段被替换为 ((void)0)，
 * 从而彻底消除对 __aeabi_assert 的引用。Modbus 的断言均为静态不变量检查
 * （如 ucNBits <= 8），正常运行不会触发，禁用不影响功能。
 * 若需启用断言，请删除下面这一行并提供 __aeabi_assert 的 retarget 实现。 */
#define NDEBUG
#include <assert.h>
#include <inttypes.h>

#define	INLINE                      inline
#define PR_BEGIN_EXTERN_C           extern "C" {
#define	PR_END_EXTERN_C             }

#define ENTER_CRITICAL_SECTION( )   
#define EXIT_CRITICAL_SECTION( )    

typedef uint8_t BOOL;

typedef unsigned char UCHAR;
typedef char CHAR;

typedef uint16_t USHORT;
typedef int16_t SHORT;

typedef unsigned long ULONG;
typedef long LONG;

#ifndef TRUE
#define TRUE            1
#endif

#ifndef FALSE
#define FALSE           0
#endif


#define REG_INPUT_SIZE 16
#define REG_HOLD_SIZE 64
#define REG_COILS_SIZE 10
#define REG_DISC_SIZE 10

typedef enum
{
	REG_INPUT = 0,
	REG_HOLD = 1,
	REG_COILS = 2,
	REG_DISC = 3,
}REG_TYPE;


/*!< Pointer to register batch write callback (used by Set_Register) */
typedef void (*FuncPtr)(uint16_t* , uint16_t* , uint16_t , uint8_t);

void Set_Register(REG_TYPE reg_type , uint16_t address , uint16_t* buf , uint16_t len);


/* ==========================================================================
 *  限时编程速查 API（国赛现场用）
 * ==========================================================================
 *  设计原则：
 *    1. 所有 addr 都用 Modbus 1-based 地址（即 1..SIZE，符合 Modbus 规约）。
 *       函数内部自动 -1 转换为数组 0-based 索引，调用方无需关心。
 *    2. 所有函数都做边界检查：越界一律安全返回（写：什么都不做；读：返回 0），
 *       绝不会出现数组越界写导致的内存污染（这正是之前 FC03 第一个值错乱的根因）。
 *    3. 不涉及锁/关中断——单一寄存器读写是原子的（uint16_t 在 ARM 上单周期）。
 *       批量操作请用 MB_Read/MB_Write_xxx_Block。
 *    4. 初始化由 System_Init() 自动完成，现场无需调用 eMBInit/eMBEnable。
 *
 *  四类寄存器      | Modbus FC        | 本工程默认规模
 *  --------------- | ---------------- | --------------
 *  保持寄存器 Hold | 03 读 / 06 / 16 写 | REG_HOLD_SIZE  = 64 (addr 1..64)
 *  输入寄存器 Input| 04 读              | REG_INPUT_SIZE = 16 (addr 1..16)
 *  线圈 Coil       | 01 读 / 05 / 15 写 | REG_COILS_SIZE = 10 (addr 1..10)
 *  离散输入 Disc   | 02 读              | REG_DISC_SIZE  = 10 (addr 1..10)
 *
 *  最常用三组（记住这三个 90% 场景就够了）：
 *    MB_SetHold(addr, value)    // 写保持寄存器：把采样数据上报给上位机
 *    MB_SetInput(addr, value)   // 写输入寄存器：只读量（如 ADC 原始值）
 *    MB_GetHold(addr)           // 读保持寄存器：读上位机下发的设定值
 * ========================================================================== */

/* ---------- 保持寄存器 Hold (FC03/06/16) ---------- */
void    MB_SetHold (uint16_t addr, uint16_t value);  /* 写单个：把采样/计算结果上报 */
uint16_t MB_GetHold (uint16_t addr);                 /* 读单个：读上位机下发的设定 */
void    MB_WriteHoldBlock(uint16_t addr, const uint16_t *buf, uint16_t len);  /* 批量写 */
void    MB_ReadHoldBlock (uint16_t addr,       uint16_t *buf, uint16_t len);  /* 批量读 */

/* ---------- 输入寄存器 Input (FC04) ---------- */
void    MB_SetInput (uint16_t addr, uint16_t value); /* 写单个：只读量(ADC/状态字) */
uint16_t MB_GetInput(uint16_t addr);                 /* 读单个(本地用) */
void    MB_WriteInputBlock(uint16_t addr, const uint16_t *buf, uint16_t len);
void    MB_SetInputFloat(uint16_t addr, float value);
float   MB_GetInputFloat(uint16_t addr);

/* ---------- 线圈 Coil (FC01/05/15) ---------- */
void    MB_SetCoil (uint16_t addr, uint8_t value);   /* 写单个：继电器/开关输出 */
uint8_t MB_GetCoil (uint16_t addr);                  /* 读单个 */
void    MB_WriteCoilBlock(uint16_t addr, const uint8_t *buf, uint16_t len);

/* ---------- 离散输入 Disc (FC02) ---------- */
void    MB_SetDisc  (uint16_t addr, uint8_t value);  /* 写单个：DI/开关量输入状态 */
uint8_t MB_GetDisc  (uint16_t addr);                 /* 读单个(本地用) */
void    MB_WriteDiscBlock (uint16_t addr, const uint8_t *buf, uint16_t len);

/* ---------- 32 位浮点辅助（占 2 个连续保持寄存器） ---------- */
/* 字序：0=高字在前（addr=高16位，addr+1=低16位），1=低字在前 */
#ifndef MB_FLOAT_WORD_ORDER
#define MB_FLOAT_WORD_ORDER 0
#endif
void    MB_SetFloat(uint16_t addr, float value);
float   MB_GetFloat(uint16_t addr);

/* ---------- Modbus 从站启动/重启 ---------- */
/* 开机与深度睡眠唤醒共用：内部完成从站地址校验/回退并依次调用
 * eMBDisable/eMBInit/eMBEnable，重新初始化 TIMER6(t3.5)、串口与事件队列。 */
void Modbus_Start(void);


/* ==========================================================================
 *  下面的底层函数（Set_Register 等）保留供内部使用，限时编程请优先用上面
 *  MB_xxx 系列——名字短、参数直观、自带边界检查。
 * ========================================================================== */

#endif
