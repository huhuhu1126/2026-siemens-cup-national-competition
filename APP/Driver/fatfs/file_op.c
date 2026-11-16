/************************************************************
 * file_op.c - FatFs upper-layer file operations
 ************************************************************/

#include "file_op.h"

static FATFS g_fs;
static uint8_t g_mount_ok = 0;
static uint8_t g_log_enabled = TF_LOG_DEFAULT_ENABLE;

uint8_t FileOp_Init(void)
{
    FRESULT fr;

    fr = f_mount(0, &g_fs);
    if (fr == FR_OK)
    {
        g_mount_ok = 1;
        return 1;
    }

    g_mount_ok = 0;
    return 0;
}

uint8_t FileOp_DumpToSerial(const char *filename)
{
    FIL f;
    FRESULT fr;
    char buf[128];

    if (!g_mount_ok || filename == NULL)
    {
        return 0;
    }

    fr = f_open(&f, filename, FA_READ);
    if (fr != FR_OK)
    {
        return 0;
    }

    while (f_gets(buf, sizeof(buf), &f) != NULL)
    {
        printf("%s", buf);
    }

    f_close(&f);
    return 1;
}

uint8_t FileOp_IsReady(void)
{
    return g_mount_ok;
}

void FileOp_LogStart(void)
{
    g_log_enabled = 1;
}

void FileOp_LogStop(void)
{
    g_log_enabled = 0;
}

uint8_t FileOp_LogIsEnabled(void)
{
    return g_log_enabled;
}

uint8_t FileOp_LogSample(uint32_t timestamp, float ain0, float ain1, float ain2)
{
    char line[80];

    if (!g_log_enabled)
    {
        return 0;
    }

    sprintf(line, "%lu,%.3f,%.3f,%.3f\r\n",
            (unsigned long)timestamp,
            (double)ain0, (double)ain1, (double)ain2);

    return FileOp_AppendLine("DATA.CSV", line);
}

uint8_t Config_WriteToTF(void)
{
    FIL f;
    FRESULT fr;
    UINT bw = 0;
    char buf[256];
    int len;

    if (!g_mount_ok)
    {
        printf("[TF] Config_WriteToTF failed: not mounted\r\n");
        return 0;
    }

    len = sprintf(buf,
                  "[info]\r\n"
                  "dID=%u\r\n"
                  "[ratio]\r\n"
                  "CH0=%.2f\r\n"
                  "CH1=%.2f\r\n"
                  "CH2=%.2f\r\n"
                  "[limit]\r\n"
                  "CH0=%.2f\r\n"
                  "CH1=%.2f\r\n"
                  "CH2=%.2f\r\n",
                  (unsigned)Param_GetDeviceID(),
                  (double)Param_GetCH0Ratio(),
                  (double)Param_GetCH1Ratio(),
                  (double)Param_GetCH2Ratio(),
                  (double)Param_GetCH0Threshold(),
                  (double)Param_GetCH1Threshold(),
                  (double)Param_GetCH2Threshold());

    fr = f_open(&f, "CONFIG.INI", FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        printf("[TF] Config_WriteToTF open failed: %d\r\n", (int)fr);
        return 0;
    }

    fr = f_write(&f, buf, (UINT)len, &bw);
    f_close(&f);

    if (fr != FR_OK || (int)bw != len)
    {
        printf("[TF] Config_WriteToTF write failed\r\n");
        return 0;
    }

    printf("[TF] Config.ini written OK\r\n");
    return 1;
}

uint8_t FileOp_AppendLine(const char *filename, const char *line)
{
    FIL f;
    FRESULT fr;
    UINT bw = 0;
    size_t len;

    if (!g_mount_ok || filename == NULL || line == NULL)
    {
        return 0;
    }

    len = strlen(line);

    fr = f_open(&f, filename, FA_OPEN_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        return 0;
    }

    fr = f_lseek(&f, f_size(&f));
    if (fr == FR_OK)
    {
        fr = f_write(&f, line, len, &bw);
    }

    f_close(&f);

    return (fr == FR_OK && bw == len) ? 1 : 0;
}

uint8_t FileOp_Test(void)
{
    if (!FileOp_AppendLine("TEST.TXT", "hello TF card, team=2026812995\r\n"))
    {
        printf("[TF] write line1 FAIL\r\n");
        return 0;
    }
    if (!FileOp_AppendLine("TEST.TXT", "line2: ADC=1234\r\n"))
    {
        printf("[TF] write line2 FAIL\r\n");
        return 0;
    }
    if (!FileOp_AppendLine("TEST.TXT", "line3: AD3344 ready\r\n"))
    {
        printf("[TF] write line3 FAIL\r\n");
        return 0;
    }
    printf("[TF] write 3 lines OK\r\n");

    printf("[TF] readback:\r\n");
    if (!FileOp_DumpToSerial("TEST.TXT"))
    {
        printf("[TF] readback FAIL\r\n");
        return 0;
    }
    printf("[TF] test PASS\r\n");
    return 1;
}

uint8_t FileOp_Delete(const char *filename)
{
    FRESULT fr;

    if (!g_mount_ok || filename == NULL)
    {
        return 0;
    }

    fr = f_unlink(filename);
    if (fr == FR_OK || fr == FR_NO_FILE)
    {
        return 1;
    }
    return 0;
}
