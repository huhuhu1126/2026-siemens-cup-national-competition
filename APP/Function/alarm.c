#include "alarm.h"

static alarm_record_t g_alarm_records[ALARM_MAX_RECORDS];
static uint8_t g_alarm_count = 0;
static uint8_t g_alarm_active_report = 0;

extern void Protocol_SendAlarm(uint8_t channel,float threshold,float value);
extern uint32_t Protocol_GetUnixTime(void);
extern void Protocol_FormatTime(uint32_t unix_sec, char *out, uint8_t len);

void Alarm_Init(void)
{
    g_alarm_count = 0;
		g_alarm_active_report = 0;
}

static void Alarm_AddRecord(uint8_t channel, float threshold, float value)
{
    uint8_t i;

    // 后移，最新记录放到 0
    for(i = ALARM_MAX_RECORDS - 1; i > 0; i--)
    {
        g_alarm_records[i] = g_alarm_records[i - 1];
    }

    g_alarm_records[0].timestamp = Protocol_GetUnixTime();
    g_alarm_records[0].channel = channel;
    g_alarm_records[0].threshold = threshold;
    g_alarm_records[0].value = value;

    if(g_alarm_count < ALARM_MAX_RECORDS)
    {
        g_alarm_count++;
    }
}

/* 赛题 I-02：超阈值时打印纯文本告警 "YYYY-MM-DD HH:MM:SS | CHx | 阈值 | 实际值"。
 * 与 Protocol_SendAlarm 协议帧并存——文本供人眼/日志，协议帧供上位机解析。*/
static void Alarm_PrintText(uint8_t channel, float threshold, float value)
{
    char timebuf[24];
    char line[80];
    const char *ch_str = (channel == 0) ? "CH0" : ((channel == 1) ? "CH1" : "CH2");

    Protocol_FormatTime(Protocol_GetUnixTime(), timebuf, sizeof(timebuf));
    sprintf(line, "%s | %s | %.2f | %.2f\r\n", timebuf, ch_str,
            (double)threshold, (double)value);
    printf_485((uint8_t *)line);
}

void Alarm_Task(void)
{
    float ch0;
    float ch1;
    float ch2;
    float th0 = Param_GetCH0Threshold();
    float th1 = Param_GetCH1Threshold();
    float th2 = Param_GetCH2Threshold();

    static uint8_t ch0_alarm_old = 0;
    static uint8_t ch1_alarm_old = 0;
    static uint8_t ch2_alarm_old = 0;

    uint8_t ch0_alarm_now;
    uint8_t ch1_alarm_now;
    uint8_t ch2_alarm_now;

    ch0 = Sample_GetCH0();
    ch1 = Sample_GetCH1();
    ch2 = Sample_GetCH2();

    ch0_alarm_now = (ch0 > th0) ? 1 : 0;
    ch1_alarm_now = (ch1 > th1) ? 1 : 0;
    ch2_alarm_now = (ch2 > th2) ? 1 : 0;

    // 只在从未超阈值 超阈值时记录，避免每轮疯狂写记录
		if(ch0_alarm_now && !ch0_alarm_old)
		{
				Alarm_AddRecord(0, th0, ch0);

				if(Alarm_GetActiveReport())
				{
						Protocol_SendAlarm(0,th0,ch0);
						Alarm_PrintText(0, th0, ch0);   /* 赛题I-02：纯文本告警 */
				}
		}

		if(ch1_alarm_now && !ch1_alarm_old)
		{
				Alarm_AddRecord(1, th1, ch1);

				if(Alarm_GetActiveReport())
				{
						Protocol_SendAlarm(1,th1,ch1);
						Alarm_PrintText(1, th1, ch1);   /* 赛题I-02：纯文本告警 */
				}
		}

		if(ch2_alarm_now && !ch2_alarm_old)
		{
				Alarm_AddRecord(2, th2, ch2);

				if(Alarm_GetActiveReport())
				{
						Protocol_SendAlarm(2, th2, ch2);
						Alarm_PrintText(2, th2, ch2);
				}
		}

    ch0_alarm_old = ch0_alarm_now;
    ch1_alarm_old = ch1_alarm_now;
    ch2_alarm_old = ch2_alarm_now;
}

uint8_t Alarm_GetRecordCount(void)
{
    return g_alarm_count;
}

alarm_record_t *Alarm_GetRecord(uint8_t index)
{
    if(index >= g_alarm_count)
    {
        return NULL;
    }

    return &g_alarm_records[index];
}

void Alarm_Clear(void)
{
    g_alarm_count = 0;
}
void Alarm_SetActiveReport(uint8_t enable)
{
    g_alarm_active_report = enable ? 1 : 0;
}

uint8_t Alarm_GetActiveReport(void)
{
    return g_alarm_active_report;
}

/* 告警记录 Flash 持久化（赛题 2.4 第5条）——预留空桩。
 * 当前默认不启用：初赛告警频繁擦写 SPI Flash 影响寿命，且 Param 已占用 0 扇区。
 * 启用方法：在 Alarm_AddRecord / Alarm_Clear 末尾调 Alarm_SaveToFlash()，
 *           System_Init 的 Alarm_Init 后调 Alarm_LoadFromFlash()。
 * 实现要点：ALARM_STORE_ADDR(0x001000) 为独立扇区，需先擦后写；
 *           加 magic 校验防首次上电读到脏数据，参考 param.c 的 Param_Load。*/
void Alarm_SaveToFlash(void)
{
    /* TODO: spi_flash_sector_erase(ALARM_STORE_ADDR);
     *       spi_flash_buffer_write((uint8_t *)g_alarm_records, ALARM_STORE_ADDR,
     *                             sizeof(g_alarm_records) + sizeof(g_alarm_count)); */
}

void Alarm_LoadFromFlash(void)
{
    /* TODO: spi_flash_buffer_read(...);
     *       magic 校验失败则忽略，保持 RAM 初值。 */
}

