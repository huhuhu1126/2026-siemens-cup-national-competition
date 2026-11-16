#include "sleep.h"
extern uint8_t dec_to_bcd(uint8_t dec);
extern uint8_t bcd_to_dec(uint8_t bcd);

static void Sleep_RCU_Config_AfterWakeup(void)
{
    rcu_deinit();

    rcu_osci_on(RCU_HXTAL);
    rcu_osci_stab_wait(RCU_HXTAL);

    rcu_system_clock_source_config(RCU_CKSYSSRC_HXTAL);

    SystemCoreClockUpdate();
}

void APP_EnterDeepSleep10s_RTC(void)
{
    rtc_parameter_struct rtc_now;
    // RTC Alarm 配置 10 秒后唤醒
    rtc_alarm_struct rtc_alarm;	
		uint8_t sec_dec;
		uint8_t alarm_sec_dec;	
    rtc_current_time_get(&rtc_now);  // 获取当前时间

    Report_Stop();
    APP_SetState(APP_STATE_IDLE);

    OLED_Clear();
    olde_printf(0, 0, "2026812995");
    olde_printf(0, 16, "IDLE       ");
    OLED_Refresh();

    LED1_OFF();

    delay_1ms(100);


    rtc_alarm.alarm_mask = RTC_ALARM_DATE_MASK | RTC_ALARM_HOUR_MASK | RTC_ALARM_MINUTE_MASK;

		rtc_alarm_disable(RTC_ALARM0);

		sec_dec = bcd_to_dec(rtc_now.second);
		alarm_sec_dec = (sec_dec + 10) % 60;

		rtc_alarm.alarm_mask =
				RTC_ALARM_DATE_MASK |
				RTC_ALARM_HOUR_MASK |
				RTC_ALARM_MINUTE_MASK;

		rtc_alarm.weekday_or_date = RTC_ALARM_DATE_SELECTED;
		rtc_alarm.alarm_day = rtc_now.date;
		rtc_alarm.am_pm = rtc_now.am_pm;
		rtc_alarm.alarm_hour = rtc_now.hour;
		rtc_alarm.alarm_minute = rtc_now.minute;
		rtc_alarm.alarm_second = dec_to_bcd(alarm_sec_dec);

		rtc_alarm_config(RTC_ALARM0, &rtc_alarm);
				
		rtc_flag_clear(RTC_FLAG_ALRM0);
		exti_interrupt_flag_clear(EXTI_17);

		exti_init(EXTI_17, EXTI_INTERRUPT, EXTI_TRIG_RISING);
		exti_interrupt_enable(EXTI_17);

		nvic_irq_enable(RTC_Alarm_IRQn, 2, 0);

		rtc_interrupt_enable(RTC_INT_ALARM0);
		rtc_alarm_enable(RTC_ALARM0);
		
		
		

    rtc_flag_clear(RTC_FLAG_ALRM0);
    exti_flag_clear(EXTI_17);

    rtc_interrupt_enable(RTC_INT_ALARM0);
    rtc_alarm_enable(RTC_ALARM0);

    exti_init(EXTI_17, EXTI_INTERRUPT, EXTI_TRIG_RISING);
    exti_interrupt_enable(EXTI_17);
    nvic_irq_enable(RTC_Alarm_IRQn, 2, 0);

    rcu_periph_clock_enable(RCU_PMU);

    pmu_to_deepsleepmode(PMU_LDO_LOWPOWER, PMU_LOWDRIVER_ENABLE, WFI_CMD);

		
		
    // 唤醒后继续执行
    Sleep_RCU_Config_AfterWakeup();
    systick_config();

    LED_Init();
    usart_init();
    usart_init_485();
#ifdef USE_MODBUS
    /* 唤醒后完整重启 Modbus 栈：rcu_deinit() 已清掉 TIMER6(t3.5) 定时器配置，
     * Modbus_Start() 会重新执行 eMBInit/eMBEnable，恢复定时器/串口/事件队列，
     * 否则唤醒后 Modbus 将无法正常收帧应答。 */
    Modbus_Start();
#endif
    OLED_Init();

    APP_SetState(APP_STATE_IDLE);

    // OLED显示当前时间
    rtc_current_time_get(&rtc_now); // 唤醒后读取当前时间
    OLED_Clear();
    olde_printf(0, 0, "2026812995");
    OLED_Refresh();

    printf_485((uint8_t *)"instrument wakeup\r\n");
}
