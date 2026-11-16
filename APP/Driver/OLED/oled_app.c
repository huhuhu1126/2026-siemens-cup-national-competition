#include "oled_app.h"

void olde_printf(uint8_t x, uint8_t y, const char *format, ...)
{
	char buffer[512]; // 临时存储格式化后的字符串
  va_list arg;      // 处理可变参数
//  int len;          // 最终字符串长度

  va_start(arg, format);
  // 安全地格式化字符串到 buffer
  vsnprintf(buffer, sizeof(buffer), format, arg);
  va_end(arg);

  OLED_ShowString(x, y, (u8 *)buffer, 16);
  
}

void oled_proc(void)
{
	olde_printf(0,0,"2026812995");
	olde_printf(0,16,"IDLE");
	//olde_printf(0,16,"ADC_Value=%.2f",3.3f*((float)adc_value / 4095));
	OLED_Refresh();
}
