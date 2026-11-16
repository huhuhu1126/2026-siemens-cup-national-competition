#include "BootFlag.h"

void BootFlag_Set(void)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();

    RTC_BKP0 = BOOT_FLAG_VALUE;
}

uint8_t BootFlag_IsSet(void)
{
    uint32_t value;

    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();

    value = RTC_BKP0;

    if(value == BOOT_FLAG_VALUE)
    {
        return 1;
    }

    return 0;
}

void BootFlag_Clear(void)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();

    RTC_BKP0 = 0x00000000U;
}
