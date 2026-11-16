#include "protocol.h"

/************************ 变量定义 ************************/

extern volatile uint16_t g_debug_recv_len;
extern volatile uint8_t g_debug_idle_flag;
//结构体：数据帧
typedef struct
{
    uint16_t dev_id;       // 设备 ID
    uint8_t  frame_type;   // 帧类型：01命令、02应答、05心跳、FF错误
    uint16_t cmd;          // 命令字
    uint8_t  len;          // 数据区长度
    uint8_t  version;      // 协议版本，固定 0x02
    uint8_t  data[128];     // 数据区
    uint16_t crc;          // 接收到的 CRC
} protocol_frame_t;
//联合体：IEEE754
typedef union
{
    float f;
    uint32_t u;
} Float_IEEE754;


// 固件版本 
static const uint8_t g_version[4] ={0x14,0x01,0x00,0x00};

//上位机下发UTC时间戳
static uint32_t g_unix_time = 1713340789;
static uint16_t g_time_ms = 0;

static volatile uint8_t g_fw_received = 0;
static volatile uint8_t g_fw_valid = 0;

static volatile uint8_t g_fw_rx_mode = 0;
static volatile uint32_t g_fw_total_len = 0;


static uint8_t g_fw_header[12] = {0};

#define APP_START_ADDR      0x08011000U
#define APP_SIZE_BYTES       0x0006F000U
#define FW_MAGIC_SIZE       4U
#define FW_MAX_SIZE         (64U * 1024U)
#define BACKUP_STORE_ADDR   0x100000U
#define BACKUP_MAGIC        0x5AA5C33CU
#define BACKUP_HDR_SIZE     12U
#define BACKUP_CHUNK_SIZE   512U

/* OTA 固件接收缓冲：按最大 bin 长度 64KB 扩容（原 7000B 只能装测试固件） */
static uint8_t g_fw_buf[64U * 1024U];



static volatile uint8_t g_fw_header_len = 0;
static volatile uint16_t g_fw_idle_ms = 0;

static uint8_t g_ascii_cache[PROTOCOL_RX_MAX_LEN];
static uint16_t g_ascii_cache_len = 0;
/*****************************************************自定义函数**************************/

//十六进制字符转 4bit 数值 
static uint8_t hex_to_nibble(uint8_t c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 0xFF;
}
//Hex 字符串转为真正的二进制帧 
static uint8_t ascii_hex_to_bin(uint8_t *ascii, uint16_t ascii_len,uint8_t *bin, uint16_t *bin_len)
{
    uint16_t i;
    uint8_t high, low;

    if (ascii_len % 2 != 0) return 0;

    *bin_len = ascii_len / 2;

    for (i = 0; i < *bin_len; i++)
    {
        high = hex_to_nibble(ascii[i * 2]);
        low  = hex_to_nibble(ascii[i * 2 + 1]);

        if (high == 0xFF || low == 0xFF) return 0;

        bin[i] = (high << 4) | low;
    }

    return 1;
}
//二进制帧转为 ASCII Hex 字符串，用于 RS485 发送 
static void bin_to_ascii_hex(uint8_t *bin, uint16_t bin_len, uint8_t *ascii)
{
    const char hex[] = "0123456789ABCDEF";
    uint16_t i;

    for (i = 0; i < bin_len; i++)
    {
        ascii[i * 2]     = hex[(bin[i] >> 4) & 0x0F];
        ascii[i * 2 + 1] = hex[bin[i] & 0x0F];
    }

    ascii[bin_len * 2] = '\0';
}
//RS485 接收缓冲区中提取一帧 ASCII Hex 数据
static uint8_t Protocol_GetAsciiFrame(uint8_t *out_buf, uint16_t *out_len)
{
    uint16_t i;
    uint16_t expected_len;
    uint8_t len_high;
    uint8_t len_low;
    uint8_t data_len;

    if (recv_flag_485 == 0)
    {
        return 0;
    }

    for (i = 0; i < recv_real_len_485; i++)
    {
        if (hex_to_nibble(recv_real_buf_485[i]) != 0xFF)
        {
            if (g_ascii_cache_len < PROTOCOL_RX_MAX_LEN)
            {
                g_ascii_cache[g_ascii_cache_len++] = recv_real_buf_485[i];
            }
            else
            {
                g_ascii_cache_len = 0;
                recv_flag_485 = 0;
                recv_real_len_485 = 0;
                return 0;
            }
        }
    }

    recv_flag_485 = 0;
    recv_real_len_485 = 0;

    
    //找帧头 A5B6
   
    while (g_ascii_cache_len >= 4)
    {
        if (g_ascii_cache[0] == 'A' &&
            g_ascii_cache[1] == '5' &&
            g_ascii_cache[2] == 'B' &&
            g_ascii_cache[3] == '6')
        {
            break;
        }

        for (i = 1; i < g_ascii_cache_len; i++)
        {
            g_ascii_cache[i - 1] = g_ascii_cache[i];
        }
        g_ascii_cache_len--;
    }


    if (g_ascii_cache_len < 18)
    {
        return 0;
    }

    len_high = hex_to_nibble(g_ascii_cache[14]);
    len_low  = hex_to_nibble(g_ascii_cache[15]);

    if (len_high == 0xFF || len_low == 0xFF)
    {
        g_ascii_cache_len = 0;
        return 0;
    }

    data_len = (len_high << 4) | len_low;

    /*
     * 二进制总长 = 13 + data_len
     * ASCII总长 = 二进制总长 * 2
     */
    expected_len = (uint16_t)(26 + data_len * 2);

    if (expected_len > PROTOCOL_RX_MAX_LEN)
    {
        g_ascii_cache_len = 0;
        return 0;
    }

    /*
     * 4. 数据还没收够，继续等下一段
     */
    if (g_ascii_cache_len < expected_len)
    {
        return 0;
    }

    /*
     * 5. 检查指定位置是否为帧尾 B6A5
     */
    if (g_ascii_cache[expected_len - 4] != 'B' ||
        g_ascii_cache[expected_len - 3] != '6' ||
        g_ascii_cache[expected_len - 2] != 'A' ||
        g_ascii_cache[expected_len - 1] != '5')
    {
        /*
         * 帧尾不对，丢掉当前帧头，重新找下一帧
         */
        for (i = 1; i < g_ascii_cache_len; i++)
        {
            g_ascii_cache[i - 1] = g_ascii_cache[i];
        }
        g_ascii_cache_len--;
        return 0;
    }

    /*
     * 6. 拿到完整帧
     */
    for (i = 0; i < expected_len; i++)
    {
        out_buf[i] = g_ascii_cache[i];
    }

    *out_len = expected_len;

    /*
     * 7. 如果后面还有粘包数据，保留下来
     */
    if (g_ascii_cache_len > expected_len)
    {
        uint16_t remain = g_ascii_cache_len - expected_len;

        for (i = 0; i < remain; i++)
        {
            g_ascii_cache[i] = g_ascii_cache[expected_len + i];
        }

        g_ascii_cache_len = remain;
    }
    else
    {
        g_ascii_cache_len = 0;
    }

    return 1;
}
//解析二进制帧字段
static uint8_t Protocol_Parse(uint8_t *bin, uint16_t bin_len, protocol_frame_t *frame)
{
    uint8_t i;

    if (bin_len < 13) return 0;

    if (bin[0] != 0xA5 || bin[1] != 0xB6) return 0;
    if (bin[bin_len - 2] != 0xB6 || bin[bin_len - 1] != 0xA5) return 0;

    frame->dev_id     = ((uint16_t)bin[2] << 8) | bin[3];
    frame->frame_type = bin[4];
    frame->cmd        = ((uint16_t)bin[5] << 8) | bin[6];
    frame->len        = bin[7];
    frame->version    = bin[8];

    if (frame->len > sizeof(frame->data)) return 0;

    // 帧总长 = 头2 + ID2 + 类型1 + 命令2 + 长度1 + 版本1 + 数据N + CRC2 + 尾2
    if (bin_len != (uint16_t)(13 + frame->len)) return 0;

    for (i = 0; i < frame->len; i++)
    {
        frame->data[i] = bin[9 + i];
    }

    frame->crc = ((uint16_t)bin[9 + frame->len] << 8) | bin[10 + frame->len];

		
		return 1;
}
//上位机下发UTC时间转换
static uint32_t bytes_to_u32_be(uint8_t *buf)
{
    return ((uint32_t)buf[0] << 24) |((uint32_t)buf[1] << 16) |((uint32_t)buf[2] << 8)  |((uint32_t)buf[3]);
}

static void u32_to_bytes_be(uint32_t value, uint8_t *buf)
{
    buf[0] = (uint8_t)(value >> 24);
    buf[1] = (uint8_t)(value >> 16);
    buf[2] = (uint8_t)(value >> 8);
    buf[3] = (uint8_t)(value);
}
//float转大端字节
static void float_to_ieee754_be(float value, uint8_t *buf)
{
    Float_IEEE754 converter;

    converter.f = value;

    buf[0] = (uint8_t)(converter.u >> 24);
    buf[1] = (uint8_t)(converter.u >> 16);
    buf[2] = (uint8_t)(converter.u >> 8);
    buf[3] = (uint8_t)(converter.u);
}
//float反转换
static float bytes_be_to_float(uint8_t *buf)
{
    Float_IEEE754 converter;
    converter.u = ((uint32_t)buf[0] << 24) |((uint32_t)buf[1] << 16) |((uint32_t)buf[2] << 8)  |((uint32_t)buf[3]);
    return converter.f;
}
//通用发送函数（错误帧）
void Protocol_SendFrame(uint16_t dev_id,uint8_t frame_type,uint16_t cmd,uint8_t *data,uint8_t len)
{
    uint8_t bin[64];
    uint8_t ascii[128];

    uint16_t crc;
    uint16_t idx = 0;
    uint8_t i;

    bin[idx++] = 0xA5;
    bin[idx++] = 0xB6;

    bin[idx++] = dev_id >> 8;
    bin[idx++] = dev_id;

    bin[idx++] = frame_type;

    bin[idx++] = cmd >> 8;
    bin[idx++] = cmd;

    bin[idx++] = len;

    bin[idx++] = 0x02;      // protocol version

    for(i=0;i<len;i++)
    {
        bin[idx++] = data[i];
    }

    crc = CRC16_Modbus(bin, idx);

    bin[idx++] = crc >> 8;
    bin[idx++] = crc;

    bin[idx++] = 0xB6;
    bin[idx++] = 0xA5;

    bin_to_ascii_hex(bin, idx, ascii);

    printf_485(ascii);
}
//1ms函数
void Protocol_1msTick(void)
{
    g_time_ms++;

    if(g_time_ms >= 1000)
    {
        g_time_ms = 0;
        g_unix_time++;
    }
}
//OK函数
static void Protocol_SendOK(uint16_t cmd)
{
    uint8_t ok = 0xFF;

    Protocol_SendFrame(Param_GetDeviceID(),	0x02,	cmd,	&ok,	1);
}
//错误帧发送
void Protocol_SendError(void)
{
    Protocol_SendFrame(Param_GetDeviceID(),0xFF,0xEEEE,NULL,0);
}


static void Protocol_SetCH0Ratio(protocol_frame_t *frame)
{
    float ratio;

    if(frame->len != 4)
    {
        Protocol_SendError();
        return;
    }
    ratio = bytes_be_to_float(frame->data);
    Param_SetCH0Ratio(ratio);

    Protocol_SendOK(0x0241);
}

static void Protocol_SetCH1Ratio(protocol_frame_t *frame)
{
    float ratio;

    if(frame->len != 4)
    {
        Protocol_SendError();
        return;
    }

    ratio = bytes_be_to_float(frame->data);
    Param_SetCH1Ratio(ratio);

    Protocol_SendOK(0x0242);
}




void Protocol_SendHeartbeat(void)
{
    Protocol_SendFrame(Param_GetDeviceID(),0x05,0x8888,NULL,0);
}
//重启
static void Protocol_SystemReset(void)
{
    Protocol_SendOK(0x0101);

    delay_1ms(100);

		NVIC_SystemReset();       // 复位
}
//查询版本号
static void Protocol_SendVersion(void)
{
    Protocol_SendFrame(Param_GetDeviceID(),	0x02,	0x0104,	(uint8_t *)g_version,	4);
}
//查询设备ID号
static void Protocol_SendDeviceID(void)
{
    uint8_t data[2];

    data[0] = Param_GetDeviceID() >> 8;
    data[1] = Param_GetDeviceID();

    Protocol_SendFrame(Param_GetDeviceID(),0x02,0x0111,data,2);
}
//查询波特率
static void Protocol_SendBaudrate(void)
{
	  uint8_t baudrate;
    baudrate = Param_GetBaudrate();
    Protocol_SendFrame(Param_GetDeviceID(),0x02,0x0112,&baudrate,1);
}
//查询时间
static void Protocol_SendTime(void)
{
    uint8_t data[4];
    if(g_unix_time == 0)
    {
        g_unix_time = 1713340789;   // 给一个默认非0时间戳
    }
    u32_to_bytes_be(g_unix_time, data);

    Protocol_SendFrame(Param_GetDeviceID(),0x02,0x0106,data,4);
}
//设置时间
static void Protocol_SetTime(protocol_frame_t *frame)
{
    if (frame->len != 4)
    {
        Protocol_SendError();
        return;
    }

    g_unix_time = bytes_to_u32_be(frame->data);

    Protocol_SendOK(0x0105);
}
//设置设备ID
static void Protocol_SetDeviceID(protocol_frame_t *frame)
{
    uint16_t new_id;

    if(frame->len != 2)
    {
        Protocol_SendError();
        return;
    }

    new_id = ((uint16_t)frame->data[0] << 8) | frame->data[1];

    if(new_id == 0x0000 || new_id == 0xFFFF)
    {
        Protocol_SendError();
        return;
    }

    Param_SetDeviceID(new_id);

    
    //设置 ID 成功后，应答帧里的 ID 要用新 ID
     
    Protocol_SendOK(0x01A1);
}
//设置波特率

static void Protocol_SetBaudrate(protocol_frame_t *frame)
{
    uint8_t baudrate;

    if(frame->len != 1)
    {
        Protocol_SendError();
        return;
    }

    baudrate = frame->data[0];
    Param_SetBaudrate(baudrate);      // 保存并写入 Flash

    Protocol_SendOK(0x01A2);          // 用旧波特率回复 OK

    delay_1ms(100);
    NVIC_SystemReset();               // MCU 复位后重新初始化 USART
}


//设置DAC
static void Protocol_SetDAC(protocol_frame_t *frame)
{
    uint16_t dac_value;

    if(frame->len != 2)
    {
        Protocol_SendError();
        return;
    }

    dac_value =
        ((uint16_t)frame->data[0] << 8) |
         frame->data[1];

    Sample_SetDacValue(dac_value);

    Protocol_SendOK(0x0301);
}
static void Protocol_SendAllThreshold(void)
{
    uint8_t data[8];

    float_to_ieee754_be(Param_GetCH0Threshold(), &data[0]);
    float_to_ieee754_be(Param_GetCH1Threshold(), &data[4]);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0400, data, 8);
}

static void Protocol_SendCH0Threshold(void)
{
    uint8_t data[4];

    float_to_ieee754_be(Param_GetCH0Threshold(), data);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0401, data, 4);
}

static void Protocol_SetCH0Threshold(protocol_frame_t *frame)
{
    float threshold;

    if(frame->len != 4)
    {
        Protocol_SendError();
        return;
    }

    threshold = bytes_be_to_float(frame->data);
    Param_SetCH0Threshold(threshold);

    Protocol_SendOK(0x0411);
}

static void Protocol_SendCH1Threshold(void)
{
    uint8_t data[4];

    float_to_ieee754_be(Param_GetCH1Threshold(), data);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0402, data, 4);
}

static void Protocol_SetCH1Threshold(protocol_frame_t *frame)
{
    float threshold;

    if(frame->len != 4)
    {
        Protocol_SendError();
        return;
    }

    threshold = bytes_be_to_float(frame->data);
    Param_SetCH1Threshold(threshold);

    Protocol_SendOK(0x0412);
}
//清除闹钟
static void Protocol_ClearAlarm(void)
{
    Alarm_Clear();
    Protocol_SendOK(0x0603);
}
//告警记录
static void Protocol_QueryAlarmRecords(void)
{
    uint8_t i;
    uint8_t count;
    alarm_record_t *record;
    char buffer[128];

    count = Alarm_GetRecordCount();

    if(count == 0)
    {
        printf_485((uint8_t *)"empty\r\n");
        return;
    }
    for(i = 0; i < count; i++)
    {
        record = Alarm_GetRecord(i);

        if(record == NULL)
        {
            continue;
        }
        sprintf(buffer,"%lu | CH%d | %.2f | %.2f\r\n",record->timestamp,record->channel,record->threshold,record->value);
        printf_485((uint8_t *)buffer);
    }
}
static void Protocol_SetAlarmReport(protocol_frame_t *frame)
{
    if(frame->len != 1)
    {
        Protocol_SendError();
        return;
    }

    if(frame->data[0] == 0x01)
    {
        Alarm_SetActiveReport(1);
        Protocol_SendOK(0x0601);
    }
    else if(frame->data[0] == 0x02)
    {
        Alarm_SetActiveReport(0);
        Protocol_SendOK(0x0601);
    }
    else
    {
        Protocol_SendError();
    }
}
//主动告警发送
void Protocol_SendAlarm(uint8_t channel,float threshold,float value)
{
    uint8_t data[9];

    data[0] = channel;

    float_to_ieee754_be(threshold,&data[1]);

    float_to_ieee754_be(value,&data[5]);

    Protocol_SendFrame(Param_GetDeviceID(),0x02,0x0604,data,9);
}
//自动上报帧
void Protocol_SendAutoReport(void)
{
    uint8_t data[12];

    u32_to_bytes_be(g_unix_time, &data[0]);
    float_to_ieee754_be(Sample_GetCH0(), &data[4]);
    float_to_ieee754_be(Sample_GetCH1(), &data[8]);

    Protocol_SendFrame(
        Param_GetDeviceID(),
        0x02,
        0x0302,
        data,
        12);
}
static void Protocol_SetReportInterval(protocol_frame_t *frame)
{
    if(frame->len != 1)
    {
        Protocol_SendError();
        return;
    }

    if(frame->data[0] == 0x01)
    {
        Report_SetInterval(1000);
        Protocol_SendOK(0x0261);
    }
    else if(frame->data[0] == 0x02)
    {
        Report_SetInterval(3000);
        Protocol_SendOK(0x0261);
    }
    else if(frame->data[0] == 0x03)
    {
        Report_SetInterval(5000);
        Protocol_SendOK(0x0261);
    }
    else
    {
        Protocol_SendError();
    }
}
//自动上报，启动停止
static void Protocol_StartAutoReport(void)
{
	  APP_SetState(APP_STATE_AUTO_SAMPLE);
    Report_Start();
    Protocol_SendAutoReport();
}

static void Protocol_StopAutoReport(void)
{
    Report_Stop();
	  APP_SetState(APP_STATE_IDLE);
    Protocol_SendOK(0x0303);
}
//发送ADC电位器
static void Protocol_SendCH0(void)
{
    uint8_t data[4];
    float value = Sample_GetCH0();

    float_to_ieee754_be(value, data);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0201, data, 4);
}
//发送DAC
static void Protocol_SendCH1(void)
{
    uint8_t data[4];
    float value = Sample_GetCH1();

    float_to_ieee754_be(value, data);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0202, data, 4);
}
//发送外部ADC,PT100
static void Protocol_SendCH2(void)
{
    uint8_t data[4];
    float value = Sample_GetCH2();

    float_to_ieee754_be(value, data);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0203, data, 4);
}
static void Boot_EraseAppArea(void)
{
    uint32_t app_len;
    uint32_t end_addr;

    if(g_fw_total_len <= FW_MAGIC_SIZE)
    {
        return;
    }

    app_len  = g_fw_total_len - FW_MAGIC_SIZE;
    end_addr = APP_START_ADDR + app_len - 1;

    fmc_unlock();

    /* APP 起始地址 0x08011000 位于 sector 4（0x08010000-0x0801FFFF）。
     * 固件超过 sector 4 容量时，继续擦除 sector 5（0x08020000-0x0803FFFF）。
     * 缓冲上限 64KB，最大只需擦 sector 4+5。 */
    fmc_sector_erase(CTL_SN(4));
    if(end_addr > 0x0801FFFFU)
    {
        fmc_sector_erase(CTL_SN(5));
    }

    fmc_lock();
}



static uint8_t Boot_WriteAppFromBuffer(void)
{
    uint32_t app_len;
    uint32_t write_addr;
    uint32_t i;
    uint32_t word;

    if(g_fw_total_len <= FW_MAGIC_SIZE)
    {
        return 0;
    }

    app_len = g_fw_total_len - FW_MAGIC_SIZE;
    write_addr = APP_START_ADDR;

    fmc_unlock();

    for(i = 0; i < app_len; i += 4)
    {
        word = 0xFFFFFFFFU;

        if((i + 0) < app_len) word = (word & ~0x000000FFU) | ((uint32_t)g_fw_buf[FW_MAGIC_SIZE + i + 0] << 0);
        if((i + 1) < app_len) word = (word & ~0x0000FF00U) | ((uint32_t)g_fw_buf[FW_MAGIC_SIZE + i + 1] << 8);
        if((i + 2) < app_len) word = (word & ~0x00FF0000U) | ((uint32_t)g_fw_buf[FW_MAGIC_SIZE + i + 2] << 16);
        if((i + 3) < app_len) word = (word & ~0xFF000000U) | ((uint32_t)g_fw_buf[FW_MAGIC_SIZE + i + 3] << 24);

        if(fmc_word_program(write_addr + i, word) != FMC_READY)
        {
            fmc_lock();
            return 0;
        }

        if(*(__IO uint32_t *)(write_addr + i) != word)
        {
            fmc_lock();
            return 0;
        }
    }

    fmc_lock();

    return 1;
}

static void Backup_WriteU32Be(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t Backup_ReadU32Be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           ((uint32_t)p[3]);
}

static uint8_t Boot_BackupCurrentApp(void)
{
    uint8_t hdr[BACKUP_HDR_SIZE];
    uint8_t version[4];
    uint32_t off;

    Param_GetFirmwareVersion(version);
    Backup_WriteU32Be(&hdr[0], BACKUP_MAGIC);
    Backup_WriteU32Be(&hdr[4], APP_SIZE_BYTES);
    hdr[8] = version[0];
    hdr[9] = version[1];
    hdr[10] = version[2];
    hdr[11] = version[3];

    spi_flash_buffer_erase(BACKUP_STORE_ADDR, BACKUP_HDR_SIZE + APP_SIZE_BYTES);
    spi_flash_buffer_write(hdr, BACKUP_STORE_ADDR, BACKUP_HDR_SIZE);

    for (off = 0; off < APP_SIZE_BYTES; off += BACKUP_CHUNK_SIZE)
    {
        uint32_t len = APP_SIZE_BYTES - off;
        uint8_t chunk[BACKUP_CHUNK_SIZE];

        if (len > sizeof(chunk))
        {
            len = sizeof(chunk);
        }
        memcpy(chunk, (const void *)(APP_START_ADDR + off), len);
        spi_flash_buffer_write(chunk, BACKUP_STORE_ADDR + BACKUP_HDR_SIZE + off, len);
    }

    return 1;
}

static uint8_t Boot_ReadBackupVersion(uint8_t version[4])
{
    uint8_t hdr[BACKUP_HDR_SIZE];

    spi_flash_buffer_read(hdr, BACKUP_STORE_ADDR, BACKUP_HDR_SIZE);
    if (Backup_ReadU32Be(&hdr[0]) != BACKUP_MAGIC)
    {
        return 0;
    }
    if (Backup_ReadU32Be(&hdr[4]) == 0 ||
        Backup_ReadU32Be(&hdr[4]) > APP_SIZE_BYTES)
    {
        return 0;
    }

    version[0] = hdr[8];
    version[1] = hdr[9];
    version[2] = hdr[10];
    version[3] = hdr[11];
    return 1;
}

static uint8_t Boot_RollbackFromBackup(void)
{
    uint8_t hdr[BACKUP_HDR_SIZE];
    uint8_t backup_version[4];
    uint8_t current_version[4];
    uint32_t app_len;
    uint32_t off;

    spi_flash_buffer_read(hdr, BACKUP_STORE_ADDR, BACKUP_HDR_SIZE);
    if (Backup_ReadU32Be(&hdr[0]) != BACKUP_MAGIC)
    {
        return 0;
    }

    app_len = Backup_ReadU32Be(&hdr[4]);
    if (app_len == 0 || app_len > APP_SIZE_BYTES || app_len > sizeof(g_fw_buf))
    {
        return 0;
    }

    backup_version[0] = hdr[8];
    backup_version[1] = hdr[9];
    backup_version[2] = hdr[10];
    backup_version[3] = hdr[11];
    Param_GetFirmwareVersion(current_version);

    if (backup_version[0] == current_version[0] &&
        backup_version[1] == current_version[1] &&
        backup_version[2] == current_version[2] &&
        backup_version[3] == current_version[3])
    {
        return 0;
    }

    for (off = 0; off < app_len; off += BACKUP_CHUNK_SIZE)
    {
        uint32_t len = app_len - off;
        if (len > BACKUP_CHUNK_SIZE)
        {
            len = BACKUP_CHUNK_SIZE;
        }
        spi_flash_buffer_read(&g_fw_buf[FW_MAGIC_SIZE + off],
                              BACKUP_STORE_ADDR + BACKUP_HDR_SIZE + off,
                              (uint16_t)len);
    }

    g_fw_total_len = app_len + FW_MAGIC_SIZE;
    Boot_EraseAppArea();
    if (Boot_WriteAppFromBuffer() == 0)
    {
        return 0;
    }

    return 1;
}

//0503
static void Protocol_Boot_ExecuteUpgrade(void)
{
    if(g_fw_received == 0)
    {
        Protocol_SendError();
        return;
    }

    if(g_fw_valid == 0)
    {
        Protocol_SendError();
        return;
    }

    Boot_BackupCurrentApp();

//写入
		Boot_EraseAppArea();

		if(Boot_WriteAppFromBuffer() == 0)
		{
				Protocol_SendFrame(Param_GetDeviceID(), 0xFF, 0x0503, NULL, 0);
				return;
		}

		Boot_EraseAppArea();

		if(Boot_WriteAppFromBuffer() == 0)
		{
				Protocol_SendFrame(Param_GetDeviceID(), 0xFF, 0x0503, NULL, 0);
				return;
		}

		Protocol_SendOK(0x0503);

		delay_1ms(100);

		Jump_To_APP();
}
uint8_t Protocol_BootIsReceiving(void)
{
    if(g_fw_rx_mode)
    {
        //LED3_ON();
        return 1;
    }

    return 0;
}
//原始固件接收
static void Protocol_Boot_CheckFirmwareResult(void)
{
    g_fw_rx_mode = 0;

    if(g_fw_header_len < 12)
    {
        g_fw_valid = 0;
        Protocol_SendFrame(Param_GetDeviceID(), 0xFF, 0x0502, NULL, 0);
        return;
    }
		/* 长度校验：必须大于魔术字长度，且不能超过接收缓冲（原硬编码 6408 已移除） */
		if((g_fw_total_len <= FW_MAGIC_SIZE) || (g_fw_total_len > sizeof(g_fw_buf)))
		{
				g_fw_valid = 0;
				Protocol_SendFrame(Param_GetDeviceID(), 0xFF, 0x0502, NULL, 0);
				return;
		}

    /*
     * 固件魔术字：5A A5 C3 3C
     */
    if(g_fw_header[0] != 0x5A ||
       g_fw_header[1] != 0xA5 ||
       g_fw_header[2] != 0xC3 ||
       g_fw_header[3] != 0x3C)
    {
        g_fw_valid = 0;
        Protocol_SendFrame(Param_GetDeviceID(), 0xFF, 0x0502, NULL, 0);
        return;
    }

    g_fw_valid = 1;

    Protocol_SendOK(0x0502);
}

static void Protocol_Boot_ReceiveRawFirmware(void)
{
    uint16_t i;
    uint16_t copy_len;

    if(recv_flag_485)
    {
        g_fw_received = 1;

        //保存固件前 12 字节，用于检查魔术字和向量表
         
        if(g_fw_header_len < 12)
        {
            copy_len = 12 - g_fw_header_len;

            if(copy_len > recv_real_len_485)
            {
                copy_len = recv_real_len_485;
            }

            for(i = 0; i < copy_len; i++)
            {
                g_fw_header[g_fw_header_len + i] = recv_real_buf_485[i];
            }

            g_fw_header_len += copy_len;
        }
				if((g_fw_total_len + recv_real_len_485) <= sizeof(g_fw_buf))
				{
						memcpy(&g_fw_buf[g_fw_total_len], recv_real_buf_485, recv_real_len_485);
				}
				else
				{
						g_fw_valid = 0;
				}
				g_fw_total_len += recv_real_len_485;

        recv_flag_485 = 0;
        recv_real_len_485 = 0;

        g_fw_idle_ms = 0;
    }
    else
    {

         //空闲 1000ms 后认为接收完成，开始校验。
        if(g_fw_received)
        {
            g_fw_idle_ms++;

            if(g_fw_idle_ms >= 1000)
            {
                Protocol_Boot_CheckFirmwareResult();
            }
        }
    }
}
/*测试输出报文*/
static void Protocol_HandleFrame(protocol_frame_t *frame)
{
		if(frame->cmd == 0x0502)
		{
				//LED2_ON();

				g_fw_received = 0;
				g_fw_valid = 0;
				g_fw_rx_mode = 1;

				g_fw_total_len = 0;
				g_fw_header_len = 0;
				g_fw_idle_ms = 0;
				Protocol_SendOK(0x0502);

				return;
		}
		
		if(frame->cmd == 0x0503)
		{
				Protocol_Boot_ExecuteUpgrade();
				return;
		}
		if(frame->cmd == 0x0504)
		{
				if(Boot_RollbackFromBackup())
				{
						Protocol_SendOK(0x0504);
						delay_1ms(100);
						Jump_To_APP();
				}
				else
				{
						Protocol_SendFrame(Param_GetDeviceID(), 0xFF, 0x0504, NULL, 0);
				}
				return;
		}
		if(frame->cmd == 0x0505)
		{
				uint8_t ver[4] = {0, 0, 0, 0};

				(void)Boot_ReadBackupVersion(ver);
				Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0505, ver, 4);
				return;
		}
		if(frame->cmd == 0x0599)
		{
				Jump_To_APP();
				return;
		}
    if(frame->dev_id != Param_GetDeviceID() &&frame->dev_id != 0xFFFF)
    {
        return;
    }
		//自动上报期间：除停止自动上报 0x0303 外，其他任何命令都不应答
    if(Report_IsRunning())
    {
        if(frame->cmd == 0x0303)
        {
            Protocol_StopAutoReport();
        }

        return;
    }
		//重启
		if(frame->cmd == 0x0101)
		{
				Protocol_SystemReset();
				return;
		}
    //心跳 
    if(frame->frame_type == 0x05 &&frame->cmd == 0xFFFF)
    {
        Protocol_SendHeartbeat();
        return;
    }

    //查询版本
    if(frame->cmd == 0x0104)
    {
        Protocol_SendVersion();
        return;
    }

    //查询ID 
    if(frame->cmd == 0x0111)
    {
        Protocol_SendDeviceID();
        return;
    }

    //查询波特率
    if(frame->cmd == 0x0112)
    {
        Protocol_SendBaudrate();
        return;
    }
		//设置设备ID
		if(frame->cmd == 0x01A1)
		{
				Protocol_SetDeviceID(frame);
				return;
		}	
		//设置波特率
		if(frame->cmd == 0x01A2)
		{
				Protocol_SetBaudrate(frame);
				return;
		}
		//设置设备时间
		if(frame->cmd == 0x0105)
		{
				Protocol_SetTime(frame);
				return;
		}

		//查询设备时间
		if(frame->cmd == 0x0106)
		{
				Protocol_SendTime();
				return;
		}
		// 查询 CH0
		if(frame->cmd == 0x0201)
		{
				Protocol_SendCH0();
				return;
		}

		// 查询 CH1
		if(frame->cmd == 0x0202)
		{
				Protocol_SendCH1();
				return;
		}

		// 查询 CH2
		if(frame->cmd == 0x0203)
		{
				Protocol_SendCH2();
				return;
		}
//		// 查询 CH0 变比
//		if(frame->cmd == 0x0251)
//		{
//				Protocol_SendCH0Ratio();
//				return;
//		}

		// 设置 CH0 变比
		if(frame->cmd == 0x0241)
		{
				Protocol_SetCH0Ratio(frame);
				return;
		}

//		// 查询 CH1 变比
//		if(frame->cmd == 0x0252)
//		{
//				Protocol_SendCH1Ratio();
//				return;
//		}

		// 设置 CH1 变比
		if(frame->cmd == 0x0242)
		{
				Protocol_SetCH1Ratio(frame);
				return;
		}
		//设置间隔
		if(frame->cmd == 0x0261)
		{
				Protocol_SetReportInterval(frame);
				return;
		}
		//查询DAC
		if(frame->cmd == 0x0301)
		{
				Protocol_SetDAC(frame);
				return;
		}
		//启动停止，自动上报
		if(frame->cmd == 0x0302)
		{
				Protocol_StartAutoReport();
				return;
		}

		if(frame->cmd == 0x0303)
		{
				Protocol_StopAutoReport();
				return;
		}
		//进入深度睡眠
		if(frame->cmd == 0x03AA)
		{
				Protocol_SendOK(0x03AA);
				delay_1ms(100);
				APP_EnterDeepSleep10s_RTC();

				return;
		}
		if(frame->cmd == 0x0400)
		{
			  //printf_485((uint8_t *)"IN_0400\r\n");
				Protocol_SendAllThreshold();
				return;
		}

		if(frame->cmd == 0x0401)
		{
				Protocol_SendCH0Threshold();
				return;
		}

		if(frame->cmd == 0x0411)
		{
				Protocol_SetCH0Threshold(frame);
				return;
		}

		if(frame->cmd == 0x0402)
		{
				Protocol_SendCH1Threshold();
				return;
		}

		if(frame->cmd == 0x0412)
		{
				Protocol_SetCH1Threshold(frame);
				return;
		}
		//升级请求
		if(frame->cmd == 0x0501)
		{
				BootFlag_Set();

				Protocol_SendOK(0x0501);

				delay_1ms(100);

				NVIC_SystemReset();

				return;
		}

		if(frame->cmd == 0x0601)
		{
				Protocol_SetAlarmReport(frame);
				return;
		}
		if(frame->cmd == 0x0602)
		{
				Protocol_QueryAlarmRecords();
				return;
		}		
		if(frame->cmd == 0x0603)
		{
				Protocol_ClearAlarm();
				return;
		}
		Protocol_SendError();
}


void Protocol_Task(void)
{

		if(g_fw_rx_mode)
		{
				if(recv_flag_485 &&
				   recv_real_len_485 >= 4 &&
				   recv_real_buf_485[0] == 'A' &&
				   recv_real_buf_485[1] == '5' &&
				   recv_real_buf_485[2] == 'B' &&
				   recv_real_buf_485[3] == '6')
				{
						g_fw_rx_mode = 0;
				}
				else
				{
				Protocol_Boot_ReceiveRawFirmware();
				return;
				}
		}
    uint8_t ascii_frame[PROTOCOL_RX_MAX_LEN];
    uint8_t bin_frame[PROTOCOL_BIN_MAX_LEN];
    uint16_t ascii_len = 0;
    uint16_t bin_len = 0;
    protocol_frame_t frame;

    if (Protocol_GetAsciiFrame(ascii_frame, &ascii_len))
    {
        if (ascii_hex_to_bin(ascii_frame, ascii_len, bin_frame, &bin_len) == 0)
        {
            Protocol_SendError();   // ASCII→BIN 转换失败
            return;
        }

        if (Protocol_Parse(bin_frame, bin_len, &frame) == 0)
        {
            Protocol_SendError();   // 帧解析失败
            return;
        }

        // 在这里增加 CRC 校验
        uint16_t calc_crc = CRC16_Modbus(bin_frame, bin_len - 4); // 不含尾巴
        if (calc_crc != frame.crc)
        {
            Protocol_SendError();   // CRC 错误应答
            return;
        }

        Protocol_HandleFrame(&frame);  // 解析和 CRC 都正确，才处理帧
    }
//		if(g_debug_idle_flag)
//		{
//				char buf[32];

//				g_debug_idle_flag = 0;

//				OLED_Clear();

//				sprintf(buf, "LEN=%d C=%d", g_debug_recv_len, g_ascii_cache_len);
//				olde_printf(0, 0, buf);

//				sprintf(buf, "%02X %02X %02X %02X",
//								recv_real_buf_485[0],
//								recv_real_buf_485[1],
//								recv_real_buf_485[2],
//								recv_real_buf_485[3]);

//				olde_printf(0, 16, buf);
//				OLED_Refresh();
//		}
}
