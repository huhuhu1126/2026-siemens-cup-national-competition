#include "report.h"


static uint8_t g_report_running = 0;
static volatile uint32_t g_report_tick = 0;

static uint32_t g_report_interval = 1000;   //默认1秒

extern void Protocol_SendAutoReport(void);

void Report_Init(void)
{
    g_report_running = 0;
    g_report_tick = 0;
		g_report_interval = 1000;//上电默认值
}

void Report_Start(void)
{
    g_report_running = 1;
    g_report_tick = g_report_interval;   // 启动后立即上报一次
}

void Report_Stop(void)
{
    g_report_running = 0;
}

uint8_t Report_IsRunning(void)
{
    return g_report_running;
}

void Report_1msTick(void)
{
    if(g_report_running)
    {
        g_report_tick++;
    }
}
void Report_SetInterval(uint32_t interval)
{
    g_report_interval = interval;
}

void Report_Task(void)
{
		if(g_report_running && g_report_tick >= g_report_interval)
		{
        g_report_tick = 0;
        Protocol_SendAutoReport();
    }
}
