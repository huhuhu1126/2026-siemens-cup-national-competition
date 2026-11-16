#ifndef __PROTOCOL_H
#define __PROTOCOL_H

#include "HeaderFiles.h"

#define PROTOCOL_RX_MAX_LEN      128
#define PROTOCOL_BIN_MAX_LEN     64
#define CMD_ENTER_BOOTLOADER 0x03FF

/* ============================================================
 * 自定义协议帧头帧尾（唯一配置点）
 * 现场修改协议时只需改这里，protocol.c 的组帧/解析与
 * RS485 双协议分流的判断会自动跟随，无需再改其他文件。
 * 注意：帧头帧尾长度必须保持 4 个 ASCII 字符 / 2 个二进制字节，
 * 否则 protocol.c 里最小帧长 26 和总长 13+N 的校验也要同步调整。
 * ============================================================ */
/* ASCII 形式（RS485 线上传输的字符） */
#define PROTOCOL_HEAD_ASCII0     'A'
#define PROTOCOL_HEAD_ASCII1     '5'
#define PROTOCOL_HEAD_ASCII2     'B'
#define PROTOCOL_HEAD_ASCII3     '6'

#define PROTOCOL_TAIL_ASCII0     'B'
#define PROTOCOL_TAIL_ASCII1     '6'
#define PROTOCOL_TAIL_ASCII2     'A'
#define PROTOCOL_TAIL_ASCII3     '5'

/* 二进制形式（ASCII Hex 解码后的字节） */
#define PROTOCOL_HEAD_BIN0       0xA5
#define PROTOCOL_HEAD_BIN1       0xB6

#define PROTOCOL_TAIL_BIN0       0xB6
#define PROTOCOL_TAIL_BIN1       0xA5

void Protocol_SendFrame(uint16_t dev_id,uint8_t frame_type,uint16_t cmd,uint8_t *data,uint8_t len);
void Protocol_SendError(void);

void Protocol_1msTick(void);
void Protocol_SendHeartbeat(void);

/* 告警主动上报（由 alarm.c 周期任务触发，超阈值时发送） */
void Protocol_SendAlarm(uint8_t channel, float threshold, float value);

/* 自动上报帧（由 report.c 定时任务触发，按设定间隔发送采样值） */
void Protocol_SendAutoReport(void);

/* 获取当前 UTC 时间戳（供告警等模块记录事件时间） */
uint32_t Protocol_GetUnixTime(void);

/* UTC 秒转 "YYYY-MM-DD HH:MM:SS" 字符串（gmtime 算法，out 至少 20 字节） */
void Protocol_FormatTime(uint32_t unix_sec, char *out, uint8_t len);

/* OTA 升级预留：置 BootFlag 后复位进 Bootloader（分片接收在 Bootloader 侧） */
void OTA_PrepareForUpdate(void);

void BootFlag_Set(void);
uint8_t BootFlag_IsSet(void);
void BootFlag_Clear(void);

void Protocol_Task(void);

#endif
