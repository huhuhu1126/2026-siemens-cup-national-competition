#ifndef __PARAM_H
#define __PARAM_H

#include "HeaderFiles.h"

#define PARAM_MAGIC  0x55AA55AA
#define PARAM_ADDR   0x000000

typedef struct
{
    uint16_t device_id;
    uint8_t baudrate;
    uint8_t comm_mode;
    uint8_t comm_data_bits;
    uint8_t comm_stop_bits;
    uint8_t comm_parity;

    float ch0_ratio;
    float ch1_ratio;
    float ch2_ratio;

    float ch0_threshold;
    float ch1_threshold;
    float ch2_threshold;

    uint8_t alarm_enable;
    uint8_t fw_version[4];

    uint32_t magic;
} param_t;

void Param_Init(void);
void Param_SetDefault(void);
void Param_Save(void);
void Param_Load(void);

uint16_t Param_GetDeviceID(void);
void Param_SetDeviceID(uint16_t id);

uint8_t Param_GetBaudrate(void);
void Param_SetBaudrate(uint8_t baudrate);

float Param_GetCH0Ratio(void);
float Param_GetCH1Ratio(void);
float Param_GetCH2Ratio(void);
void Param_SetCH0Ratio(float ratio);
void Param_SetCH1Ratio(float ratio);
void Param_SetCH2Ratio(float ratio);

float Param_GetCH0Threshold(void);
float Param_GetCH1Threshold(void);
float Param_GetCH2Threshold(void);
void Param_SetCH0Threshold(float threshold);
void Param_SetCH1Threshold(float threshold);
void Param_SetCH2Threshold(float threshold);

uint8_t Param_GetCommMode(void);
void Param_SetCommMode(uint8_t mode);
uint8_t Param_GetCommDataBits(void);
void Param_SetCommDataBits(uint8_t data_bits);
uint8_t Param_GetCommStopBits(void);
void Param_SetCommStopBits(uint8_t stop_bits);
uint8_t Param_GetCommParity(void);
void Param_SetCommParity(uint8_t parity);
void Param_GetFirmwareVersion(uint8_t version[4]);
void Param_SetFirmwareVersion(const uint8_t version[4]);

uint8_t Param_GetAlarmEnable(void);
void Param_SetAlarmEnable(uint8_t enable);

#endif
