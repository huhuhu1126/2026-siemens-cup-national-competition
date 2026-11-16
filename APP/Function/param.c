#include "param.h"

static param_t g_param;

void Param_Init(void)
{
    Param_Load();
}
//初始值设定
void Param_SetDefault(void)
{
    g_param.device_id = 0x0001;

    g_param.baudrate = 0x13;
    g_param.comm_mode = 1;   /* 1 = normal Modbus mode */
    g_param.comm_data_bits = 1; /* 0=7bit, 1=8bit */
    g_param.comm_stop_bits = 0; /* 0=1 stop, 1=2 stop */
    g_param.comm_parity = 0;    /* 0=none, 1=odd, 2=even */

    g_param.ch0_ratio = 1.0f;
    g_param.ch1_ratio = 1.0f;
    g_param.ch2_ratio = 1.0f;

    g_param.ch0_threshold = 3000.0f;
    g_param.ch1_threshold = 3000.0f;
    g_param.ch2_threshold = 3000.0f;

    g_param.alarm_enable = 0;
    g_param.fw_version[0] = 20;
    g_param.fw_version[1] = 1;
    g_param.fw_version[2] = 0;
    g_param.fw_version[3] = 0;

    g_param.magic = PARAM_MAGIC;
}

param_t *Param_GetHandle(void)
{
    return &g_param;
}

uint16_t Param_GetDeviceID(void)
{
    return g_param.device_id;
}

void Param_SetDeviceID(uint16_t id)
{
    if(id >= 0x0001 && id <= 0xFFFE)
    {
        g_param.device_id = id;
				Param_Save();
    }
}

uint8_t Param_GetBaudrate(void)
{
    return g_param.baudrate;
}

void Param_SetBaudrate(uint8_t baudrate)
{
    g_param.baudrate = baudrate;
		Param_Save();
}

float Param_GetCH0Ratio(void)
{
    return g_param.ch0_ratio;
}

float Param_GetCH1Ratio(void)
{
    return g_param.ch1_ratio;
}

float Param_GetCH2Ratio(void)
{
    return g_param.ch2_ratio;
}

void Param_SetCH0Ratio(float ratio)
{
    g_param.ch0_ratio = ratio;
		Param_Save();
}

void Param_SetCH1Ratio(float ratio)
{
    g_param.ch1_ratio = ratio;
		Param_Save();
}

void Param_SetCH2Ratio(float ratio)
{
    g_param.ch2_ratio = ratio;
    Param_Save();
}

float Param_GetCH0Threshold(void)
{
    return g_param.ch0_threshold;
}

float Param_GetCH1Threshold(void)
{
    return g_param.ch1_threshold;
}

float Param_GetCH2Threshold(void)
{
    return g_param.ch2_threshold;
}



void Param_SetCH0Threshold(float threshold)
{
    g_param.ch0_threshold = threshold;
		Param_Save();
}

void Param_SetCH1Threshold(float threshold)
{
    g_param.ch1_threshold = threshold;
	  Param_Save();
}

void Param_SetCH2Threshold(float threshold)
{
    g_param.ch2_threshold = threshold;
    Param_Save();
}

uint8_t Param_GetCommMode(void)
{
    return g_param.comm_mode;
}

void Param_SetCommMode(uint8_t mode)
{
    g_param.comm_mode = mode ? 1 : 0;
    Param_Save();
}

uint8_t Param_GetCommDataBits(void)
{
    return g_param.comm_data_bits;
}

void Param_SetCommDataBits(uint8_t data_bits)
{
    g_param.comm_data_bits = data_bits ? 1 : 0;
    Param_Save();
}

uint8_t Param_GetCommStopBits(void)
{
    return g_param.comm_stop_bits;
}

void Param_SetCommStopBits(uint8_t stop_bits)
{
    g_param.comm_stop_bits = stop_bits ? 1 : 0;
    Param_Save();
}

uint8_t Param_GetCommParity(void)
{
    return g_param.comm_parity;
}

void Param_SetCommParity(uint8_t parity)
{
    g_param.comm_parity = (parity <= 2) ? parity : 0;
    Param_Save();
}

void Param_GetFirmwareVersion(uint8_t version[4])
{
    uint8_t i;

    if (version == NULL)
    {
        return;
    }
    for (i = 0; i < 4; i++)
    {
        version[i] = g_param.fw_version[i];
    }
}

void Param_SetFirmwareVersion(const uint8_t version[4])
{
    uint8_t i;
    uint8_t changed = 0;

    if (version == NULL)
    {
        return;
    }
    for (i = 0; i < 4; i++)
    {
        if (g_param.fw_version[i] != version[i])
        {
            changed = 1;
            g_param.fw_version[i] = version[i];
        }
    }
    if (changed)
    {
        Param_Save();
    }
}

void Param_Save(void)
{
    spi_flash_sector_erase(PARAM_ADDR);

    spi_flash_buffer_write(
        (uint8_t *)&g_param,
        PARAM_ADDR,
        sizeof(param_t));
}

void Param_Load(void)
{
    spi_flash_buffer_read(
        (uint8_t *)&g_param,
        PARAM_ADDR,
        sizeof(param_t));

    if(g_param.magic != PARAM_MAGIC)
    {
        Param_SetDefault();
        Param_Save();
    }
}
uint8_t Param_GetAlarmEnable(void)
{
    return g_param.alarm_enable;
}

void Param_SetAlarmEnable(uint8_t enable)
{
    g_param.alarm_enable = enable ? 1 : 0;
    Param_Save();
}
