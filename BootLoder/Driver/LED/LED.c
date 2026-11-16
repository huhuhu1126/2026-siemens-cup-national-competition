/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：led.c
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/

/************************* 头文件 *************************/

#include "LED.h"

/************************ 全局变量定义 ************************/


/************************************************************ 
 * Function :       LED_Init
 * Comment  :       用于初始化LED端口
 * Parameter:       null
 * Return   :       null
 * Author   :       Lingyu Meng
 * Date     :       2025-02-30 V0.1 original
************************************************************/

void LED_Init(void)
{
	
	rcu_periph_clock_enable(RCU_GPIOA);    // 初始化GPIO_A总线时钟
	rcu_periph_clock_enable(RCU_GPIOC);    // 初始化GPIO_A总线时钟
	
	//初始化LED1端口
	gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_0);   			// GPIO模式设置为输出
  gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_0);   // 输出参数设置
	gpio_bit_reset(GPIOA, GPIO_PIN_0);  											// 引脚初始电平为低电平
	
	//初始化LED2~4端口（批量初始化端口）
	gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7);   			// GPIO模式设置为输出
  gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7);     // 输出参数设置
	gpio_bit_reset(GPIOA, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7);  										     	// 引脚初始电平为低电平
	
	//初始化LED5~6端口（批量初始化端口）
	gpio_mode_set(GPIOC, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_4|GPIO_PIN_5);   			// GPIO模式设置为输出
  gpio_output_options_set(GPIOC, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_4|GPIO_PIN_5);     // 输出参数设置
	gpio_bit_reset(GPIOC, GPIO_PIN_4|GPIO_PIN_5);  										     	// 引脚初始电平为低电平
}

//流水灯
void LED_test(void)
{
	for(uint8_t i = 0; i < 6; i++)
	{
		if(i == 0)LED1_ON();
		else LED1_OFF();
		
		if(i == 1)LED2_ON();
		else LED2_OFF();
		
		if(i == 2)LED3_ON();
		else LED3_OFF();
		
		if(i == 3)LED4_ON();
		else LED4_OFF();
		
		if(i == 4)LED5_ON();
		else LED5_OFF();
		
		if(i == 5)LED6_ON();
		else LED6_OFF();
		
		delay_1ms(500);
	}
}


/****************************End*****************************/

