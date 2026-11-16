#include "protocol.h"

/************************ 变量定义 ************************/
#define BOOT_FLAG_VALUE  0xA55A5AA5

//结构体：数据帧
typedef struct
{
    uint16_t dev_id;       // 设备 ID
    uint8_t  frame_type;   // 帧类型：01命令、02应答、05心跳、FF错误
    uint16_t cmd;          // 命令字
    uint8_t  len;          // 数据区长度
    uint8_t  version;      // 协议版本，固定 0x02
    uint8_t  data[32];     // 数据区
    uint16_t crc;          // 接收到的 CRC
} protocol_frame_t;
//联合体：IEEE754
typedef union
{
    float f;
    uint32_t u;
} Float_IEEE754;

// 固件版本：20.1.0.0（赛题要求出厂版本 20.01.00.00）
static const uint8_t g_version[4] = {0x14, 0x01, 0x00, 0x00};

//上位机下发UTC时间戳
static uint32_t g_unix_time = 1713340789;
static uint16_t g_time_ms = 0;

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
    uint8_t raw[PROTOCOL_RX_MAX_LEN];
    uint16_t raw_len = 0;
    uint16_t i;
    uint16_t len = 0;

    /* 经 RS485 封装 API 取一帧原始数据（单口双协议共存模式下同样有效） */
    if (RS485_GetCustomFrame(raw, sizeof(raw), &raw_len) == 0) return 0;

    //去空格和回车
    for (i = 0; i < raw_len && len < PROTOCOL_RX_MAX_LEN - 1; i++)
    {
        if (hex_to_nibble(raw[i]) != 0xFF)
        {
            out_buf[len++] = raw[i];
        }
    }

    if (len < 26) return 0;
		//帧头 A5B6 
    if (out_buf[0] != PROTOCOL_HEAD_ASCII0 || out_buf[1] != PROTOCOL_HEAD_ASCII1 ||
        out_buf[2] != PROTOCOL_HEAD_ASCII2 || out_buf[3] != PROTOCOL_HEAD_ASCII3)
        return 0;
		//帧尾 B6A5
    if (out_buf[len - 4] != PROTOCOL_TAIL_ASCII0 || out_buf[len - 3] != PROTOCOL_TAIL_ASCII1 ||
        out_buf[len - 2] != PROTOCOL_TAIL_ASCII2 || out_buf[len - 1] != PROTOCOL_TAIL_ASCII3)
        return 0;

    *out_len = len;
    return 1;
}
//解析二进制帧字段
static uint8_t Protocol_Parse(uint8_t *bin, uint16_t bin_len, protocol_frame_t *frame)
{
    uint8_t i;

    if (bin_len < 13) return 0;

    if (bin[0] != PROTOCOL_HEAD_BIN0 || bin[1] != PROTOCOL_HEAD_BIN1) return 0;
    if (bin[bin_len - 2] != PROTOCOL_TAIL_BIN0 || bin[bin_len - 1] != PROTOCOL_TAIL_BIN1) return 0;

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

    bin[idx++] = PROTOCOL_HEAD_BIN0;
    bin[idx++] = PROTOCOL_HEAD_BIN1;

    bin[idx++] = dev_id >> 8;
    bin[idx++] = dev_id;

    bin[idx++] = frame_type;

    bin[idx++] = cmd >> 8;
    bin[idx++] = cmd;

    bin[idx++] = len;

    bin[idx++] = 0x02;      

    for(i=0;i<len;i++)
    {
        bin[idx++] = data[i];
    }

    crc = CRC16_Modbus(bin, idx);

    bin[idx++] = crc >> 8;
    bin[idx++] = crc;

    bin[idx++] = PROTOCOL_TAIL_BIN0;
    bin[idx++] = PROTOCOL_TAIL_BIN1;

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

//获取当前 UTC 时间戳（供告警等模块记录事件时间）
uint32_t Protocol_GetUnixTime(void)
{
    return g_unix_time;
}

/* 将 UTC 秒数格式化为 "YYYY-MM-DD HH:MM:SS" 字符串（gmtime 算法，不依赖 libc）。
 * out 缓冲区至少 20 字节。年份基准 1970。*/
void Protocol_FormatTime(uint32_t unix_sec, char *out, uint8_t len)
{
    uint32_t sec   = unix_sec % 60U;
    uint32_t min   = (unix_sec / 60U) % 60U;
    uint32_t hour  = (unix_sec / 3600U) % 24U;
    uint32_t days  = unix_sec / 86400U;          /* 自 1970-01-01 起的天数 */
    uint16_t year  = 1970;
    uint8_t  month = 0;
    uint8_t  day   = 0;
    uint32_t days_in_year;
    const uint8_t days_per_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint8_t i;

    /* 逐年扣除，定位年/年内天数 */
    for (;;)
    {
        uint8_t leap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
        days_in_year = leap ? 366U : 365U;
        if (days >= days_in_year)
        {
            days -= days_in_year;
            year++;
        }
        else
        {
            break;
        }
    }

    /* days 现在是年内第几天（0-based），定位月/日 */
    {
        uint8_t leap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
        for (i = 0; i < 12; i++)
        {
            uint8_t dim = days_per_month[i];
            if (i == 1 && leap) dim = 29;        /* 闰年 2 月 */
            if (days < dim)
            {
                month = (uint8_t)(i + 1);
                day   = (uint8_t)(days + 1);
                break;
            }
            days -= dim;
        }
    }

    if (len >= 20)
    {
        sprintf(out, "%04u-%02u-%02u %02u:%02u:%02u",
                (unsigned)year, (unsigned)month, (unsigned)day,
                (unsigned)hour, (unsigned)min, (unsigned)sec);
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


#if 0   /* 预留：查询 CH0 变比（命令 0x0251 未启用） */
static void Protocol_SendCH0Ratio(void)
{
    uint8_t data[4];
    float_to_ieee754_be(Param_GetCH0Ratio(), data);
    Protocol_SendFrame(Param_GetDeviceID(),0x02,0x0204,data,4);
}
#endif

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

#if 0   /* 预留：查询 CH1 变比（命令 0x0252 未启用） */
static void Protocol_SendCH1Ratio(void)
{
    uint8_t data[4];

    float_to_ieee754_be(Param_GetCH1Ratio(), data);

    Protocol_SendFrame(Param_GetDeviceID(),0x02,0x0206,data,4);
}
#endif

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

static void Protocol_SetCH2Ratio(protocol_frame_t *frame)
{
    float ratio;

    if(frame->len != 4)
    {
        Protocol_SendError();
        return;
    }

    ratio = bytes_be_to_float(frame->data);
    Param_SetCH2Ratio(ratio);

    Protocol_SendOK(0x0243);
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

/* OTA 升级预留：APP 侧收到 0x0502/0x0503 后的预处理。
 * 实际固件分片接收与搬运由 Bootloader 完成（复位后在引导程序中执行）。
 * 此处置 BootFlag，复位进入 Bootloader 等待上位机下发分片。*/
void OTA_PrepareForUpdate(void)
{
    BootFlag_Set();
    /* 提示文本（赛题：Bootloader 提示用纯字符串）*/
    printf_485((uint8_t *)"enter bootloader for OTA\r\n");
    delay_1ms(100);
    NVIC_SystemReset();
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
#ifdef USE_MODBUS
    /* 国赛双协议共存：Modbus 从站地址复用设备 ID，
     * 必须 1..247 且不能是 0x41('A')，否则与自定义帧头 A5 冲突。 */
    if (RS485_Coexist_CheckModbusAddr(new_id) == 0)
    {
        Protocol_SendError();
        return;
    }
#endif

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
    uint8_t data[12];

    float_to_ieee754_be(Param_GetCH0Threshold(), &data[0]);
    float_to_ieee754_be(Param_GetCH1Threshold(), &data[4]);
    float_to_ieee754_be(Param_GetCH2Threshold(), &data[8]);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0400, data, 12);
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

static void Protocol_SendCH2Threshold(void)
{
    uint8_t data[4];

    float_to_ieee754_be(Param_GetCH2Threshold(), data);

    Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0403, data, 4);
}

static void Protocol_SetCH2Threshold(protocol_frame_t *frame)
{
    float threshold;

    if(frame->len != 4)
    {
        Protocol_SendError();
        return;
    }

    threshold = bytes_be_to_float(frame->data);
    Param_SetCH2Threshold(threshold);

    Protocol_SendOK(0x0413);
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
    uint8_t data[16];

    u32_to_bytes_be(g_unix_time, &data[0]);
    float_to_ieee754_be(Sample_GetCH0(), &data[4]);
    float_to_ieee754_be(Sample_GetCH1(), &data[8]);
    float_to_ieee754_be(Sample_GetCH2(), &data[12]);

    Protocol_SendFrame(
        Param_GetDeviceID(),
        0x02,
        0x0302,
        data,
        16);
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
//发送外部ADC,PT100   CH2
static void Protocol_SendCH2(void)
{
    uint8_t data[4];
		uint8_t data_1[5];
    float value = Sample_GetCH2();
		
		if(g_ad3344_ain1_break == 0)
		{
			float_to_ieee754_be(value, data);
			
			data_1[0] = 0x00;
			data_1[1] = data[0];
			data_1[2] = data[1];
			data_1[3] = data[2];
			data_1[4] = data[3];
			
			Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0203, data_1, 5);
		}
		else
		{
			data_1[0] = 0x01;
			data_1[1] = 0xFF;
			data_1[2] = 0xFF;
			data_1[3] = 0xFF;
			data_1[4] = 0xFF;
			
			Protocol_SendFrame(Param_GetDeviceID(), 0x02, 0x0203, data_1, 5);
		}
		
		
    
}



/*测试输出报文*/
static void Protocol_HandleFrame(protocol_frame_t *frame)
{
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
		// 设置 CH2 变比
		if(frame->cmd == 0x0243)
		{
				Protocol_SetCH2Ratio(frame);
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
		if(frame->cmd == 0x0403)
		{
				Protocol_SendCH2Threshold();
				return;
		}

		if(frame->cmd == 0x0413)
		{
				Protocol_SetCH2Threshold(frame);
				return;
		}
		//升级请求
		if(frame->cmd == 0x0501)
		{
				BootFlag_Set();

				Protocol_SendOK(0x0501);
				delay_1ms(100);

				//设置进入Bootloader标志
				NVIC_SystemReset();

				return;
		}
		/* OTA 分片接收准备（0x0502）：APP 侧应答 OK 后复位进 Bootloader 等待分片。
		 * 实际 256B 分片接收在 Bootloader 侧，APP 仅做预处理。*/
		if(frame->cmd == 0x0502)
		{
				Protocol_SendOK(0x0502);
				delay_1ms(100);
				OTA_PrepareForUpdate();
				return;
		}
		/* 执行固件搬运升级（0x0503）：该命令应在 Bootloader 内处理，
		 * APP 侧收到属异常时序，返回错误帧。*/
		if(frame->cmd == 0x0503)
		{
				Protocol_SendError();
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
}
