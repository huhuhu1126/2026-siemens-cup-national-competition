/************************************************************
 * 文件：AD3344.c
 * 功能：GD30AD3344 自检/调试驱动（国赛 0-10V / 4-20mA 采样板）
 * 详见 AD3344.h 头部说明。
 *
 * ★本次调试聚焦：AIN0(0-10V) + AIN1(4-20mA)
 * ★本驱动独占 SPI0/PA4-7/PB0（PT100 通道已移除）。
 *   自检采用轮询方式（启动转换→延时→读），不依赖 DRDY 中断。
 ************************************************************/

#include "AD3344.h"

/************************* 内部宏 *************************/
/* 采样使用的 PGA 量程。
 * 国赛板前端运放由 3.3V 供电，输出范围 0-3.3V（实测：10V→3.0V）。
 * 用 ±4.096V 量程可完整覆盖 0-3.3V，且分辨率比 ±6.144V 更高：
 *   ±6.144V → LSB=187.5uV
 *   ±4.096V → LSB=125uV  （分辨率提升 33%）
 */
#define SELFTEST_PGA            ADS_PGA_4096
#define SELFTEST_DR             ADS_DR_100SPS
#define SELFTEST_CONVERT_MS     20   /* 100SPS→约10ms，留 2x 余量 */

/************************ 函数定义 ************************/

/**
 * @brief  初始化 SPI0 + CS(PA4) + DRDY(PB0 输入备用)
 * @note   SPI 配置：模式1(CPOL=0/CPHA=1)、8位帧、MSB先、预分频32。
 *         AD3344/ADS1118 要求 SPI Mode 1：SCLK 空闲低，下降沿采样 DOUT。
 *         GD32 宏对应：SPI_CK_PL_LOW_PH_2EDGE（CKPH=1=第2沿采样=CPHA=1）。
 *         注意：PH_1EDGE 是 CPHA=0(Mode 0)，PH_2EDGE 才是 CPHA=1(Mode 1)，
 *            容易望文生义用反——曾因用 1EDGE 导致读到数据整体右移 1 位。
 *         APB2=84MHz/32≈2.6MHz < 4MHz（手册上限），安全。
 */
void AD3344_PortInit(void)
{
    spi_parameter_struct spi_init_struct;

    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_SPI0);

    /* SCK(PA5)/MISO(PA6)/MOSI(PA7) 复用 AF5 */
    gpio_af_set(GPIOA, GPIO_AF_5, GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE,
                  GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ,
                            GPIO_PIN_5 | GPIO_PIN_7);

    /* CS(PA4) 推挽，初始高 */
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_4);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_4);
    GPIO_BOP(GPIOA) = GPIO_PIN_4;

    /* DRDY(PB0) 输入（备用，自检不强制要求接线）*/
    gpio_mode_set(GPIOB, GPIO_MODE_INPUT, GPIO_PUPD_NONE, GPIO_PIN_0);

    spi_struct_para_init(&spi_init_struct);
    spi_init_struct.trans_mode           = SPI_TRANSMODE_FULLDUPLEX;
    spi_init_struct.device_mode          = SPI_MASTER;
    spi_init_struct.frame_size           = SPI_FRAMESIZE_8BIT;
    spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_2EDGE; /* Mode1: CPOL=0,CPHA=1,下降沿采样 */
    spi_init_struct.nss                  = SPI_NSS_SOFT;
    spi_init_struct.prescale             = SPI_PSC_32;
    spi_init_struct.endian               = SPI_ENDIAN_MSB;
    spi_disable(ADS_SPI);
    spi_init(ADS_SPI, &spi_init_struct);
    spi_enable(ADS_SPI);
}

/**
 * @brief  SPI 全双工收发 16 位（CS 自动控制）
 * @note   8 位帧拼接方式。
 *         CS 拉低→发高8位→发低8位→CS 拉高。
 */
uint16_t AD3344_SPI_Xfer16(uint16_t tx)
{
    uint8_t tx_hi = (uint8_t)(tx >> 8);
    uint8_t tx_lo = (uint8_t)(tx & 0xFF);
    uint8_t rx_hi, rx_lo;

    GPIO_BC(ADS_CS_PORT) = ADS_CS_PIN;   /* CS 拉低 */

    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_TBE));
    spi_i2s_data_transmit(ADS_SPI, tx_hi);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_RBNE));
    rx_hi = spi_i2s_data_receive(ADS_SPI);

    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_TBE));
    spi_i2s_data_transmit(ADS_SPI, tx_lo);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_RBNE));
    rx_lo = spi_i2s_data_receive(ADS_SPI);

    GPIO_BOP(ADS_CS_PORT) = ADS_CS_PIN;  /* CS 拉高 */

    return ((uint16_t)rx_hi << 8) | rx_lo;
}

/**
 * @brief  启动一次单次转换
 * @note   流程：先写 config（NOP=01），再写 config|OS=1 触发转换。
 */
void AD3344_StartSingle(uint16_t mux, uint16_t pga, uint16_t dr)
{
    uint16_t cfg;

    cfg = ADS_MODE_SINGLE
        | (mux & 0x7000)
        | (pga & 0x0E00)
        | (dr   & 0x00E0)
        | ADS_PULLUP_ENABLE
        | ADS_NOP_WRITE;             /* NOP=01，允许写配置 */

    AD3344_SPI_Xfer16(cfg);           /* 写配置 */
    AD3344_SPI_Xfer16(cfg | ADS_OS_START);  /* 再写一次，置 OS=1 启动 */
}

/**
 * @brief  轮询读取：启动转换→延时→读结果
 * @param  pga_lsb  对应 PGA 的 LSB（V）
 * @param  volt     输出换算后电压（V），可为 NULL
 * @return 16位补码原始码（已正确符号扩展）
 */
int16_t AD3344_ReadPolling(uint16_t mux, uint16_t pga, uint16_t dr,
                           float pga_lsb, float *volt)
{
    uint16_t raw;
    int16_t  code;

    /* 多通道切换时，MUX 输入电容上有上一通道的残余电荷，
     * 第一次转换结果会受影响（串扰）。先丢弃一次转换，让输入充分建立。
     * 单次模式下每次 StartSingle 约 20ms，多花一次转换时间值得。*/
    AD3344_StartSingle(mux, pga, dr);
    delay_1ms(SELFTEST_CONVERT_MS);
    AD3344_SPI_Xfer16(0x0000);           /* 丢弃第一次结果 */

    /* 正式读取 */
    AD3344_StartSingle(mux, pga, dr);
    delay_1ms(SELFTEST_CONVERT_MS);

    raw  = AD3344_SPI_Xfer16(0x0000);
    code = (int16_t)raw;            /* ★16位二进制补码正确符号扩展 */

    if (volt != NULL)
    {
        *volt = (float)code * pga_lsb;
    }
    return code;
}

/**
 * @brief  配置寄存器回读（32 位传输周期）
 * @param  write_cfg  要写入的配置字（NOP 需为 01）
 * @return 回读到的配置寄存器值（OS 位读回恒为0）
 * @note   手册 7.5.8：32位周期 = 前16位(写配置+读结果) + 后16位(配置回读)。
 *         CS 全程保持低，连续 32 个 SCLK。
 */
uint16_t AD3344_ReadbackConfig(uint16_t write_cfg)
{
    uint8_t t1, t2, r3, r4;

    t1 = (uint8_t)(write_cfg >> 8);
    t2 = (uint8_t)(write_cfg & 0xFF);

    GPIO_BC(ADS_CS_PORT) = ADS_CS_PIN;   /* CS 拉低 */

    /* 前 16 位：写配置（读到的转换结果忽略）*/
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_TBE));
    spi_i2s_data_transmit(ADS_SPI, t1);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_RBNE));
    spi_i2s_data_receive(ADS_SPI);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_TBE));
    spi_i2s_data_transmit(ADS_SPI, t2);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_RBNE));
    spi_i2s_data_receive(ADS_SPI);

    /* 后 16 位：读配置回读（DIN 发 0 即可）*/
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_TBE));
    spi_i2s_data_transmit(ADS_SPI, 0x00);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_RBNE));
    r3 = spi_i2s_data_receive(ADS_SPI);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_TBE));
    spi_i2s_data_transmit(ADS_SPI, 0x00);
    while (RESET == spi_i2s_flag_get(ADS_SPI, SPI_FLAG_RBNE));
    r4 = spi_i2s_data_receive(ADS_SPI);

    GPIO_BOP(ADS_CS_PORT) = ADS_CS_PIN;  /* CS 拉高 */

    return ((uint16_t)r3 << 8) | r4;
}

float AD3344_PGA2LSB(uint16_t pga)
{
    switch (pga & 0x0E00)
    {
        case ADS_PGA_6144: return ADS_LSB_6144;
        case ADS_PGA_4096: return ADS_LSB_4096;
        case ADS_PGA_2048: return ADS_LSB_2048;
        case ADS_PGA_1024: return ADS_LSB_1024;
        default:           return ADS_LSB_6144;
    }
}

const char *AD3344_MUX2Str(uint16_t mux)
{
    switch (mux & 0x7000)
    {
        case ADS_MUX_AIN0_AIN1: return "AIN0-AIN1 diff";
        case ADS_MUX_AIN0_AIN3: return "AIN0-AIN3 diff";
        case ADS_MUX_AIN1_AIN3: return "AIN1-AIN3 diff";
        case ADS_MUX_AIN2_AIN3: return "AIN2-AIN3 diff";
        case ADS_MUX_AIN0_GND:  return "AIN0/GND     ";
        case ADS_MUX_AIN1_GND:  return "AIN1/GND     ";
        case ADS_MUX_AIN2_GND:  return "AIN2/GND     ";
        case ADS_MUX_AIN3_GND:  return "AIN3/GND     ";
        default:                return "Unknown      ";
    }
}

/**
 * @brief  AD3344 自检主函数（串口 115200 输出）
 * @return 失败位掩码：bit0=SPI回读失败 bit2=两路全0 bit3=两路全FF
 *
 * 自检分两步：
 *   第1步：SPI 链路验证——配置回读，看是否 = 写入值
 *   第2步：AIN0/AIN1 各读一次，看原始码是否合理
 */
uint32_t AD3344_SelfTest(void)
{
    uint32_t fail = 0;
    uint16_t rd_cfg, test_cfg;
    float    lsb = AD3344_PGA2LSB(SELFTEST_PGA);
    int16_t  code0, code1;
    float    v0, v1;

    printf("\r\n");
    printf("========================================\r\n");
    printf("  GD30AD3344 Self-Test  (team 2026812995)\r\n");
    printf("========================================\r\n");
    printf("[INFO] SPI0: SCK=PA5 MISO=PA6 MOSI=PA7 CS=PA4\r\n");
    printf("[INFO] SelfTest PGA=+-%.3fV DR=100SPS LSB=%.2fuV\r\n",
           lsb * 32768.0f, lsb * 1e6f);
    printf("[INFO] Channels: AIN0(0-10V), AIN1(4-20mA)\r\n");

    /* ---- 第1步：SPI 回读验证 ---- */
    printf("\r\n[STEP1] SPI link check (config readback)...\r\n");
    test_cfg = ADS_MUX_AIN0_GND | SELFTEST_PGA | ADS_MODE_SINGLE
             | SELFTEST_DR | ADS_PULLUP_ENABLE | ADS_NOP_WRITE;
    printf("       write cfg = 0x%04X\r\n", test_cfg);
    rd_cfg = AD3344_ReadbackConfig(test_cfg);
    printf("       read  cfg = 0x%04X\r\n", rd_cfg);
    /* 比较时屏蔽 OS(位15,读回0) 和 bit0(读回1) */
    if ((rd_cfg & 0x7FFE) == (test_cfg & 0x7FFE))
    {
        printf("       [PASS] Readback matches. SPI link OK.\r\n");
    }
    else
    {
        printf("       [FAIL] Mismatch! Check: wiring / CS / SPI-mode / power.\r\n");
        fail |= 0x01;
    }

    /* ---- 第2步：AIN0 / AIN1 实测 ---- */
    printf("\r\n[STEP2] Channel sampling (single-shot polling)...\r\n");
    code0 = AD3344_ReadPolling(ADS_MUX_AIN0_GND, SELFTEST_PGA, SELFTEST_DR, lsb, &v0);
    delay_1ms(5);
    code1 = AD3344_ReadPolling(ADS_MUX_AIN1_GND, SELFTEST_PGA, SELFTEST_DR, lsb, &v1);

    printf("  AIN0(0-10V) raw=%+6d (0x%04X)  volt=%+7.4f V\r\n",
           code0, (uint16_t)code0, v0);
    printf("  AIN1(4-20mA) raw=%+6d (0x%04X)  volt=%+7.4f V\r\n",
           code1, (uint16_t)code1, v1);

    if (code0 == 0 && code1 == 0)
    {
        printf("\r\n[WARN] Both channels = 0x0000. Possible: no input signal,\r\n");
        printf("       or front-end unpowered, or MUX/PGA wrong.\r\n");
        fail |= 0x04;
    }
    if ((uint16_t)code0 == 0xFFFF && (uint16_t)code1 == 0xFFFF)
    {
        printf("\r\n[WARN] Both channels = 0xFFFF. Possible: input over-range\r\n");
        printf("       (signal beyond -FS), or wiring short to rail.\r\n");
        fail |= 0x08;
    }

    /* ---- 汇总 ---- */
    printf("\r\n----------------------------------------\r\n");
    if (fail == 0)
    {
        printf("[RESULT] PASS - SPI OK, AIN0/AIN1 returning data.\r\n");
        printf("  Next: feed known signal (e.g. 5.000V to AIN0, 12mA to AIN1),\r\n");
        printf("        run AD3344_Sample2_Loop() to calibrate scale factor.\r\n");
    }
    else
    {
        printf("[RESULT] FAIL mask=0x%02X (bit0=SPI,bit2=all-0,bit3=all-F)\r\n",
               (unsigned)fail);
    }
    printf("========================================\r\n\r\n");

    return fail;
}

/**
 * @brief  读取 AIN0 并换算为端子实际电压（0-10V）
 * @param  v_ad  非 NULL 时，输出 AD3344 输入脚电压（V），供调试/校验
 * @return 端子实际输入电压（V）= v_ad / AIN0_GAIN
 * @note   每次调用执行一次单次转换（约 20ms）。
 *         前端增益 AIN0_GAIN 已实测标定（5V/10V 两点均=0.30）。
 */
float AD3344_GetVoltage_AIN0(float *v_ad)
{
    float  lsb  = AD3344_PGA2LSB(SELFTEST_PGA);
    float  v    = 0.0f;

    AD3344_ReadPolling(ADS_MUX_AIN0_GND, SELFTEST_PGA, SELFTEST_DR, lsb, &v);

    if (v_ad != NULL)
    {
        *v_ad = v;
    }
    return v * AIN0_GAIN_INV;
}

/**
 * @brief  读取 AIN2 并换算为端子实际电压（0-10V 第2路）
 * @param  v_ad  非 NULL 时，输出 AD3344 输入脚电压（V）
 * @return 端子实际输入电压（V）= v_ad / AIN2_GAIN
 * @note   与 AIN0 相同的调理电路，增益 0.30。
 *         实测（2026-08-09）：独立 10V → AIN2 脚 3.0V，v_in=10.0V。
 */
float AD3344_GetVoltage_AIN2(float *v_ad)
{
    float  lsb  = AD3344_PGA2LSB(SELFTEST_PGA);
    float  v    = 0.0f;

    AD3344_ReadPolling(ADS_MUX_AIN2_GND, SELFTEST_PGA, SELFTEST_DR, lsb, &v);

    if (v_ad != NULL)
    {
        *v_ad = v;
    }
    return v * AIN2_GAIN_INV;
}

/**
 * @brief  读取 AIN3 并换算为端子实际电压（预留第4路，默认增益 0.30）
 * @note   ★国赛未标定：如采样板实际接线 AIN3，需重新标定 AIN3_GAIN 后启用。
 */
float AD3344_GetVoltage_AIN3(float *v_ad)
{
    float  lsb  = AD3344_PGA2LSB(SELFTEST_PGA);
    float  v    = 0.0f;

    AD3344_ReadPolling(ADS_MUX_AIN3_GND, SELFTEST_PGA, SELFTEST_DR, lsb, &v);

    if (v_ad != NULL)
    {
        *v_ad = v;
    }
    return v * AIN3_GAIN_INV;
}

/**
 * @brief  读取 AIN1 并换算为端子实际电流（4-20mA）
 * @param  is_break  非 NULL 时，输出断线状态（1=断线，0=正常）
 * @return 端子实际电流（mA），已修正零点偏置
 * @note   换算：I = v_ad × 10 - 0.18（实测标定）
 *         调理电路：4mA→0.4V, 20mA→2.0V
 *         断线：I < 3.5mA 判定断线（国赛要求）
 */
float AD3344_GetCurrent_AIN1(volatile uint8_t *is_break)
{
    float  lsb  = AD3344_PGA2LSB(SELFTEST_PGA);
    float  v    = 0.0f;
    float  i_ma;

    AD3344_ReadPolling(ADS_MUX_AIN1_GND, SELFTEST_PGA, SELFTEST_DR, lsb, &v);

    i_ma = v * AIN1_K + AIN1_B;   /* I(mA) = v_ad × 10 - 0.18 */

    if (is_break != NULL)
    {
        *is_break = (i_ma < AIN1_BREAK_THRESHOLD) ? 1 : 0;
    }
    return i_ma;
}

/**
 * @brief  AIN0（0-10V）连续采样 + 实际电压换算
 * @note   死循环，仅供调试标定。每 ~400ms 打印一组。
 *         增益宏 AIN0_GAIN / AIN0_GAIN_INV 定义在 AD3344.h。
 */
void AD3344_Sample2_Loop(void)
{
    float lsb = AD3344_PGA2LSB(SELFTEST_PGA);

    printf("\r\n# AIN0(0-10V) calibration. PGA=+-%.3fV LSB=%.2fuV gain=%.3f\r\n",
           lsb * 32768.0f, lsb * 1e6f, AIN0_GAIN);
    printf("# v_ad=AD3344脚电压, v_in=端子实际电压(=v_ad/gain)\r\n");
    printf("# 用万用表测端子电压, 对比 v_in 是否一致\r\n");
    printf("# raw       v_ad(V)    v_in(V)\r\n");
    printf("# -------- ---------- ----------\r\n");

    while (1)
    {
        float v_ad = 0.0f;
        float i_ma;
        int16_t c = AD3344_ReadPolling(ADS_MUX_AIN1_GND, SELFTEST_PGA,
                                       SELFTEST_DR, lsb, &v_ad);
        i_ma = v_ad * 10.0f;   /* 4-20mA: v_ad=0.1*I, 故 I=v_ad*10 */
        printf("AIN1 raw=%+6d v_ad=%.4fV  I=%.3fmA\r\n", c, v_ad, i_ma);
        delay_1ms(400);
    }
}

/**
 * @brief  三路批量采样（AIN0/AIN1/AIN2，AIN3 未实现）
 * @note   依次调用三路单次转换接口，总耗时约 60ms。
 *         参数传 NULL 表示不需要该通道结果。
 */
uint8_t AD3344_SampleAll(float *v0, float *i1, uint8_t *brk, float *v2)
{
    if (v0 != NULL)
    {
        *v0 = AD3344_GetVoltage_AIN0(NULL);
    }
    if (i1 != NULL)
    {
        *i1 = AD3344_GetCurrent_AIN1(brk);
    }
    else if (brk != NULL)
    {
        /* 调用方只要断线状态时，仍需读一次 AIN1 */
        (void)AD3344_GetCurrent_AIN1(brk);
    }
    if (v2 != NULL)
    {
        *v2 = AD3344_GetVoltage_AIN2(NULL);
    }
    return 1;
}
