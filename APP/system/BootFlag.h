#ifndef __BOOTFLAG_H
#define __BOOTFLAG_H

#include "HeaderFiles.h"

#define BOOT_FLAG_VALUE  0xA55A5AA5U

void BootFlag_Set(void);
uint8_t BootFlag_IsSet(void);
void BootFlag_Clear(void);

#endif
