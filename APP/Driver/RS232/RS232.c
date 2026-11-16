/************************************************************
 * 版权：2025CIMC Copyright。
 * 文件：usart.c
 * 作者: Jialei Zhao
 * 平台: 2025CIMC IHD-V04
 * 版本: Jialei Zhao     2025/12/30     V0.01    original
************************************************************/


/************************* 头文件 *************************/

#include "RS232.h"

/************************* 宏定义 *************************/


/************************ 变量定义 ************************/
 //! 接收数据的缓冲区
uint8_t recv_buf_232[128] = { 0 };
uint8_t recv_len_232 = 0;
//! 接收数据的数组
uint8_t recv_real_buf_232[128] = { 0 };
uint8_t recv_real_len_232 = 0;
//! 接收数据的标记位
uint8_t recv_flag_232 = 0;

/************************ 函数定义 ************************/



/************************************************************
 * Function :       usart_init
 * Comment  :       用于初始化USART0
 * Parameter:       null
 * Return   :       null
 * Author   :       Jialei Zhao
 * Date     :       2025-12-30 V0.1 original
************************************************************/
void usart_init_232(void)
{
	//! 首先开启对应的中断处理函数     
	nvic_irq_enable(USART1_IRQn , 3 , 0);

	//! 使能USART时钟
	rcu_periph_clock_enable(USART1_RCU);
	rcu_periph_clock_enable(USART1_PIN_RCU);


	// 对TX配置成为复用模式
	gpio_af_set(USART1_PORT , GPIO_AF_7 , USART1_TX_Pin);

	// 设置GPIO引脚模式
	gpio_mode_set(USART1_PORT , GPIO_MODE_AF , GPIO_PUPD_NONE , USART1_TX_Pin);
	// 设置GPIO引脚参数
	gpio_output_options_set(USART1_PORT , GPIO_OTYPE_PP , GPIO_OSPEED_50MHZ , USART1_TX_Pin);


	// 对TX配置成为复用模式
	gpio_af_set(USART1_PORT , GPIO_AF_7 , USART1_RX_Pin);

	// 设置GPIO引脚模式
	gpio_mode_set(USART1_PORT , GPIO_MODE_AF , GPIO_PUPD_NONE , USART1_RX_Pin);
	// 设置GPIO引脚参数
	gpio_output_options_set(USART1_PORT , GPIO_OTYPE_PP , GPIO_OSPEED_50MHZ , USART1_RX_Pin);

	// 配置USART
	usart_deinit(USART_1);
	usart_baudrate_set(USART_1 , 115200U);
	usart_receive_config(USART_1 , USART_RECEIVE_ENABLE);
	usart_transmit_config(USART_1 , USART_TRANSMIT_ENABLE);
	usart_enable(USART_1);

	//! 启动串口中断
	usart_interrupt_enable(USART_1 , USART_INT_RBNE);	//接收缓冲区非空中断
	usart_interrupt_enable(USART_1 , USART_INT_IDLE);	//空闲中断

}

//int fputc(int ch , FILE* f)
//{
//	usart_data_transmit(USART_1 , (uint8_t)ch);
//	while (usart_flag_get(USART_1 , USART_FLAG_TBE) == RESET);
//	return ch;
//}

/************************************************************
 * Function :       usart_recv_buf
 * Comment  :       用于处理USART0接收缓冲区数据
 * Parameter:       null
 * Return   :       null
 * Author   :       Jialei Zhao
 * Date     :       2025-12-30 V0.1 original
************************************************************/
void usart_recv_buf_232(void)
{
	if (recv_flag_232)
	{
		printf("232_RX : ok \r\nrecv data : %s  len : %d\r\n" , recv_real_buf_232 , recv_real_len_232);

		memset(recv_real_buf_232 , 0 , recv_real_len_232);
		
		recv_real_len_232 = 0;
		
		recv_flag_232 = 0;
	}
}

/************************************************************
 * Function :       USART1_IRQHandler
 * Comment  :       用于处理USART0中断
 * Parameter:       null
 * Return   :       null
 * Author   :       Jialei Zhao
 * Date     :       2025-12-30 V0.1 original
************************************************************/
//void USART1_IRQHandler(void)
//{
//	// 接收缓冲区非空中断 ， 则就进行缓冲区的数据读取 ， 后存放在缓冲区中
//	if (usart_interrupt_flag_get(USART_1 , USART_INT_FLAG_RBNE) != RESET)
//	{
//		recv_buf_232[recv_len_232++] = usart_data_receive(USART_1);
//	}
//	// 进行不定长数据的接收
//	if (usart_interrupt_flag_get(USART_1 , USART_INT_FLAG_IDLE) != RESET)
//	{
//		//清除IDLE中断标志位
//		usart_data_receive(USART_1);
//		if (recv_len_232 != 0)
//		{
//			memcpy(recv_real_buf_232 , recv_buf_232 , recv_len_232);
//			recv_real_len_232 = recv_len_232;
//			recv_len_232 = 0;
//			recv_flag_232 = 1;
//		}
//	}
//}

/****************************End*****************************/
