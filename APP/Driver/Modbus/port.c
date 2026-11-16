#include "port.h"
#include "mb.h"
#include "mbport.h"
#include "string.h"
#include "Function.h"

// 声明输入寄存器缓冲区，用于存储十路输入寄存器的值
uint16_t REG_INPUT_BUF[REG_INPUT_SIZE] = { 0 };

// 声明保持寄存器缓冲区，用于存储十路保持寄存器的值
uint16_t REG_HOLD_BUF[REG_HOLD_SIZE] = { 0 };

// 定义十路线圈的大小
uint8_t REG_COILS_BUF[REG_COILS_SIZE] = { 0,0,0,0,0,0,0,0,0,0 };

// 声明离散量缓冲区，并初始化，用于存储十路离散量的状态
uint8_t REG_DISC_BUF[REG_DISC_SIZE] = { 1,1,1,1,0,0,0,0,1,1 };

/**
 * @brief 设置寄存器中的数值
 *
 * @param reg_type 寄存器类型
 * @param address 寄存器起始地址
 * @param buf 寄存器数据缓冲区指针
 * @param len 寄存器数据长度
 */
void Set_Register(REG_TYPE reg_type , uint16_t address , uint16_t* buf , uint16_t len)
{
	/* 注意：Modbus 地址为 1-based，而数组索引为 0-based。
	 * 四个 eMBRegXxxCB 回调均按 usRegIndex = usAddress - 1 取值，
	 * 因此此处写入也必须用 (address - 1 + i) 才能与读取对齐。
	 * 之前写成 [address + i] 会导致：写入整体后移一格、最后一项越界写
	 * （例如 REG_HOLD_BUF[16] 会污染相邻内存），FC03/FC04 第一个值
	 * 因此读到越界污染数据。 */
	switch (reg_type)
	{
	case REG_INPUT:
		for (uint16_t i = 0; i < len; i++)
		{
			REG_INPUT_BUF[address - 1 + i] = buf[i];
			// printf("w_16(%d) = %#X\n" , address - 1 + i , REG_INPUT_BUF[address - 1 + i]);
		}
		break;
	case REG_HOLD:
		for (uint16_t i = 0; i < len; i++)
		{
			REG_HOLD_BUF[address - 1 + i] = buf[i];
		}
		break;
	case REG_COILS:
		for (uint16_t i = 0; i < len; i++)
		{
			REG_COILS_BUF[address - 1 + i] = buf[i] & 0x01 ? 1 : 0;
		}

		break;
	case REG_DISC:
		for (uint16_t i = 0; i < len; i++)
		{
			REG_DISC_BUF[address - 1 + i] = buf[i] & 0x01 ? 1 : 0;
		}
		break;
	default:
		break;
	}
}

/**
 * @brief CMD1、5、15命令处理回调函数
 *
 * 该函数用于处理Modbus协议中的CMD1、CMD5和CMD15命令。
 * 它主要负责读取或写入寄存器中的位数据。
 * !读写线圈
 * @param pucRegBuffer 指向寄存器缓冲区的指针，用于读取或写入数据。
 * @param usAddress 要操作的寄存器起始地址。
 * @param usNCoils 要操作的位数。
 * @param eMode 操作模式，可以是读或写。
 *
 * @return 返回操作结果，如果成功则返回MB_ENOERR，否则返回相应的错误代码。
 */
eMBErrorCode eMBRegCoilsCB(UCHAR* pucRegBuffer , USHORT usAddress , USHORT usNCoils , eMBRegisterMode eMode)
{
	// 计算寄存器索引
	USHORT usRegIndex = usAddress - 1;
	// 用于位操作的变量
	UCHAR ucBits = 0;
	// 用于存储位状态的变量
	UCHAR ucState = 0;
	// 用于循环操作的变量
	UCHAR ucLoops = 0;

	// 非法检测：检查访问范围是否超出寄存器缓冲区大小。
	if ((usRegIndex + usNCoils) > REG_COILS_SIZE)
	{
		return MB_ENOREG;
	}

	// 根据操作模式执行相应的操作
	if (eMode == MB_REG_WRITE)
	{
		// 计算需要循环的次数
		ucLoops = (usNCoils - 1) / 8 + 1;
		// 写操作
		while (ucLoops != 0)
		{
			// 获取当前寄存器的状态
			ucState = *pucRegBuffer++;
			// 位操作
			ucBits = 0;
			// 遍历每个位
			while (usNCoils != 0 && ucBits < 8)
			{
				// 将状态写入寄存器缓冲区
				REG_COILS_BUF[usRegIndex++] = (ucState >> ucBits) & 0X01;
				// 更新剩余位数
				usNCoils--;
				// 更新位索引
				ucBits++;
			}
			// 更新循环次数
			ucLoops--;
		}
	}
	else
	{
		// 计算需要循环的次数
		ucLoops = (usNCoils - 1) / 8 + 1;
		// 读操作
		while (ucLoops != 0)
		{
			// 初始化状态变量
			ucState = 0;
			// 位操作
			ucBits = 0;
			// 遍历每个位
			// while (usNCoils != 0 && ucBits < 8)
			while (ucBits < 8)
			{
				// 根据寄存器缓冲区的状态更新状态变量
				if (REG_COILS_BUF[usRegIndex])
				{
					ucState |= (1 << ucBits);
					// printf("ucBits = %d \r\n" , ucBits);
				}
				// 更新剩余位数
				// usNCoils--;
				// 更新寄存器索引
				usRegIndex++;
				// 更新位索引
				ucBits++;
			}
			// 将状态写入寄存器缓冲区
			*pucRegBuffer++ = ucState;
			// printf("u_16 = %#X\n" , ucState);
			// 更新循环次数
			ucLoops--;
		}
	}

	return MB_ENOERR;
}

/**
 * @brief CMD2命令处理回调函数
 *
 * 该函数用于处理MODBUS协议中的CMD2命令，主要负责读取离散输入寄存器的值。
 * !读取离散输入
 * @param pucRegBuffer 指向存放寄存器数据的缓冲区。
 * @param usAddress 寄存器的起始地址。
 * @param usNDiscrete 要读取的离散输入寄存器的数量。
 *
 * @return 返回执行结果，如果成功则返回MB_ENOERR，否则返回相应的错误代码。
 */
eMBErrorCode eMBRegDiscreteCB(UCHAR* pucRegBuffer , USHORT usAddress , USHORT usNDiscrete)
{
	// 计算寄存器索引，从0开始
	USHORT usRegIndex = usAddress - 1;
	// 用于处理位操作的变量
	UCHAR ucBits = 0;
	// 用于存储当前寄存器状态的变量
	UCHAR ucState = 0;
	// 用于控制循环次数的变量
	UCHAR ucLoops = 0;

	// 非法检测：检查访问范围是否超出寄存器缓冲区大小
	if ((usRegIndex + usNDiscrete) > REG_DISC_SIZE)
	{
		return MB_ENOREG;
	}

	// 计算需要循环的次数，每次循环处理最多8个离散输入
	ucLoops = (usNDiscrete - 1) / 8 + 1;
	// 循环读取离散输入寄存器的值
	while (ucLoops != 0)
	{
		ucState = 0;
		ucBits = 0;
		// 读取每个寄存器的值，并将其状态更新到ucState变量中
		while (usNDiscrete != 0 && ucBits < 8)
		{
			if (REG_DISC_BUF[usRegIndex])
			{
				ucState |= (1 << ucBits);
			}
			usNDiscrete--;
			usRegIndex++;
			ucBits++;
		}
		// 将读取到的状态值存入缓冲区中
		*pucRegBuffer++ = ucState;
		ucLoops--;
	}

	// 注意：此处曾存在“每次读取后把整个离散量缓冲区取反”的演示逻辑，
	// 会导致 Modbus Poll 每次 FC02 轮询时离散量值翻转，无法稳定读取。
	// 国赛调试阶段已移除该取反，离散输入现由 REG_DISC_BUF 静态保持。

	return MB_ENOERR;
}

/**
 * @brief CMD6、3、16命令处理回调函数
 *
 * 该函数用于处理Modbus协议中的 Holding Registers 读写请求。
 * 它根据请求的模式（读或写）对指定的寄存器进行相应的操作。
 * !读写保持寄存器
 * @param pucRegBuffer 寄存器数据缓冲区，用于读取或写入寄存器数据。
 * @param usAddress 请求访问的起始寄存器地址。
 * @param usNRegs 请求访问的寄存器数量。
 * @param eMode 访问模式，可以是 MB_REG_WRITE（写寄存器）或 MB_REG_READ（读寄存器）。
 *
 * @return 返回执行结果，如果成功则返回 MB_ENOERR，否则返回相应的错误代码。
 */
eMBErrorCode eMBRegHoldingCB(UCHAR* pucRegBuffer , USHORT usAddress , USHORT usNRegs , eMBRegisterMode eMode)
{
	// 计算寄存器索引，Modbus 地址从 1 开始，数组索引从 0 开始，因此需要减 1。
	USHORT usRegIndex = usAddress - 1;

	// 非法检测：检查访问范围是否超出寄存器缓冲区大小。
	if ((usRegIndex + usNRegs) > REG_HOLD_SIZE)
	{
		return MB_ENOREG;
	}

	// 写寄存器
	if (eMode == MB_REG_WRITE)
	{
		// 循环将每个寄存器的数据从缓冲区写入到寄存器中。
		while (usNRegs > 0)
		{
			REG_HOLD_BUF[usRegIndex] = (pucRegBuffer[0] << 8) | pucRegBuffer[1];
			pucRegBuffer += 2;
			usRegIndex++;
			usNRegs--;
		}

	}
	// 读寄存器
	else
	{
		// 循环将每个寄存器的数据从寄存器中读取到缓冲区。
		while (usNRegs > 0)
		{
			*pucRegBuffer++ = (unsigned char)(REG_HOLD_BUF[usRegIndex] >> 8);
			*pucRegBuffer++ = (unsigned char)(REG_HOLD_BUF[usRegIndex] & 0xFF);
			usRegIndex++;
			usNRegs--;
		}
	}

	return MB_ENOERR;
}

/**
 * @brief CMD4命令处理回调函数
 *
 * 该函数用于处理MODBUS协议中的CMD4命令，即读取输入寄存器。
 * 它将指定地址范围内的输入寄存器的值复制到缓冲区中。
 * !读取输入寄存器
 * @param pucRegBuffer 指向用于存储寄存器值的缓冲区的指针。
 * @param usAddress 要读取的起始寄存器地址。
 * @param usNRegs 要读取的寄存器数量。
 *
 * @return 返回执行结果的错误代码。
 */
eMBErrorCode eMBRegInputCB(UCHAR* pucRegBuffer , USHORT usAddress , USHORT usNRegs)
{
	// 计算寄存器索引，从0开始
	// printf("usAddress = %#X\r\n" , usAddress);
	USHORT usRegIndex = usAddress - 1;

	// 非法检测：检查访问范围是否超出寄存器缓冲区大小
	if ((usRegIndex + usNRegs) > REG_INPUT_SIZE)
	{
		return MB_ENOREG;
	}
	// printf("usNRegs = %d\r\n" , usNRegs);
	// 循环读取寄存器值并写入缓冲区
	while (usNRegs > 0)
	{
		// 将寄存器的高8位写入缓冲区
		*pucRegBuffer++ = (unsigned char)(REG_INPUT_BUF[usRegIndex] >> 8);
		// 将寄存器的低8位写入缓冲区
		*pucRegBuffer++ = (unsigned char)(REG_INPUT_BUF[usRegIndex] & 0xFF);
		// printf("u_16 = %#X\n" , REG_INPUT_BUF[usRegIndex]);
		usRegIndex++;
		usNRegs--;
	}

	return MB_ENOERR;
}



/**
 * @brief 将 Modbus 库错误码映射为 Modbus 异常码
 *
 * @param error Modbus 库错误码（eMBErrorCode）
 * @return 对应的 Modbus 异常码
 */
uint8_t mapErrorToException(eMBErrorCode error)
{
	switch (error)
	{
	case MB_ENOREG:     // 非法寄存器地址
		return 0x02;    // 非法数据地址
	case MB_EINVAL:     // 非法参数
		return 0x03;    // 非法数据值
	case MB_ENORES:     // 资源不足
		return 0x04;    // 从站设备故障
	case MB_ETIMEDOUT:  // 超时
		return 0x06;    // 从站设备忙
	case MB_EPORTERR:   // 端口错误
		return 0x04;    // 从站设备故障
	case MB_ENOERR:     // 无错误
		return 0x00;    // 无异常
	default:            // 未知错误
		return 0x04;    // 从站设备故障
	}
}


/* ==========================================================================
 *                        限时编程速查 API 实现
 * ==========================================================================
 *  说明：所有函数的 addr 均为 Modbus 1-based 地址（1..SIZE）。
 *       内部用 addr-1 转 0-based 索引；越界一律安全返回，绝不越界写。
 * ========================================================================== */

/* ------------------- 保持寄存器 Hold (FC03/06/16) ------------------- */
/* 单值写入：把本地采样/计算结果上报给上位机（上位机用 FC03 读） */
void MB_SetHold(uint16_t addr, uint16_t value)
{
	if (addr >= 1 && addr <= REG_HOLD_SIZE)
		REG_HOLD_BUF[addr - 1] = value;
}

/* 单值读取：读上位机通过 FC06/FC16 下发的设定值 */
uint16_t MB_GetHold(uint16_t addr)
{
	if (addr >= 1 && addr <= REG_HOLD_SIZE)
		return REG_HOLD_BUF[addr - 1];
	return 0;
}

/* 批量写：从 buf 拷 len 个连续寄存器到 addr..addr+len-1 */
void MB_WriteHoldBlock(uint16_t addr, const uint16_t *buf, uint16_t len)
{
	uint16_t i;
	if (buf == NULL) return;
	if (addr < 1 || addr + len > REG_HOLD_SIZE + 1) return;   /* 越界整体拒绝 */
	for (i = 0; i < len; i++)
		REG_HOLD_BUF[addr - 1 + i] = buf[i];
}

/* 批量读：把 addr..addr+len-1 拷到 buf */
void MB_ReadHoldBlock(uint16_t addr, uint16_t *buf, uint16_t len)
{
	uint16_t i;
	if (buf == NULL) return;
	if (addr < 1 || addr + len > REG_HOLD_SIZE + 1) return;
	for (i = 0; i < len; i++)
		buf[i] = REG_HOLD_BUF[addr - 1 + i];
}

/* IEEE754 float 写入 2 个连续保持寄存器（字序由 MB_FLOAT_WORD_ORDER 决定） */
void MB_SetFloat(uint16_t addr, float value)
{
	union
	{
		float    f;
		uint32_t u;
	} c;
	uint16_t hi;
	uint16_t lo;

	c.f = value;
	hi  = (uint16_t)(c.u >> 16);
	lo  = (uint16_t)(c.u & 0xFFFF);

	if (addr >= 1 && addr + 1 <= REG_HOLD_SIZE)
	{
		if (MB_FLOAT_WORD_ORDER == 0)
		{
			MB_SetHold(addr,     hi);
			MB_SetHold(addr + 1, lo);
		}
		else
		{
			MB_SetHold(addr,     lo);
			MB_SetHold(addr + 1, hi);
		}
	}
}

/* 从 2 个连续保持寄存器读回 IEEE754 float（字序由 MB_FLOAT_WORD_ORDER 决定） */
float MB_GetFloat(uint16_t addr)
{
	union
	{
		float    f;
		uint32_t u;
	} c;
	uint16_t hi;
	uint16_t lo;

	if (addr < 1 || addr + 1 > REG_HOLD_SIZE)
	{
		return 0.0f;
	}

	if (MB_FLOAT_WORD_ORDER == 0)
	{
		hi = MB_GetHold(addr);
		lo = MB_GetHold(addr + 1);
	}
	else
	{
		lo = MB_GetHold(addr);
		hi = MB_GetHold(addr + 1);
	}

	c.u = ((uint32_t)hi << 16) | lo;
	return c.f;
}

/* ------------------- 输入寄存器 Input (FC04) ------------------- */
/* 单值写入：只读量（ADC 原始值、温度、电压电流等），上位机只能 FC04 读 */
void MB_SetInput(uint16_t addr, uint16_t value)
{
	if (addr >= 1 && addr <= REG_INPUT_SIZE)
		REG_INPUT_BUF[addr - 1] = value;
}

/* 单值读取（本地用，上位机通过 FC04 读，应用层一般不需要本地读） */
uint16_t MB_GetInput(uint16_t addr)
{
	if (addr >= 1 && addr <= REG_INPUT_SIZE)
		return REG_INPUT_BUF[addr - 1];
	return 0;
}

/* 批量写：从 buf 拷 len 个连续寄存器到 addr..addr+len-1 */
void MB_WriteInputBlock(uint16_t addr, const uint16_t *buf, uint16_t len)
{
	uint16_t i;
	if (buf == NULL) return;
	if (addr < 1 || addr + len > REG_INPUT_SIZE + 1) return;
	for (i = 0; i < len; i++)
		REG_INPUT_BUF[addr - 1 + i] = buf[i];
}

/* IEEE754 float 写入 2 个连续输入寄存器（FC04 只读量） */
void MB_SetInputFloat(uint16_t addr, float value)
{
	union
	{
		float    f;
		uint32_t u;
	} c;
	uint16_t hi;
	uint16_t lo;

	c.f = value;
	hi  = (uint16_t)(c.u >> 16);
	lo  = (uint16_t)(c.u & 0xFFFF);

	if (addr >= 1 && addr + 1 <= REG_INPUT_SIZE)
	{
		if (MB_FLOAT_WORD_ORDER == 0)
		{
			MB_SetInput(addr,     hi);
			MB_SetInput(addr + 1, lo);
		}
		else
		{
			MB_SetInput(addr,     lo);
			MB_SetInput(addr + 1, hi);
		}
	}
}

float MB_GetInputFloat(uint16_t addr)
{
	union
	{
		float    f;
		uint32_t u;
	} c;
	uint16_t hi;
	uint16_t lo;

	if (addr < 1 || addr + 1 > REG_INPUT_SIZE)
	{
		return 0.0f;
	}

	if (MB_FLOAT_WORD_ORDER == 0)
	{
		hi = MB_GetInput(addr);
		lo = MB_GetInput(addr + 1);
	}
	else
	{
		lo = MB_GetInput(addr);
		hi = MB_GetInput(addr + 1);
	}

	c.u = ((uint32_t)hi << 16) | lo;
	return c.f;
}

/* ------------------- 线圈 Coil (FC01/05/15) ------------------- */
/* 单值写入：开关量输出（继电器、LED 等），上位机用 FC05/FC15 写、FC01 读 */
void MB_SetCoil(uint16_t addr, uint8_t value)
{
	if (addr >= 1 && addr <= REG_COILS_SIZE)
		REG_COILS_BUF[addr - 1] = value ? 1 : 0;
}

/* 单值读取：读当前线圈状态（上位机写入的，或本地反馈的） */
uint8_t MB_GetCoil(uint16_t addr)
{
	if (addr >= 1 && addr <= REG_COILS_SIZE)
		return REG_COILS_BUF[addr - 1];
	return 0;
}

/* 批量写：从 buf 拷 len 个连续线圈到 addr..addr+len-1（buf 每元素 0/1） */
void MB_WriteCoilBlock(uint16_t addr, const uint8_t *buf, uint16_t len)
{
	uint16_t i;
	if (buf == NULL) return;
	if (addr < 1 || addr + len > REG_COILS_SIZE + 1) return;
	for (i = 0; i < len; i++)
		REG_COILS_BUF[addr - 1 + i] = buf[i] ? 1 : 0;
}

/* ------------------- 离散输入 Disc (FC02) ------------------- */
/* 单值写入：开关量输入状态（按键、限位、DI 通道等），上位机只能 FC02 读 */
void MB_SetDisc(uint16_t addr, uint8_t value)
{
	if (addr >= 1 && addr <= REG_DISC_SIZE)
		REG_DISC_BUF[addr - 1] = value ? 1 : 0;
}

/* 单值读取（本地用） */
uint8_t MB_GetDisc(uint16_t addr)
{
	if (addr >= 1 && addr <= REG_DISC_SIZE)
		return REG_DISC_BUF[addr - 1];
	return 0;
}

/* 批量写：从 buf 拷 len 个连续离散量到 addr..addr+len-1（buf 每元素 0/1） */
void MB_WriteDiscBlock(uint16_t addr, const uint8_t *buf, uint16_t len)
{
	uint16_t i;
	if (buf == NULL) return;
	if (addr < 1 || addr + len > REG_DISC_SIZE + 1) return;
	for (i = 0; i < len; i++)
		REG_DISC_BUF[addr - 1 + i] = buf[i] ? 1 : 0;
}

/* 启动/重启 Modbus RTU 从站（开机与深度睡眠唤醒共用）。
 * 从站地址取设备 ID（1..247 且不能等于自定义协议帧首字节），非法时回退 1；
 * eMBInit 会重新执行 xMBPortTimersInit（恢复 TIMER6 定时器）与串口初始化，
 * eMBEnable 重新使能接收中断，保证唤醒后协议栈状态干净可用。 */
void Modbus_Start(void)
{
	uint16_t dev_id = Param_GetDeviceID();
	uint8_t  mb_addr = RS485_Coexist_CheckModbusAddr(dev_id) ? (uint8_t)dev_id : 1;
	eMBErrorCode eStatus;

	if (dev_id != mb_addr)
	{
		printf("[MB]   WARN: device ID %u invalid for Modbus coexist, slave addr = %u\r\n",
		       (unsigned)dev_id, (unsigned)mb_addr);
	}

	(void)eMBDisable();   /* 幂等：未初始化/已禁用时忽略返回值 */

	eStatus = eMBInit(MB_RTU, mb_addr, 0, RS485_GetBaudrateValue(), MB_PAR_NONE);
	if (eStatus != MB_ENOERR)
	{
		printf("[MB]   eMBInit failed: %d\r\n", (int)eStatus);
		return;
	}

	eStatus = eMBEnable();
	if (eStatus != MB_ENOERR)
	{
		printf("[MB]   eMBEnable failed: %d\r\n", (int)eStatus);
	}
}
