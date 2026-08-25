#include "drv_ads1115.h"

void ADS1115_Init(void)
{
    // I2C 总线初始化在 main 中完成，此处无需额外操作
    // 实际的配置寄存器会在每次读取通道时动态写入
}

/**
 * @brief  配置并读取 ADS1115 指定通道的 ADC 原始值
 * @param  channel: 0 为 AIN0 (电流), 2 为 AIN2 (电压)
 * @retval 16位有符号原始 ADC 值
 */
int16_t ADS1115_ReadChannel(uint8_t channel)
{
    uint16_t config = 0x0003; // COMP_QUE = 0011 (禁用比较器), COMP_LAT = 0, COMP_POL = 0, COMP_MODE = 0
    
    // 设置采样率: 860 SPS (111) -> bits[7:5] = 7
    config |= (7 << 5);
    
    // 设置模式: 单次转换 (Single-shot) -> bit[8] = 1
    config |= (1 << 8);
    
    if (channel == 0) {
        // 测量电流 AIN0
        // MUX = 100 (AIN0 - GND) -> bits[14:12] = 4
        config |= (4 << 12);
        // PGA = 101 (±0.256V) -> bits[11:9] = 5
        config |= (5 << 9);
    } else if (channel == 2) {
        // 测量电压 AIN2
        // MUX = 110 (AIN2 - GND) -> bits[14:12] = 6
        config |= (6 << 12);
        // PGA = 001 (±4.096V) -> bits[11:9] = 1
        config |= (1 << 9);
    }
    
    // OS = 1 : 开始单次转换 -> bit[15] = 1
    config |= (1 << 15);
    
    /* 1. 写入 Config 寄存器 */
    I2C_Start(BUS_I2C1);
    I2C_SendByte(BUS_I2C1, ADS1115_ADDR_WRITE);
    if (I2C_WaitAck(BUS_I2C1)) return -20000;
    I2C_SendByte(BUS_I2C1, ADS1115_REG_POINTER_CONFIG);
    if (I2C_WaitAck(BUS_I2C1)) return -20000;
    I2C_SendByte(BUS_I2C1, (uint8_t)(config >> 8));
    if (I2C_WaitAck(BUS_I2C1)) return -20000;
    I2C_SendByte(BUS_I2C1, (uint8_t)(config & 0xFF));
    if (I2C_WaitAck(BUS_I2C1)) return -20000;
    I2C_Stop(BUS_I2C1);
    
    /* 2. 等待转换完成 (860SPS 约 1.2ms) */
    delay_ms(2);
    
    /* 3. 指向 Conversion 寄存器 */
    I2C_Start(BUS_I2C1);
    I2C_SendByte(BUS_I2C1, ADS1115_ADDR_WRITE);
    if (I2C_WaitAck(BUS_I2C1)) return -20001;
    I2C_SendByte(BUS_I2C1, ADS1115_REG_POINTER_CONVERT);
    if (I2C_WaitAck(BUS_I2C1)) return -20001;
    I2C_Stop(BUS_I2C1);
    
    /* 4. 读取 16位结果 */
    int16_t result = 0;
    I2C_Start(BUS_I2C1);
    I2C_SendByte(BUS_I2C1, ADS1115_ADDR_READ);
    if (I2C_WaitAck(BUS_I2C1)) return -20002;
    result = (I2C_ReadByte(BUS_I2C1, 1) << 8); // 读取高字节并发送 ACK
    result |= I2C_ReadByte(BUS_I2C1, 0);       // 读取低字节并发送 NACK
    I2C_Stop(BUS_I2C1);
    
    return result;
}

// 校准系数
// 根据用户最新反馈：应用 0.94748 校准系数后显示为 12.41V，实际为 13.15V
// 原始测量值 = 12.41 / 0.94748 = 13.0979V
// 新校准系数 = 13.15 / 13.0979 = 1.003977
#define VOLTAGE_CALIBRATION_FACTOR 1.003977f

// 预留电流校准系数 (同理，实际电流 / 显示电流)
#define CURRENT_CALIBRATION_FACTOR 1.00000f

/**
 * @brief  获取被测电源电压 (单位: 伏特 V)
 * @note   通道2, 量程 ±4.096V, 分压比 0.04489
 * @retval 实际电压值
 */
float ADS1115_GetVoltage(void)
{
    int32_t sum = 0;
    for (int i = 0; i < 8; i++) {
        sum += ADS1115_ReadChannel(2);
    }
    float val = (float)sum / 8.0f;
    
    if (val < 0) val = 0; // 过滤负压
    
    // 量程 ±4.096V，16位分辨率 (符号位 + 15位)，LSB = 4.096 / 32768 = 0.125 mV = 0.000125 V
    // 输入端分压比 = R8 / (R12 + R8) = 4.7k / 104.7k = 0.04489
    // V_real = (val * 0.000125) / 0.04489 = val * 0.00278458
    // 最后乘以软件校准系数
    return val * 0.00278458f * VOLTAGE_CALIBRATION_FACTOR;
}

/**
 * @brief  获取电路实际电流 (单位: 安培 A)
 * @note   通道0, 量程 ±0.256V, 采样电阻 50mΩ
 * @retval 实际电流值
 */
float ADS1115_GetCurrent(void)
{
    int32_t sum = 0;
    for (int i = 0; i < 8; i++) {
        sum += ADS1115_ReadChannel(0);
    }
    float val = (float)sum / 8.0f;
    
    if (val < 0) val = 0; // 过滤负偏移
    
    // 量程 ±0.256V，LSB = 0.256 / 32768 = 0.0078125 mV = 0.0000078125 V
    // 采样电阻 R_shunt = 50 mΩ = 0.05 Ω
    // I_real = (val * 0.0000078125) / 0.05 = val * 0.00015625
    return val * 0.00015625f * CURRENT_CALIBRATION_FACTOR;
}
