#ifndef __PROTOCOL_H
#define __PROTOCOL_H

#include "HeaderFiles.h"

#define PROTOCOL_RX_MAX_LEN      300
#define PROTOCOL_BIN_MAX_LEN     150
#define CMD_ENTER_BOOTLOADER 0x03FF

void Protocol_SendFrame(uint16_t dev_id,uint8_t frame_type,uint16_t cmd,uint8_t *data,uint8_t len);
void Protocol_SendError(void);

void Protocol_1msTick(void);
void Protocol_SendHeartbeat(void);
uint8_t Protocol_BootIsReceiving(void);

void Protocol_Task(void);

#endif
