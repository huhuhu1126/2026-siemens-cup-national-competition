/************************************************************
 * 版权：2025CIMC Copyright。
 * 文件：RTC.c
 * 作者: Qiao Qin @ GigaDevice
 * 平台: 2025CIMC IHD-V04
 * 版本: Qiao Qin     2025/4/20     V0.01    original
 ************************************************************/

#include "RTC.h"


#define RTC_CLOCK_SOURCE_LXTAL // 配置RTC时钟源
// #define RTC_CLOCK_SOURCE_IRC32K
#define BKP_VALUE 0x32F0

rtc_parameter_struct rtc_initpara;
rtc_alarm_struct rtc_alarm;
__IO uint32_t prescaler_a = 0, prescaler_s = 0;
uint32_t RTCSRC_FLAG = 0;


void RTC_Init(void)
{
    /* enable PMU clock */
    rcu_periph_clock_enable(RCU_PMU);
    /* enable the access of the RTC registers */
    pmu_backup_write_enable();

    rtc_pre_config();
	
		rtc_setup();
}


void rtc_pre_config(void)
{
#if defined(RTC_CLOCK_SOURCE_IRC32K)
    rcu_osci_on(RCU_IRC32K);
    rcu_osci_stab_wait(RCU_IRC32K);
    rcu_rtc_clock_config(RCU_RTCSRC_IRC32K);

    prescaler_s = 0x13F;
    prescaler_a = 0x63;
#elif defined(RTC_CLOCK_SOURCE_LXTAL)
    rcu_osci_on(RCU_LXTAL);
    rcu_osci_stab_wait(RCU_LXTAL);
    rcu_rtc_clock_config(RCU_RTCSRC_LXTAL);

    prescaler_s = 0xFF;
    prescaler_a = 0x7F;
#else
#error RTC clock source should be defined.
#endif /* RTC_CLOCK_SOURCE_IRC32K */

    rcu_periph_clock_enable(RCU_RTC);
    rtc_register_sync_wait();
}


void rtc_setup(void)
{
    /* setup RTC time value */
    uint32_t tmp_year = 26, tmp_month=04 , tmp_day = 17;
    uint32_t tmp_hh = 23, tmp_mm = 59, tmp_ss = 49;

    rtc_initpara.factor_asyn = prescaler_a;
    rtc_initpara.factor_syn = prescaler_s;
    rtc_initpara.year = 0x16;
    rtc_initpara.day_of_week = RTC_SATURDAY;
    rtc_initpara.month = RTC_APR;
    rtc_initpara.date = 0x30;
    rtc_initpara.display_format = RTC_24HOUR;
    rtc_initpara.am_pm = RTC_AM;

		rtc_initpara.year = ((tmp_year / 10) << 4) + (tmp_year % 10);
		rtc_initpara.month = ((tmp_month / 10) << 4) + (tmp_month % 10);
		rtc_initpara.date = ((tmp_day / 10) << 4) + (tmp_day % 10);
		rtc_initpara.hour = ((tmp_hh / 10) << 4) + (tmp_hh % 10);                                                         
    rtc_initpara.minute = ((tmp_mm / 10) << 4) + (tmp_mm % 10);                                                          
    rtc_initpara.second = ((tmp_ss / 10) << 4) + (tmp_ss % 10);
	
		rtc_init(&rtc_initpara);
		

}


void rtc_show_time(void)
{
    rtc_current_time_get(&rtc_initpara);

    printf("Current time: 20%0.2x-%0.2x-%0.2x",
           rtc_initpara.year, rtc_initpara.month, rtc_initpara.date);

    printf(" : %0.2x:%0.2x:%0.2x \r\n",
           rtc_initpara.hour, rtc_initpara.minute, rtc_initpara.second);
}


// 十进制转BCD (仅适用于0~99)
uint8_t dec_to_bcd(uint8_t dec)
{
    return ((dec / 10) << 4) | (dec % 10);
}

// BCD转十进制
uint8_t bcd_to_dec(uint8_t bcd)
{
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}
