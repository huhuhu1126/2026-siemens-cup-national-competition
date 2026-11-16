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

extern uint8_t recv_real_buf_485[512];
extern volatile uint16_t recv_real_len_485;
extern volatile uint8_t recv_flag_485;
/************************ 变量定义 ************************/


/************************ 函数定义 ************************/

void usart_init_485(void);
void printf_485(uint8_t* str);
void usart_recv_buf_485(void);

#endif // !__USART_H__
/****************************End*****************************/
