/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：oled.h
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/3/10     V0.02    original
************************************************************/

#ifndef __OLED_APP_H
#define __OLED_APP_H

/************************* 头文件 *************************/

#include "HeaderFiles.h"

//-----------------OLED端口定义---------------- 



void olde_printf(uint8_t x, uint8_t y, const char *format, ...);
void oled_proc(void);

#endif


/****************************End*****************************/

