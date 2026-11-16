/************************************************************
 * 版权：2025CIMC Copyright。
 * 文件：usart.h
 * 作者: Jialei Zhao
 * 平台: 2025CIMC IHD-V04
 * 版本: Jialei Zhao     2025/12/30     V0.01    original
************************************************************/

#ifndef __RS485_H__
#define __RS485_H__

/************************* 头文件 *************************/
#include "HeaderFiles.h"

/************************* 宏定义 *************************/
#define USART_PORT GPIOA
#define USART USART1
#define USART_TX_Pin GPIO_PIN_2
#define USART_RX_Pin GPIO_PIN_3
#define USARTX_RCU RCU_USART1
#define USART_PIN_RCU RCU_GPIOA


#define USART_485_CS_RCU RCU_GPIOA
#define USART_485_CS_PORT GPIOA
#define USARTX_485_CS_Pin GPIO_PIN_1 

#define USARTX_485_Send 1
#define USARTX_485_Receive 0

extern uint8_t recv_real_buf_485[128]; // 全局声明，供其他文件引用
extern uint8_t recv_real_len_485;
extern uint8_t recv_flag_485;

/************************ 变量定义 ************************/


/************************ 函数定义 ************************/

void usart_init_485(void);
void printf_485(uint8_t* str);
void usart_recv_buf_485(void);
void usart_485_CS(uint8_t cs);
void RS485_SetMode(comm_mode_t mode);
/* 把 Param 里的波特率索引（0x11..0x14）映射成实际波特率（4800..115200）。
 * Function.c 的 eMBInit 与 usart_init_485() 共用此函数，保证两端波特率一致。 */
uint32_t RS485_GetBaudrateValue(void);

/* ============================================================
 * 单口双协议共存 API（国赛：自定义 ASCII Hex + FreeModbus RTU）
 * ============================================================ */
/* 通用发送：把 len 字节排入 485 发送队列（自定义协议帧/文本用）。
 * 返回 1=已排队，0=队列满/参数错。 */
uint8_t RS485_TxEnqueue(const uint8_t *data, uint16_t len);
/* 单字节发送（FreeModbus 内部使用，一般无需调用） */
uint8_t RS485_TxEnqueueByte(uint8_t byte);
/* 总线是否忙：正在发送 / Modbus 应答未完成 / 队列非空 */
uint8_t RS485_IsTxBusy(void);
/* 等待总线空闲，超时后返回 0（1=空闲） */
uint8_t RS485_WaitTxIdle(uint32_t timeout_ms);
/* FreeModbus 发送窗口开始/结束（portserial.c 内部调用，一般无需调用） */
void RS485_TxBegin(void);
void RS485_TxEnd(void);
/* 取走一帧自定义协议原始数据（ASCII 字符，未过滤）。
 * 返回 1=取到一帧；取走后内部标志自动清除。 */
uint8_t RS485_GetCustomFrame(uint8_t *out, uint16_t max_len, uint16_t *out_len);
/* 校验 Modbus 从站地址是否可用于共存模式：
 * 合法范围 1..247，且不能等于自定义协议帧首字节 PROTOCOL_HEAD_ASCII0
 * （默认 'A'=0x41），否则会与自定义帧头 A5 冲突。 */
uint8_t RS485_Coexist_CheckModbusAddr(uint16_t addr);

/* FreeModbus 移植层内部钩子（portserial.c 实现，勿直接调用） */
void Modbus_FeedRxByte(uint8_t byte);
void Modbus_TxReady(void);

#endif // !__USART_H__
/****************************End*****************************/
