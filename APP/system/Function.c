/************************************************************
 * Function.c - CIMC national final application
 ************************************************************/

/************************* 头文件 *************************/

#include "Function.h"
#include "ff.h"

/************************* 宏定义 *************************/

#define TEAM_ID_STR     "2026812995"
#define FW_VERSION_STR  "V01.04"
#define APP_BASE_ADDR   0x08011000U
#define APP_SIZE_BYTES  0x0006F000U
#define SRAM_SIZE_KB    192       /* GD32F470 SRAM0+SRAM1 = 192KB（分散加载 RW_IRAM1=0x30000）*/
#define APP_FW_MAJOR    20
#define APP_FW_MINOR    1
#define APP_FW_BUILD    0
#define APP_FW_REV      0

/************************ 变量定义 ************************/

static app_state_t g_app_state = APP_STATE_IDLE;
static comm_mode_t g_comm_mode = COMM_MODE_NORMAL;

static volatile uint32_t g_oled_tick = 0;
static volatile uint32_t g_led_tick  = 0;
static volatile uint32_t g_alarm_tick = 0;
static volatile uint32_t g_key_tick   = 0;

static volatile uint32_t g_pt100_tick = 0;  /* 现用作 AD3344 采样节拍计时 */
static volatile uint32_t g_file_tick = 0;   /* TF 卡定期写计时 */
static volatile uint32_t g_mb_tick   = 0;   /* Modbus 数据映射刷新计时 */

/* AD3344 采样结果（由主循环周期刷新，供 Modbus/OLED/TF 卡读取）*/
volatile float g_ad3344_ain0_v = 0.0f;   /* AIN0 端子实际电压（0-10V），国赛 0-10V 第1路 */
volatile float g_ad3344_ain2_v = 0.0f;   /* AIN2 端子实际电压（0-10V），国赛 0-10V 第2路 */
volatile float g_ad3344_ain1_i = 0.0f;   /* AIN1 端子实际电流（4-20mA）*/
volatile uint8_t g_ad3344_ain1_break = 0;/* AIN1 断线状态（1=断线）*/
volatile uint8_t g_device_fault = 0;
static uint8_t  g_break_low_count = 0;

/* 启动文件提供的堆边界符号，用于打印堆配置大小 */
extern uint32_t __heap_base;
extern uint32_t __heap_limit;

#ifdef USE_MODBUS
/* Modbus 数据映射（见下方“Modbus 映射”分区，供打印与主循环调用）*/
static void Modbus_DataMap_Update(void);
#endif

/************************************************************
 * 1. 状态机 API
 ************************************************************/

void APP_SetState(app_state_t state)
{
    g_app_state = state;
}

app_state_t APP_GetState(void)
{
    return g_app_state;
}

void APP_SetCommMode(comm_mode_t mode)
{
    g_comm_mode = mode;
    Param_SetCommMode((uint8_t)mode);
    RS485_SetMode(mode);

#ifdef USE_MODBUS
    if (mode == COMM_MODE_NORMAL)
    {
        Modbus_Start();
    }
    else
    {
        (void)eMBDisable();
    }
#endif
}

comm_mode_t APP_GetCommMode(void)
{
    return g_comm_mode;
}

/************************************************************
 * 2. 1ms 节拍（SysTick 中断调用）
 ************************************************************/

void APP_1msTick(void)
{
    g_oled_tick++;
    g_led_tick++;
    g_alarm_tick++;
    Report_1msTick();
    Protocol_1msTick();
    g_pt100_tick++;
    g_file_tick++;
    g_mb_tick++;
    g_key_tick++;
}

/************************************************************
 * 3. 周期任务（主循环按节拍调用）
 ************************************************************/

static void APP_OLEDTask(void)
{
    const char *state_str = "IDLE       ";

    if (g_app_state == APP_STATE_AUTO_SAMPLE)
    {
        state_str = "AutoSample";
    }
    else if (g_app_state == APP_STATE_BOOTLOADER)
    {
        state_str = "Bootloader";
    }

    //OLED_Clear();
    olde_printf(0, 0, TEAM_ID_STR);
    olde_printf(0, 16, state_str);
    OLED_Refresh();
}

static void APP_LEDTask(void)
{
    static uint8_t led_state = 0;
    app_state_t state = APP_GetState();

    /* 系统运行灯 LED1：进入 APP 后 1s 周期闪烁（赛题 2.8） */
    led_state = !led_state;
    if (led_state)
    {
        LED1_ON();
    }
    else
    {
        LED1_OFF();
    }

    /* 采集工作灯 LED6：自动上报采样过程常亮，其余时刻熄灭（赛题 2.8） */
    if (state == APP_STATE_AUTO_SAMPLE)
    {
        LED6_ON();
    }
    else
    {
        LED6_OFF();
    }
}

static void APP_KeyTask(void)
{
    static uint8_t last_key = 0;
    static uint8_t stable_key = 0;
    static uint8_t stable_count = 0;
    static uint8_t handled = 0;
    uint8_t key = key_read();

    if (key == stable_key)
    {
        if (stable_count < 10)
        {
            stable_count++;
        }
    }
    else
    {
        stable_key = key;
        stable_count = 0;
        handled = 0;
    }

    (void)last_key;

    if (stable_key != 0 && stable_count >= 3 && !handled)
    {
        handled = 1;
        switch (stable_key)
        {
            case KEY_ACT_FACTORY:
                APP_SetCommMode(COMM_MODE_FACTORY);
                break;
            case KEY_ACT_NORMAL:
                APP_SetCommMode(COMM_MODE_NORMAL);
                break;
            case KEY_ACT_SAVE_TF:
                Config_WriteToTF();
                break;
            case KEY_ACT_RESET:
                NVIC_SystemReset();
                break;
            default:
                break;
        }
    }
}

/************************************************************
 * 4. 开机打印组（USART0/printf，上电调用一次）
 ************************************************************/

/************************************************************
 * Function :   System_PrintStorage
 ************************************************************/
void System_PrintStorage(void)
{
    DWORD  fre_clust = 0;
    FATFS *pfs = NULL;
    uint32_t heap_bytes;

    /* ---- TF 卡 ---- */
    if (FileOp_IsReady())
    {
        /* f_getfree 通过遍历 FAT 表统计空闲簇，不依赖 disk_ioctl。
         * _FS_RPATH=0 时 path 用空串 " 表示默认盘根目录。*/
        if (f_getfree((const TCHAR *)"", &fre_clust, &pfs) == FR_OK && pfs != NULL)
        {
            uint32_t total_sect = (pfs->n_fatent - 2) * pfs->csize;
            uint32_t free_sect  = fre_clust * pfs->csize;
            uint32_t total_mb = total_sect / 2 / 1024;   /* sect=512B: ×512/1024/1024 = /2048 */
            uint32_t free_mb  = free_sect  / 2 / 1024;
            printf("[TF]   Inserted: YES   Total: %luMB   Free: %luMB\r\n",
                   (unsigned long)total_mb, (unsigned long)free_mb);
        }
        else
        {
            printf("[TF]   Inserted: YES   (f_getfree failed, FAT info unavailable)\r\n");
        }
    }
    else
    {
        printf("[TF]   Inserted: NO    (TF card not mounted)\r\n");
    }

    /* ---- MCU SRAM ---- */
    heap_bytes = (uint32_t)&__heap_limit - (uint32_t)&__heap_base;
    printf("[SRAM] Total %dKB   Heap cfg %luB   Stack cfg 1024B\r\n",
           SRAM_SIZE_KB, (unsigned long)heap_bytes);
}

/************************************************************
 * Function :   System_PrintAD3344
 * Comment  :   采样并打印 AD3344 三路(AIN0/AIN1/AIN2)端子值
 * Author   :   ZCode
 ************************************************************/
void System_PrintAD3344(void)
{
#ifdef USE_MODBUS
    /* 国赛模式：AD3344 三路采样，结果同步刷新到全局变量供 Modbus 映射读取 */
    g_ad3344_ain1_break = 0;
    g_ad3344_ain0_v = AD3344_GetVoltage_AIN0(NULL);
    g_ad3344_ain1_i = AD3344_GetCurrent_AIN1(&g_ad3344_ain1_break);
    g_ad3344_ain2_v = AD3344_GetVoltage_AIN2(NULL);

    printf("[AIN]  AD3344 3-channel sampling:\r\n");
    printf("       AIN0(0-10V)   = %7.3f V\r\n",  (double)g_ad3344_ain0_v);
    printf("       AIN1(4-20mA)  = %7.3f mA   Break:%d\r\n",
           (double)g_ad3344_ain1_i, g_ad3344_ain1_break);
    printf("       AIN2(0-10V)   = %7.3f V\r\n",  (double)g_ad3344_ain2_v);
#else
    /* 初赛模式：AD3344 未启用，打印板载采样 CH0(ADC电位器) 与 CH1(DAC软回读) */
    printf("[SMP]  CH0(ADC)  = %7.3f   CH1(DAC) = %7.3f   DAC=%u\r\n",
           (double)Sample_GetCH0(), (double)Sample_GetCH1(),
           (unsigned)Sample_GetDacValue());
#endif
}

/************************************************************
 * Function :   System_PrintModbus
 * Comment  :   打印 Modbus 从站配置与四类寄存器当前值样例
 * Author   :   ZCode
 ************************************************************/
void System_PrintModbus(void)
{
#ifdef USE_MODBUS
    uint16_t hbuf[4];
    uint16_t ibuf[3];
    uint8_t  dbuf[2];
    uint8_t  i;

    /* 打印前刷新一次“采样数据→Modbus 寄存器”映射，
     * 使开机即可读到真实采样值（否则要等主循环 100ms 后首次刷新）。*/
    Modbus_DataMap_Update();

    /* 读 Hold[1..4] */
    for (i = 0; i < 4; i++) { hbuf[i] = MB_GetHold((uint16_t)(i + 1)); }
    /* 读 Input[10..12] = AIN0(mV)/AIN1(0.01mA)/AIN2(mV) */
    for (i = 0; i < 3; i++) { ibuf[i] = MB_GetInput((uint16_t)(10 + i)); }
    /* 读 Disc[1..2] = AIN1断线 / 备用 */
    for (i = 0; i < 2; i++) { dbuf[i] = MB_GetDisc((uint16_t)(i + 1)); }

    printf("[MB]   Slave addr=%u  %lu 8N1\r\n",
           (unsigned)Param_GetDeviceID(),
           (unsigned long)RS485_GetBaudrateValue());
    printf("       Hold[1..4]    = 0x%04X 0x%04X 0x%04X 0x%04X\r\n",
           hbuf[0], hbuf[1], hbuf[2], hbuf[3]);
    printf("       Input[10..12] = %u %u %u   (AIN0_mV AIN1_0.01mA AIN2_mV)\r\n",
           (unsigned)ibuf[0], (unsigned)ibuf[1], (unsigned)ibuf[2]);
    printf("       Disc[1..2]    = %u %u   (AIN1_Break, reserved)\r\n",
           (unsigned)dbuf[0], (unsigned)dbuf[1]);
#else
    printf("[MB]   Modbus disabled (USE_MODBUS not defined)\r\n");
#endif
}

/************************************************************
 * Function :   System_PrintBootInfo
 * Comment  :   上电/复位后通过 USART0(printf) 打印基本设备信息
 * Author   :   ZCode
 ************************************************************/
void System_PrintBootInfo(void)
{
    uint32_t flash_id = spi_flash_read_id();

    printf("\r\n");
    printf("================================================\r\n");
    printf("  CIMC Contest Device   Team: %s\r\n", TEAM_ID_STR);
    printf("  FW: %s   APP@0x%08X (%luKB)\r\n",
           FW_VERSION_STR, (unsigned)APP_BASE_ADDR,
           (unsigned long)(APP_SIZE_BYTES / 1024));
    printf("================================================\r\n");

    /* SPI Flash ID：W25Q 系列高字节 0xEF。0xEF4015 = W25Q16, 0xEF4017 = W25Q64 */
    printf("[FLASH] SPI Flash ID: 0x%06lX", (unsigned long)flash_id);
    if ((flash_id & 0xFF0000) == 0xEF0000)
    {
        uint32_t cap = (flash_id & 0xFF);          /* 容量编码：0x15=16Mb=2MB, 0x17=64Mb=8MB */
        printf(" (W25Q, %luMB)", (unsigned long)(cap / 8));
    }
    printf("\r\n");

    /* 设备参数 */
    printf("[DEV]  DeviceID=0x%04X   Baudrate=0x%02X(%lu)\r\n",
           (unsigned)Param_GetDeviceID(),
           (unsigned)Param_GetBaudrate(),
           (unsigned long)RS485_GetBaudrateValue());

    /* 存储（TF卡 + SRAM）*/
    System_PrintStorage();

    /* AD3344 三路采样 */
    System_PrintAD3344();

    /* Modbus 寄存器 */
    System_PrintModbus();

    printf("================================================\r\n\r\n");
}

/************************************************************
 * 5. Modbus 数据映射（国赛模式，主循环每 100ms 刷新）
 ************************************************************/

#ifdef USE_MODBUS
/* ===== Modbus 寄存器地址映射（内部 1-based = 赛题偏移 + 1）===== */
#define MB_ADDR_YEAR            1
#define MB_ADDR_MONTH           2
#define MB_ADDR_DAY             3
#define MB_ADDR_HOUR            4
#define MB_ADDR_MINUTE          5
#define MB_ADDR_SECOND          6
#define MB_ADDR_SLAVE_ID        17
#define MB_ADDR_BAUD            18
#define MB_ADDR_DATA_BITS       19
#define MB_ADDR_STOP_BITS       20
#define MB_ADDR_PARITY          21
#define MB_ADDR_CH0_RATIO       49
#define MB_ADDR_CH1_RATIO       51
#define MB_ADDR_CH2_RATIO       53
#define MB_ADDR_CH0_THRESHOLD   55
#define MB_ADDR_CH1_THRESHOLD   57
#define MB_ADDR_CH2_THRESHOLD   59
#define MB_INPUT_CH0            7
#define MB_INPUT_CH1            9
#define MB_INPUT_CH2            11

static uint8_t ParamBaudToCommCode(uint8_t baud)
{
    if (baud == 0x11) return 0;
    if (baud == 0x12) return 1;
    if (baud == 0x13) return 2;
    if (baud == 0x14) return 3;
    return 2;
}

static uint8_t CommCodeToParamBaud(uint8_t code)
{
    if (code == 0) return 0x11;
    if (code == 1) return 0x12;
    if (code == 2) return 0x13;
    if (code == 3) return 0x14;
    return 0x13;
}

static void Modbus_UpdateParamRegs(void)
{
    static uint8_t s_first = 1;
    uint16_t id;
    uint8_t baud_code;
    uint8_t data_bits;
    uint8_t stop_bits;
    uint8_t parity;
    float ch0r;
    float ch1r;
    float ch2r;
    float ch0t;
    float ch1t;
    float ch2t;

    id        = MB_GetHold(MB_ADDR_SLAVE_ID);
    baud_code = (uint8_t)MB_GetHold(MB_ADDR_BAUD);
    data_bits = (uint8_t)MB_GetHold(MB_ADDR_DATA_BITS);
    stop_bits = (uint8_t)MB_GetHold(MB_ADDR_STOP_BITS);
    parity    = (uint8_t)MB_GetHold(MB_ADDR_PARITY);
    ch0r = MB_GetFloat(MB_ADDR_CH0_RATIO);
    ch1r = MB_GetFloat(MB_ADDR_CH1_RATIO);
    ch2r = MB_GetFloat(MB_ADDR_CH2_RATIO);
    ch0t = MB_GetFloat(MB_ADDR_CH0_THRESHOLD);
    ch1t = MB_GetFloat(MB_ADDR_CH1_THRESHOLD);
    ch2t = MB_GetFloat(MB_ADDR_CH2_THRESHOLD);

    if (!s_first)
    {
        uint8_t need_reset = 0;

        if (id != Param_GetDeviceID() && RS485_Coexist_CheckModbusAddr(id))
        {
            Param_SetDeviceID(id);
            need_reset = 1;
        }
        if (baud_code <= 3 && baud_code != ParamBaudToCommCode(Param_GetBaudrate()))
        {
            Param_SetBaudrate(CommCodeToParamBaud(baud_code));
            need_reset = 1;
        }
        if (data_bits <= 1 && data_bits != Param_GetCommDataBits())
        {
            Param_SetCommDataBits(data_bits);
            need_reset = 1;
        }
        if (stop_bits <= 1 && stop_bits != Param_GetCommStopBits())
        {
            Param_SetCommStopBits(stop_bits);
            need_reset = 1;
        }
        if (parity <= 2 && parity != Param_GetCommParity())
        {
            Param_SetCommParity(parity);
            need_reset = 1;
        }
        if (ch0r != Param_GetCH0Ratio()) Param_SetCH0Ratio(ch0r);
        if (ch1r != Param_GetCH1Ratio()) Param_SetCH1Ratio(ch1r);
        if (ch2r != Param_GetCH2Ratio()) Param_SetCH2Ratio(ch2r);
        if (ch0t != Param_GetCH0Threshold()) Param_SetCH0Threshold(ch0t);
        if (ch1t != Param_GetCH1Threshold()) Param_SetCH1Threshold(ch1t);
        if (ch2t != Param_GetCH2Threshold()) Param_SetCH2Threshold(ch2t);

        if (need_reset)
        {
            delay_1ms(100);
            NVIC_SystemReset();
        }
    }
    else
    {
        s_first = 0;
    }

    MB_SetHold(MB_ADDR_SLAVE_ID, Param_GetDeviceID());
    MB_SetHold(MB_ADDR_BAUD, ParamBaudToCommCode(Param_GetBaudrate()));
    MB_SetHold(MB_ADDR_DATA_BITS, Param_GetCommDataBits());
    MB_SetHold(MB_ADDR_STOP_BITS, Param_GetCommStopBits());
    MB_SetHold(MB_ADDR_PARITY, Param_GetCommParity());
    MB_SetFloat(MB_ADDR_CH0_RATIO, Param_GetCH0Ratio());
    MB_SetFloat(MB_ADDR_CH1_RATIO, Param_GetCH1Ratio());
    MB_SetFloat(MB_ADDR_CH2_RATIO, Param_GetCH2Ratio());
    MB_SetFloat(MB_ADDR_CH0_THRESHOLD, Param_GetCH0Threshold());
    MB_SetFloat(MB_ADDR_CH1_THRESHOLD, Param_GetCH1Threshold());
    MB_SetFloat(MB_ADDR_CH2_THRESHOLD, Param_GetCH2Threshold());
}

static void Modbus_DataMap_Update(void)
{
    uint32_t unix_sec = Protocol_GetUnixTime();
    uint16_t sec   = unix_sec % 60U;
    uint16_t min   = (unix_sec / 60U) % 60U;
    uint16_t hour  = (unix_sec / 3600U) % 24U;
    uint16_t days  = unix_sec / 86400U;
    uint16_t year  = 1970;
    uint8_t  month = 0;
    uint8_t  day   = 0;
    uint16_t days_in_year;
    const uint8_t days_per_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint8_t i;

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

    {
        uint8_t leap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
        for (i = 0; i < 12; i++)
        {
            uint8_t dim = days_per_month[i];
            if (i == 1 && leap) dim = 29;
            if (days < dim)
            {
                month = (uint8_t)(i + 1);
                day   = (uint8_t)(days + 1);
                break;
            }
            days -= dim;
        }
    }

    MB_SetInput(MB_ADDR_YEAR, year);
    MB_SetInput(MB_ADDR_MONTH, month);
    MB_SetInput(MB_ADDR_DAY, day);
    MB_SetInput(MB_ADDR_HOUR, hour);
    MB_SetInput(MB_ADDR_MINUTE, min);
    MB_SetInput(MB_ADDR_SECOND, sec);

    MB_SetHold(MB_ADDR_YEAR, year);
    MB_SetHold(MB_ADDR_MONTH, month);
    MB_SetHold(MB_ADDR_DAY, day);
    MB_SetHold(MB_ADDR_HOUR, hour);
    MB_SetHold(MB_ADDR_MINUTE, min);
    MB_SetHold(MB_ADDR_SECOND, sec);

    MB_SetInputFloat(MB_INPUT_CH0, Sample_GetCH0());
    MB_SetInputFloat(MB_INPUT_CH1, Sample_GetCH1());
    MB_SetInputFloat(MB_INPUT_CH2, Sample_GetCH2());

    MB_SetCoil(1, (g_comm_mode == COMM_MODE_NORMAL) ? 1 : 0);
    MB_SetCoil(2, g_ad3344_ain1_break);

    MB_SetDisc(1, g_device_fault);
    MB_SetDisc(2, (Sample_GetCH0() > Param_GetCH0Threshold()) ? 1 : 0);
    MB_SetDisc(3, (Sample_GetCH1() > Param_GetCH1Threshold()) ? 1 : 0);
    MB_SetDisc(4, (Sample_GetCH2() > Param_GetCH2Threshold()) ? 1 : 0);

    Modbus_UpdateParamRegs();
}
#endif

/************************************************************
 * 6. 系统初始化（System_Init）
 ************************************************************/

void System_Init(void)
{
    SCB->VTOR = 0x08011000;
    systick_config();

    usart_init();
    spi_flash_init();

    Param_Init();
    usart_init_485();

    g_comm_mode = (Param_GetCommMode() == COMM_MODE_NORMAL) ? COMM_MODE_NORMAL : COMM_MODE_FACTORY;
    RS485_SetMode(g_comm_mode);
    {
        uint8_t fw[4] = {APP_FW_MAJOR, APP_FW_MINOR, APP_FW_BUILD, APP_FW_REV};
        Param_SetFirmwareVersion(fw);
    }

#ifdef USE_MODBUS
    if (g_comm_mode == COMM_MODE_NORMAL)
    {
        Modbus_Start();
    }
    else
    {
        (void)eMBDisable();
    }

    /* ───────── Modbus 通信链路调试固定值（默认关闭）─────────
     * 已接入真实数据映射（Modbus_DataMap_Update）。需要重新验证链路时
     * （换板子/改波特率后），把下方 #if 0 改 1 重编译，可让四类寄存器
     * 呈现可识别序列（Hold 0x0001↑ / Input 0x1001↑ / Coil 1010 / Disc 1100110011）。*/
#if 0
    {
        uint16_t buf16[16];
        uint16_t i;

        for (i = 0; i < REG_HOLD_SIZE; i++)  buf16[i] = (uint16_t)(i + 1);
        Set_Register(REG_HOLD, 1, buf16, REG_HOLD_SIZE);

        for (i = 0; i < REG_INPUT_SIZE; i++) buf16[i] = (uint16_t)(0x1000 + i + 1);
        Set_Register(REG_INPUT, 1, buf16, REG_INPUT_SIZE);

        for (i = 0; i < REG_COILS_SIZE; i++) buf16[i] = (i % 2 == 0) ? 1 : 0;
        Set_Register(REG_COILS, 1, buf16, REG_COILS_SIZE);

        for (i = 0; i < REG_DISC_SIZE; i++)  buf16[i] = ((i / 2) % 2 == 0) ? 1 : 0;
        Set_Register(REG_DISC, 1, buf16, REG_DISC_SIZE);
    }
#endif
#endif

    ADC_port_init();

    /* PA4 归属按模式切换（DAC0_OUT0 与 AD3344 CS 物理冲突，二选一）：
     *   初赛（无 USE_MODBUS）：启用 DAC，CH1 = DAC 设定值软回读
     *   国赛（有 USE_MODBUS）：AD3344 独占 PA4，DAC 不初始化 */
#ifndef USE_MODBUS
    my_dac_init();
#endif

    /* AD3344 初始化移到最后（所有其他 GPIO 初始化之后），
     * 避免 LED_Init 等函数重新配置 PA4-7 破坏 SPI0 引脚。*/

    RTC_Init();
    OLED_Init();

#ifdef USE_MODBUS
    /* Modbus 模式下不再跑自定义协议的收发演示 */
#else
    usart_recv_buf_485();
#endif

    Sample_Init();
    Alarm_Init();
    Report_Init();

    LED_Init();
    KEY_Init();

    /* 挂载 TF 卡（SDIO + FatFs）。未插卡时返回 0，不影响后续启动。
     * 只挂载，不自动写文件——TEST.TXT 自检和 DATA.CSV 周期记录都已关闭，
     * 避免把无意义的测试值塞进 TF 卡。
     * 需要重新验证 TF 卡链路时，把下方 #if 0 改成 1 即可恢复开机自检。 */
    if (FileOp_Init())
    {
#if 0
        FileOp_Test();   /* TF 卡自检：写 TEST.TXT + 读回打印 */
#endif
    }

    /* ★AD3344 初始化（国赛模式，必须放在所有 GPIO 初始化之后）★
     * PT100 已移除，AD3344 独占 SPI0/PA4-7/PB0。
     * 注意：必须在 LED_Init() 等可能碰 GPIOA 的函数之后调用，
     * 否则 PA4(CS)/PA5(SCK)/PA6(MISO)/PA7(MOSI) 的复用配置会被覆盖。
     * 初赛模式（无 USE_MODBUS）PA4 让给 DAC，跳过 AD3344。*/
#ifdef USE_MODBUS
    AD3344_PortInit();
    delay_1ms(50);
    if (AD3344_SelfTest() != 0)
    {
        g_device_fault = 1;
    }
#endif

    /* 上电打印基本设备信息：FLASH ID / 队伍编号 / TF卡 / SRAM /
     * 采样（国赛=AD3344三路，初赛=DAC设定值）/ 通信寄存器。*/
    System_PrintBootInfo();

    APP_SetState(APP_STATE_IDLE);
    APP_OLEDTask();

    delay_1ms(200);
    if (g_comm_mode == COMM_MODE_FACTORY)
    {
#ifdef COEXIST_BOOT_HEARTBEAT
        delay_1ms(2000);
#endif
        Protocol_SendHeartbeat();
    }
}

void CH2_LED(void)
{
	if(g_ad3344_ain1_break == 0)
	{
		LED5_OFF();
	}
	else
	{
		LED5_ON();
	}
}

//断线检测
/************************************************************
 * 7. 主循环（UsrFunction）
 ************************************************************/

void UsrFunction(void)
{

    while (1)
    {
				CH2_LED();
        adc_proc();

        if (g_key_tick >= 20)
        {
            g_key_tick = 0;
            APP_KeyTask();
        }

#ifdef USE_MODBUS
        if (g_comm_mode == COMM_MODE_NORMAL)
        {
            eMBPoll();

            if (g_mb_tick >= 100)
            {
                g_mb_tick = 0;
                Modbus_DataMap_Update();
            }
        }
#endif

        if (g_comm_mode == COMM_MODE_FACTORY)
        {
            Protocol_Task();
            Report_Task();
        }

        /* 每 1 秒把三路采样值追加写入 TF 卡 DATA.CSV（默认关闭）。
         * 现场开启：调用 FileOp_LogStart()，或把 file_op.h 的
         * TF_LOG_DEFAULT_ENABLE 改为 1；仅挂载且开启时才写。 */
        if (g_file_tick >= 1000)
        {
            g_file_tick = 0;
#ifdef USE_MODBUS
            FileOp_LogSample(Protocol_GetUnixTime(),
                             g_ad3344_ain0_v, g_ad3344_ain1_i, g_ad3344_ain2_v);
#else
            FileOp_LogSample(Protocol_GetUnixTime(),
                             Sample_GetCH0(), Sample_GetCH1(), Sample_GetCH2());
#endif
        }
        if (g_oled_tick >= 200)
        {
            g_oled_tick = 0;
            APP_OLEDTask();
        }

        /* AD3344 三路周期采样（国赛模式）：每 200ms 读一次。
         * AIN0/AIN2 = 0-10V 电压，AIN1 = 4-20mA 电流 + 断线检测。
         * 单次转换约 20ms，三路共 60ms，放在 200ms 节拍里不影响主循环。
         * 初赛模式 AD3344 未启用，跳过（CH1 用 DAC 软回读，无需周期采样）。*/
#ifdef USE_MODBUS
        if (g_pt100_tick >= 200)
        {
            uint8_t break_now = 0;

            g_pt100_tick = 0;
            g_ad3344_ain0_v = AD3344_GetVoltage_AIN0(NULL);
            g_ad3344_ain2_v = AD3344_GetVoltage_AIN2(NULL);
            g_ad3344_ain1_i = AD3344_GetCurrent_AIN1(&break_now);

            if (break_now)
            {
                if (g_break_low_count < AIN1_BREAK_DEBOUNCE_CNT)
                {
                    g_break_low_count++;
                }
                if (g_break_low_count >= AIN1_BREAK_DEBOUNCE_CNT)
                {
                    g_ad3344_ain1_break = 1;
                }
            }
            else
            {
                g_break_low_count = 0;
                g_ad3344_ain1_break = 0;
            }
        }
#endif

        if (g_led_tick >= 1000)
        {
            g_led_tick = 0;
            APP_LEDTask();
        }

        if (g_alarm_tick >= 500)
        {
            g_alarm_tick = 0;
            Alarm_Task();
        }
    }
		
		
		
}

/****************************End*****************************/
