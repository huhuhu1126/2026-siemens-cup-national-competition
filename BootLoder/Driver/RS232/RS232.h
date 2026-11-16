/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：usart.h
 * 作者: Jialei Zhao
 * 平台: 2025CIMC IHD-V04
 * 版本: Jialei Zhao     2025/12/30     V0.01    original
************************************************************/
#ifndef __RS232_H__
#define __RS232_H__
/************************* 头文件 *************************/

#include "HeaderFiles.h"


/************************* 宏定义 *************************/
#define USART1_PORT GPIOA
#define USART_1 USART1
#define USART1_TX_Pin GPIO_PIN_2
#define USART1_RX_Pin GPIO_PIN_3
#define USART1_RCU RCU_USART1
#define USART1_PIN_RCU RCU_GPIOA

/************************ 变量定义 ************************/


/************************ 函数定义 ************************/

void usart_init_232(void);

void usart_recv_buf_232(void);

#endif // !__USART_H__

/****************************End*****************************/
