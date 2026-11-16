/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：Function.c
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/


/************************* 头文件 *************************/

#include "Function.h"

/************************* 宏定义 *************************/
#define TEAM_ID_STR     "2026812995"
#define APP_START_ADDR  0x08011000

#define RCU_MODIFY_4(__delay)   do{                                     \
                                    volatile uint32_t i, reg;           \
                                    if(0 != __delay){                   \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV2;      \
                                        /* AHB = SYSCLK/2 */            \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV4;      \
                                        /* AHB = SYSCLK/4 */            \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV8;      \
                                        /* AHB = SYSCLK/8 */            \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV16;     \
                                        /* AHB = SYSCLK/16 */           \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                    }                                   \
                                }while(0)
static uint8_t g_boot_upgrade_mode = 0;
																
																
/************************ 变量定义 ************************/

static app_state_t g_app_state = APP_STATE_IDLE;

static volatile uint32_t g_oled_tick = 0;
static volatile uint32_t g_led_tick  = 0;
static volatile uint32_t g_alarm_tick = 0;
static volatile uint32_t g_bl_pro_tick = 0;//上电前十秒显示设备状态
volatile uint8_t g_reset_flag = 0;
																
extern volatile uint16_t g_debug_recv_len;
extern volatile uint8_t g_debug_idle_flag;
/************************ 函数定义 ************************/

void APP_SetState(app_state_t state)
{
    g_app_state = state;
}

app_state_t APP_GetState(void)
{
    return g_app_state;
}

void APP_1msTick(void)
{
    g_oled_tick++;
    g_led_tick++;
		g_alarm_tick++;
		Report_1msTick();
		Protocol_1msTick();
		g_bl_pro_tick++;
}

void APP_OLEDTask(void)
{
    const char *state_str = "IDLE       ";

    if (g_app_state == APP_STATE_AUTO_SAMPLE)
    {
        state_str = "AutoSample";
    }
    else if (g_app_state == APP_STATE_BOOTLOADER)
    {
        state_str = "Bootloader";
    }

    //OLED_Clear();
    olde_printf(0, 0, TEAM_ID_STR);
    olde_printf(0, 16, state_str);
    OLED_Refresh();
}

void APP_LEDTask(void)
{
    static uint8_t led_state = 0;
    app_state_t state = APP_GetState();

    if (state == APP_STATE_AUTO_SAMPLE)
    {
        LED1_ON(); // 常亮
    }
    else if (state == APP_STATE_IDLE)
    {
        led_state = !led_state;
        if (led_state)
            LED1_ON();
        else
            LED1_OFF();
    }
    else if (state == APP_STATE_BOOTLOADER)
    {
        LED1_OFF(); 
    }
}
void APP_EnterDeepSleep(void)
{
    
}
/************************************************************ 
 * Function :       System_Init
 * Comment  :       用于初始化MCU
 * Parameter:       null
 * Return   :       null
 * Author   :       Lingyu Meng
 * Date     :       2025-02-30 V0.1 original
************************************************************/
void System_Init(void)
{
		SCB->VTOR = 0x8000000;
		systick_config();
	
    usart_init();
    spi_flash_init();
		Param_Init();   
		usart_init_485();
	
    //my_dac_init();

    RTC_Init();
    OLED_Init();
    LED_Init();
    KEY_Init();

    delay_1ms(200);

    g_boot_upgrade_mode = BootFlag_IsSet() ? 1 : 0;
    if (g_boot_upgrade_mode)
    {
        BootFlag_Clear();
    }

    olde_printf(0, 0, "2026812995");
    olde_printf(0, 16, "Bootloader");
    OLED_Refresh();
}


void UsrFunction(void)
{
    uint32_t tick = 0;

    if (g_boot_upgrade_mode)
    {
        /* APP 下发过 0x0501：进入维护模式，无限等待升级/回退/退出命令。 */
        while (1)
        {
            Protocol_Task();
            olde_printf(0, 0, "2026812995");
            olde_printf(0, 16, "Bootloader");
            OLED_Refresh();
            delay_1ms(10);
        }
    }

    /* 普通上电：Bootloader 等待 10s，任何命令都不能打断，随后跳转 APP。 */
    while (tick < 10000)
    {
        olde_printf(0, 0, "2026812995");
        olde_printf(0, 16, "Bootloader");
        OLED_Refresh();
        delay_1ms(1);
        tick++;
    }

    Jump_To_APP();

    while (1)
    {
    }
}


void _soft_delay_(uint32_t time)
{
    __IO uint32_t i;

    for (i = 0; i < time * 10; i++)
    {
    }
}

/****************************End*****************************/

