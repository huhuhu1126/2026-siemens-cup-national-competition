#include "sample.h"


extern uint16_t adc_value;


static uint16_t g_dac_value = 0;

void Sample_Init(void)
{
    g_dac_value = 2048;
#ifndef USE_MODBUS
    dac_proc(g_dac_value);
#endif
}
float Sample_GetCH0(void)
{
    return g_ad3344_ain0_v * Param_GetCH0Ratio();
}

float Sample_GetCH1(void)
{
    return g_ad3344_ain2_v * Param_GetCH1Ratio();
}

//extern volatile uint16_t ad3344_cfg_back;

float Sample_GetCH2(void)
{
    float current = g_ad3344_ain1_i;

    if (current < 4.0f)
    {
        current = 4.0f;
    }
    return (current - 4.0f) * Param_GetCH2Ratio();
}

/* CH2/PT100 reserved: PT100 removed for national final. */
void Sample_SetCH2Enabled(uint8_t enable)
{
    (void)enable;
}

float Sample_GetCH2Temperature(void)
{
    return Sample_GetCH2();   /* reserved */
}

void Sample_SetCH0Ratio(float ratio)
{
    Param_SetCH0Ratio(ratio);
}

void Sample_SetCH1Ratio(float ratio)
{
    Param_SetCH1Ratio(ratio);
}

float Sample_GetCH0Ratio(void)
{
    return Param_GetCH0Ratio();
}

float Sample_GetCH1Ratio(void)
{
    return Param_GetCH1Ratio();
}


void Sample_SetDacValue(uint16_t value)
{
    if (value > 4095)
    {
        value = 4095;
    }

    g_dac_value = value;
#ifndef USE_MODBUS
    dac_proc(g_dac_value);
#endif
}

uint16_t Sample_GetDacValue(void)
{
    return g_dac_value;
}
