#include "BootLoader.h"
#define APP_START_ADDR  0x08011000

typedef void (*pFunction)(void);

void Jump_To_APP(void)
{
	LED1_ON();
delay_1ms(500);
LED1_OFF();
    uint32_t app_stack = *(__IO uint32_t*)APP_START_ADDR;
    uint32_t app_reset = *(__IO uint32_t*)(APP_START_ADDR + 4);
    pFunction app_entry;

	olde_printf(0, 0, "%08X", app_stack);
olde_printf(0, 16, "%08X", app_reset);
OLED_Refresh();
	
    if((app_stack & 0x2FFE0000) != 0x20000000)
    {
        return;
    }

    __disable_irq();

    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    SCB->VTOR = APP_START_ADDR;

    app_entry = (pFunction)app_reset;

    __set_MSP(app_stack);
		__enable_irq();     
    app_entry();
}
