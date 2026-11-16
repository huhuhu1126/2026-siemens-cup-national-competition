#include "alarm.h"

static alarm_record_t g_alarm_records[ALARM_MAX_RECORDS];
static uint8_t g_alarm_count = 0;
static uint8_t g_alarm_active_report = 0;

extern void Protocol_SendAlarm(uint8_t channel,float threshold,float value);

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

    g_alarm_records[0].timestamp = 0;   // 后面接 RTC / g_unix_time
    g_alarm_records[0].channel = channel;
    g_alarm_records[0].threshold = threshold;
    g_alarm_records[0].value = value;

    if(g_alarm_count < ALARM_MAX_RECORDS)
    {
        g_alarm_count++;
    }
}

void Alarm_Task(void)
{
    float ch0 = Sample_GetCH0();
    float ch1 = Sample_GetCH1();

    float th0 = Param_GetCH0Threshold();
    float th1 = Param_GetCH1Threshold();

    static uint8_t ch0_alarm_old = 0;
    static uint8_t ch1_alarm_old = 0;

    uint8_t ch0_alarm_now = (ch0 > th0) ? 1 : 0;
    uint8_t ch1_alarm_now = (ch1 > th1) ? 1 : 0;

    // 只在从未超阈值 -> 超阈值时记录，避免每轮疯狂写记录
		if(ch0_alarm_now && !ch0_alarm_old)
		{
				Alarm_AddRecord(0, th0, ch0);

				if(Alarm_GetActiveReport())
				{
						Protocol_SendAlarm(0,th0,ch0);
				}
		}

		if(ch1_alarm_now && !ch1_alarm_old)
		{
				Alarm_AddRecord(1, th1, ch1);

				if(Alarm_GetActiveReport())
				{
						Protocol_SendAlarm(1,th1,ch1);
				}
		}

    ch0_alarm_old = ch0_alarm_now;
    ch1_alarm_old = ch1_alarm_now;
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

