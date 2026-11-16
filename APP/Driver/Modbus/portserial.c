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

/* ----------------------- Platform includes ----------------------------------*/
#include "port.h"

 /* ----------------------- Modbus includes ----------------------------------*/
#include "mb.h"
#include "mbport.h"

#include "RS485.h"

/* ----------------------- static functions ---------------------------------*/
static void prvvUARTTxReadyISR(void);
static void prvvUARTRxISR(void);

/* 单字节接收交接（ISR 读出字节后交给 FreeModbus 状态机再取出） */
static volatile uint8_t s_mb_rx_byte;
static volatile uint8_t s_mb_rx_ready = 0;


BOOL xMBPortSerialInit(UCHAR ucPort, ULONG ulBaudRate, UCHAR ucDataBits, eMBParity eParity)
{
	/* usart_init_485() 内部已按 Param_GetBaudrate() 经 RS485_GetBaudrateValue()
	 * 完成波特率设置。Function.c 调用 eMBInit 时传入的 ulBaudRate 也是同一个
	 * RS485_GetBaudrateValue() 的结果，两者天然一致，此处无需再次 set。
	 * 之前重复调用 usart_baudrate_set(USART, ulBaudRate) 在默认 19200 下虽
	 * 凑巧能跑，但属于冗余覆盖，已移除以保证波特率单一来源。 */
	(void)ucPort;
	(void)ulBaudRate;
	(void)ucDataBits;
	(void)eParity;
	usart_init_485();
	return TRUE;
}

/* ----------------------- Start implementation -----------------------------*/

/* 接收/发送窗口由 RS485.c 的统一中断统一管理：
 *   xTxEnable=TRUE  -> RS485_TxBegin()  武装 Modbus 发送窗口
 *   xRxEnable=TRUE  -> RS485_TxEnd()    解除武装/切回接收
 * DE 方向与 TBE/TC 链均在 RS485.c 内完成，这里只做标志切换，
 * 避免在中断里忙等 TC（原实现会在 ISR 内阻塞）。 */
void vMBPortSerialEnable(BOOL xRxEnable, BOOL xTxEnable)
{
	if (xTxEnable == TRUE)
	{
		RS485_TxBegin();
	}

	if (xRxEnable == TRUE)
	{
		RS485_TxEnd();
	}
}

/* 发送一字节：进入统一发送队列（自定义协议帧与 Modbus 应答互斥排队） */
BOOL xMBPortSerialPutByte(CHAR ucByte)
{
	return RS485_TxEnqueueByte((uint8_t)ucByte) ? TRUE : FALSE;
}

/* 取回 ISR 已读出并交给 FreeModbus 的接收字节 */
BOOL xMBPortSerialGetByte(CHAR* pucByte)
{
	if (s_mb_rx_ready)
	{
		*pucByte = (CHAR)s_mb_rx_byte;
		s_mb_rx_ready = 0;
		return TRUE;
	}
	return FALSE;
}

/* ----------------------- ISR hooks (called by RS485.c) ---------------------*/

/* RS485.c 统一 ISR 读出 RX 字节后调用：字节交给 FreeModbus 接收状态机 */
void Modbus_FeedRxByte(uint8_t byte)
{
	s_mb_rx_byte = byte;
	s_mb_rx_ready = 1;
	prvvUARTRxISR();
}

/* RS485.c 统一 ISR 在发送队列空且 Modbus 应答未结束时调用：
 * 驱动 FreeModbus 发送状态机产生下一个字节 */
void Modbus_TxReady(void)
{
	prvvUARTTxReadyISR();
}

/* Create an interrupt handler for the transmit buffer empty interrupt
 * (or an equivalent) for your target processor. This function should then
 * call pxMBFrameCBTransmitterEmpty( ) which tells the protocol stack that
 * a new character can be sent. The protocol stack will then call
 * xMBPortSerialPutByte( ) to send the character.
 */
static void prvvUARTTxReadyISR(void)
{
	pxMBFrameCBTransmitterEmpty();
}

/* Create an interrupt handler for the receive interrupt for your target
 * processor. This function should then call pxMBFrameCBByteReceived( ). The
 * protocol stack will then call xMBPortSerialGetByte( ) to retrieve the
 * character.
 */
static void prvvUARTRxISR(void)
{
	pxMBFrameCBByteReceived();
}

/* USART1_IRQHandler 已统一在 RS485.c 中实现（单口双协议共存）。
 * 请勿在本文件再次定义，否则链接报 L6200E multiply defined。 */

