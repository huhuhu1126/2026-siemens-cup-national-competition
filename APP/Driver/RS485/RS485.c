/************************************************************
 * 版权：2025CIMC Copyright。
 * 文件：usart.c
 * 作者: Jialei Zhao
 * 平台: 2025CIMC IHD-V04
 * 版本: Jialei Zhao     2025/12/30     V0.01    original
 * 更新: 双协议共存    2026/08/12     V1.00
 *
 * USART1 / RS485 单口双协议驱动：
 *   - 定义 USE_MODBUS  （国赛）：自定义 ASCII Hex 协议 + FreeModbus RTU
 *     在同一根 485 线上共存，按首字节分流接收，发送走统一队列互斥。
 *   - 不定义 USE_MODBUS（初赛）：仅自定义 ASCII Hex 协议，行为与原版一致。
 *
 * 接收分流规则：
 *   - 一帧的第一个字节等于 PROTOCOL_HEAD_ASCII0（默认 'A'=0x41）
 *     -> 判为自定义协议（帧头 A5B6）
 *   - 其余情况                    -> 喂给 FreeModbus RTU
 *   - 因此共存模式下 Modbus 从站地址禁止等于 PROTOCOL_HEAD_ASCII0
 *     （见 RS485_Coexist_CheckModbusAddr）
 *
 * 发送仲裁规则：
 *   - 自定义协议发送（printf_485）先等总线空闲再整帧排队；
 *   - FreeModbus 应答由 TBE 中断逐字节驱动，与自定义帧不会交错；
 *   - 485 半双工：发送期间关闭 RBNE/IDLE，发送完（TC）自动切回接收。
************************************************************/


#include "RS485.h"

/************************ 变量定义 ************************/
__IO uint8_t usart_recvSuccess_flag = 1;

uint8_t recv_buf[128];
uint8_t recv_len = 0;
uint8_t recv_real_buf_485[128];
uint8_t recv_real_len_485 = 0;
uint8_t recv_flag_485 = 0;
uint8_t usart_led_state = 0;

uint8_t uart_buffer[128];

/* ---------- 统一发送队列（自定义协议与 Modbus 共用） ---------- */
/* Modbus RTU 最大帧 256 字节，留足余量避免应答帧入队失败 */
#define RS485_TX_BUF_SIZE  512

static uint8_t  s_tx_buf[RS485_TX_BUF_SIZE];
static volatile uint16_t s_tx_head = 0;
static volatile uint16_t s_tx_tail = 0;
static volatile uint8_t  s_tx_active = 0;    /* 1: DE=发送，TBE/TC 链进行中 */
static volatile uint8_t  s_modbus_armed = 0; /* 1: FreeModbus 应答帧进行中 */
static comm_mode_t       s_mode = COMM_MODE_NORMAL;

/* 双协议接收分流状态 */
#ifdef USE_MODBUS
static volatile uint8_t s_rx_custom = 0;     /* 当前字节属于自定义 ASCII 帧 */
#endif

/* FreeModbus 移植层钩子（portserial.c 实现） */
extern void Modbus_FeedRxByte(uint8_t byte);
extern void Modbus_TxReady(void);

/************************ 函数定义 ************************/
//波特率索引转实际波特率，Param 与 eMBInit 共用
uint32_t RS485_GetBaudrateValue(void)
{
    uint8_t baud = Param_GetBaudrate();

    if(baud == 0x11) return 4800U;
    if(baud == 0x12) return 9600U;
    if(baud == 0x13) return 19200U;
    if(baud == 0x14) return 115200U;

    return 19200U;
}

void usart_init_485(void)
{
    nvic_irq_enable(USART1_IRQn, 5, 0);
    rcu_periph_clock_enable(USARTX_RCU);
    rcu_periph_clock_enable(USART_PIN_RCU);
    rcu_periph_clock_enable(USART_485_CS_RCU);

    gpio_mode_set(USART_485_CS_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLDOWN, USARTX_485_CS_Pin);
    gpio_output_options_set(USART_485_CS_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, USARTX_485_CS_Pin);

    gpio_af_set(USART_PORT, GPIO_AF_7, USART_TX_Pin);
    gpio_mode_set(USART_PORT, GPIO_MODE_AF, GPIO_PUPD_NONE, USART_TX_Pin);
    gpio_output_options_set(USART_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, USART_TX_Pin);

    gpio_af_set(USART_PORT, GPIO_AF_7, USART_RX_Pin);
    gpio_mode_set(USART_PORT, GPIO_MODE_AF, GPIO_PUPD_NONE, USART_RX_Pin);
    gpio_output_options_set(USART_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, USART_RX_Pin);

    usart_deinit(USART);
    usart_baudrate_set(USART, RS485_GetBaudrateValue());
    usart_transmit_config(USART, USART_TRANSMIT_ENABLE);
    usart_receive_config(USART, USART_RECEIVE_ENABLE);

    /* 中断统一由本文件的 USART1_IRQHandler 管理。
     * 初赛（无 USE_MODBUS）：此处直接使能 RBNE/IDLE 开始收自定义帧。
     * 国赛（USE_MODBUS）：RBNE/IDLE 由 eMBEnable -> vMBPortSerialEnable 使能，
     * 保证 FreeModbus 栈就绪后才开始收数据。 */
#ifndef USE_MODBUS
    usart_interrupt_enable(USART, USART_INT_RBNE);
    usart_interrupt_enable(USART, USART_INT_IDLE);
#endif
    usart_enable(USART);

    s_tx_head = 0;
    s_tx_tail = 0;
    s_tx_active = 0;
    s_modbus_armed = 0;
#ifdef USE_MODBUS
    s_rx_custom = 0;
#endif
}

void RS485_SetMode(comm_mode_t mode)
{
    s_mode = mode;
    recv_len = 0;
    recv_real_len_485 = 0;
    recv_flag_485 = 0;
#ifdef USE_MODBUS
    s_rx_custom = 0;
#endif
}

/* ---------- 统一发送队列 API ---------- */

/* 总线是否忙（含正在发送、Modbus 应答中、队列里还有数据） */
uint8_t RS485_IsTxBusy(void)
{
    return (s_tx_active || s_modbus_armed || (s_tx_head != s_tx_tail));
}

/* 启动物理发送链：置 DE=发送、关接收中断、开 TBE。
 * 仅在队列非空或 Modbus 已武装时由上层调用。 */
static void RS485_TxStartChain(void)
{
    if (s_tx_active) return;
    if (s_tx_head == s_tx_tail && !s_modbus_armed) return;

    s_tx_active = 1;
    usart_485_CS(USARTX_485_Send);
    usart_interrupt_disable(USART, USART_INT_RBNE);
    usart_interrupt_disable(USART, USART_INT_IDLE);
    usart_interrupt_enable(USART, USART_INT_TBE);
}

/* 排队发送 len 字节；返回 1=成功，0=队列满/空指针 */
uint8_t RS485_TxEnqueue(const uint8_t *data, uint16_t len)
{
    uint16_t i;
    uint8_t  ok = 1;

    if (data == NULL) return 0;
    if (len == 0) return 1;
    if (len >= RS485_TX_BUF_SIZE) return 0;

    NVIC_DisableIRQ(USART1_IRQn);
    for (i = 0; i < len; i++)
    {
        uint16_t next = (uint16_t)((s_tx_tail + 1) % RS485_TX_BUF_SIZE);
        if (next == s_tx_head)
        {
            ok = 0;
            break;
        }
        s_tx_buf[s_tx_tail] = data[i];
        s_tx_tail = next;
    }
    NVIC_EnableIRQ(USART1_IRQn);

    if (ok)
    {
        RS485_TxStartChain();
    }
    return ok;
}

/* 单字节入队（FreeModbus xMBPortSerialPutByte 使用）。
 * 插到队首，保证 Modbus 应答优先于自定义帧，不被长帧堵住。 */
uint8_t RS485_TxEnqueueByte(uint8_t byte)
{
    uint8_t ok = 1;

    NVIC_DisableIRQ(USART1_IRQn);
    {
        uint16_t next = (uint16_t)((s_tx_head - 1 + RS485_TX_BUF_SIZE) % RS485_TX_BUF_SIZE);
        if (next == s_tx_tail)
        {
            ok = 0;
        }
        else
        {
            s_tx_head = next;
            s_tx_buf[s_tx_head] = byte;
        }
    }
    NVIC_EnableIRQ(USART1_IRQn);

    if (ok)
    {
        RS485_TxStartChain();
    }
    return ok;
}

/* 等待总线完全空闲；timeout_ms=0 表示一直等。返回 1=空闲 */
uint8_t RS485_WaitTxIdle(uint32_t timeout_ms)
{
    uint32_t ms = 0;

    while (RS485_IsTxBusy())
    {
        delay_1ms(1);
        ms++;
        if (timeout_ms && ms >= timeout_ms) return 0;
    }
    return 1;
}

/* FreeModbus 应答开始：武装 Modbus 发送窗口并拉起发送链 */
void RS485_TxBegin(void)
{
    s_modbus_armed = 1;
    RS485_TxStartChain();
}

/* FreeModbus 应答结束：解除武装；若发送链已结束则立即切回接收 */
void RS485_TxEnd(void)
{
    s_modbus_armed = 0;

    if (!s_tx_active)
    {
        usart_485_CS(USARTX_485_Receive);
        usart_interrupt_enable(USART, USART_INT_RBNE);
        usart_interrupt_enable(USART, USART_INT_IDLE);
    }
}

/* 通用 485 发送（自定义协议帧/文本）。
 * 阻塞等待总线空闲（最长 100ms），超时丢弃，防止死锁。 */
void printf_485(uint8_t* str)
{
    uint16_t len;

    if (str == NULL) return;
    len = strlen((char *)str);
    if (len == 0) return;
    if (len >= RS485_TX_BUF_SIZE) return;

    if (!RS485_WaitTxIdle(100)) return;
    RS485_TxEnqueue(str, len);
}

/* 取走一帧自定义协议原始数据（ASCII 字符，未过滤空格/回车） */
uint8_t RS485_GetCustomFrame(uint8_t *out, uint16_t max_len, uint16_t *out_len)
{
    uint16_t n;

    if (recv_flag_485 == 0) return 0;

    n = recv_real_len_485;
    if (n > max_len) n = max_len;
    if (out && n) memcpy(out, recv_real_buf_485, n);

    recv_flag_485 = 0;
    recv_real_len_485 = 0;
    if (out_len) *out_len = n;
    return 1;
}

/* 共存模式 Modbus 从站地址校验：1..247 且不等于自定义协议帧首字节 */
uint8_t RS485_Coexist_CheckModbusAddr(uint16_t addr)
{
    if (addr == 0 || addr > 247) return 0;
    if (addr == PROTOCOL_HEAD_ASCII0) return 0;
    return 1;
}

/************************ 回显调试（初赛演示用） ************************/
void usart_recv_buf_485(void)
{
    if (recv_flag_485)
    {
        sprintf((char *)uart_buffer, "485_RECV_OK\r\n");
        printf_485(uart_buffer);
        printf_485(recv_real_buf_485);
        recv_flag_485 = 0;
    }
}

void usart_485_CS(uint8_t cs)
{
    if (cs == 1)
    {
        gpio_bit_set(USART_485_CS_PORT, USARTX_485_CS_Pin);
    }
    else
    {
        gpio_bit_reset(USART_485_CS_PORT, USARTX_485_CS_Pin);
    }
}

/* ============================================================
 * USART1 统一中断：
 *   TX：统一队列 -> TBE 逐字节发送 -> TC 切回接收
 *   RX：双协议分流（USE_MODBUS）或纯自定义收帧
 *   IDLE：自定义帧结束（Modbus 帧由 FreeModbus t3.5 定时器定帧）
 * ============================================================ */
void USART1_IRQHandler(void)
{
    /* ---------- 发送 ---------- */
    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_TBE))
    {
#ifdef USE_MODBUS
        if (s_modbus_armed)
        {
            /* Modbus 应答优先：状态机把下一字节插到队首 */
            Modbus_TxReady();
        }
#endif
        if (s_tx_head != s_tx_tail)
        {
            uint8_t b = s_tx_buf[s_tx_head];
            s_tx_head = (uint16_t)((s_tx_head + 1) % RS485_TX_BUF_SIZE);
            usart_data_transmit(USART, b);
        }
        else
        {
            /* 队列空且无 Modbus 应答：停止 TBE，等 TC 完成后切回接收 */
            usart_interrupt_disable(USART, USART_INT_TBE);
            usart_interrupt_enable(USART, USART_INT_TC);
        }
    }

    /* ---------- 发送完成 ---------- */
    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_TC))
    {
        usart_interrupt_flag_clear(USART, USART_INT_FLAG_TC);
        usart_interrupt_disable(USART, USART_INT_TC);
        s_tx_active = 0;
        usart_485_CS(USARTX_485_Receive);
        usart_interrupt_enable(USART, USART_INT_RBNE);
        usart_interrupt_enable(USART, USART_INT_IDLE);
        /* 若此时已有 Modbus 应答武装/自定义帧排队，立即重新拉起发送链 */
        RS485_TxStartChain();
    }

    /* ---------- 接收 ---------- */
    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_RBNE) != RESET)
    {
        uint8_t b = (uint8_t)usart_data_receive(USART);
        usart_recvSuccess_flag = 0;

#ifdef USE_MODBUS
        if (s_mode == COMM_MODE_FACTORY)
        {
            if (recv_len < sizeof(recv_buf))
            {
                recv_buf[recv_len++] = b;
            }
        }
        else
        {
            Modbus_FeedRxByte(b);
            usart_recvSuccess_flag = 1;
        }
#else
        if (recv_len < sizeof(recv_buf))
        {
            recv_buf[recv_len++] = b;
        }
#endif
    }

    /* ---------- 总线空闲（自定义帧结束；Modbus 帧由 t3.5 定帧） ---------- */
    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_IDLE) != RESET)
    {
#ifdef USE_MODBUS
        if (s_mode == COMM_MODE_FACTORY && recv_len != 0)
        {
            memcpy(recv_real_buf_485, recv_buf, recv_len);
            recv_real_len_485 = recv_len;
            recv_real_buf_485[recv_real_len_485] = '\0';
            recv_len = 0;
            recv_flag_485 = 1;
        }
        /* Modbus 模式：不拷贝，仅清 IDLE 标志 */
#else
        if (recv_len != 0)
        {
            memcpy(recv_real_buf_485, recv_buf, recv_len);
            recv_real_len_485 = recv_len;
            recv_real_buf_485[recv_real_len_485] = '\0';
            recv_len = 0;
            recv_flag_485 = 1;
        }
#endif
        usart_data_receive(USART);   /* 读数据寄存器清除 IDLE 标志 */
        usart_recvSuccess_flag = 1;
    }
}

/****************************End*****************************/
