/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：Headerfiles.h
 * 作者: Lingyu Meng
 * 平台: 2025 CIMC IHD V04
 * 版本: Lingyu Meng     2023/2/16     V0.01    original
************************************************************/

#ifndef __HEADERFILES_H
#define __HEADERFILES_H

/************************* 头文件 *************************/

#include "gd32f4xx.h"
#include "gd32f4xx_libopt.h"
#include "systick.h"
#include <stdio.h>
#include "stdarg.h"
#include <stdint.h>
#include "string.h"
#include "Function.h"     // 执行函数
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>


#include "LED.h"
#include "KEY.h"
#include "dma.h"
#include "usart.h"
#include "timer.h"

#include "RS485.h"
#include "ADC.h"
#include "dac.h"
#include "RTC.h"
#include "oled.h"
#include "oled_app.h"
#include "SPI_FLASH.h"
#include "flash.h"

#include "sample.h"
#include "param.h"
#include "alarm.h"
#include "report.h"
#include "sleep.h"
#include "AD3344.h"
#include "file_op.h"

#include "protocol.h"
#include "crc16.h"

/* Modbus 从站协议栈（国赛现场测评使用 RS485 + Modbus RTU） */
#include "mb.h"
#include "port.h"

extern uint16_t adc_value;


#endif

/****************************End*****************************/

