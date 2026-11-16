
#ifndef __FILE_OP_H__
#define __FILE_OP_H__

#include "HeaderFiles.h"
#include "ff.h"

#ifndef TF_LOG_DEFAULT_ENABLE
#define TF_LOG_DEFAULT_ENABLE 1
#endif

uint8_t FileOp_Init(void);

uint8_t FileOp_DumpToSerial(const char *filename);

uint8_t FileOp_IsReady(void);

void FileOp_LogStart(void);
void FileOp_LogStop(void);
uint8_t FileOp_LogIsEnabled(void);

uint8_t FileOp_AppendLine(const char *filename, const char *line);

uint8_t FileOp_LogSample(uint32_t timestamp, float ain0, float ain1, float ain2);

uint8_t Config_WriteToTF(void);

uint8_t FileOp_Test(void);

uint8_t FileOp_Delete(const char *filename);

#endif // !__FILE_OP_H__
