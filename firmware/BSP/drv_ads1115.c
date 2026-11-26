#include "drv_ads1115.h"

// 校准系数 (基础硬件系数 × 运行时可调微调系数)
#define VOLTAGE_CALIBRATION_FACTOR 1.003977f
#define CURRENT_CALIBRATION_FACTOR 1.000000f

static float s_user_v_cal = 1.000f;
static float s_user_i_cal = 1.000f;
static uint8_t s_fail_streak = 0;
static uint8_t s_i2c_error_latched = 0;

void ADS1115_SetCalibration(float v_cal, float i_cal)
{
    if (v_cal < 0.80f) v_cal = 0.80f;
    if (v_cal > 1.20f) v_cal = 1.20f;
    if (i_cal < 0.80f) i_cal = 0.80f;
    if (i_cal > 1.20f) i_cal = 1.20f;
    s_user_v_cal = v_cal;
    s_user_i_cal = i_cal;
}

void ADS1115_Init(void)
{
    s_fail_streak = 0;
    s_i2c_error_latched = 0;
}

uint8_t ADS1115_HasError(void)
{
    return s_i2c_error_latched;
}

void ADS1115_ClearError(void)
{
    s_fail_streak = 0;
    s_i2c_error_latched = 0;
}

/**
 * @brief  配置并读取 ADS1115 指定通道的 ADC 原始值
 * @param  channel: 0 为 AIN0 (电流), 2 为 AIN2 (电压)
 * @param  ok_flag: 输出 1 表示通信成功，0 表示 I2C NACK 失败
 */
static int16_t ADS1115_ReadChannelChecked(uint8_t channel, uint8_t *ok_flag)
{
    uint16_t config = 0x0003; // 禁用比较器
    config |= (7 << 5);       // 860 SPS (转换时间约 1.16ms)
    config |= (1 << 8);       // 单次转换模式

    if (channel == 0) {
        config |= (4 << 12);  // MUX = AIN0 - GND
        config |= (5 << 9);   // PGA = ±0.256V
    } else if (channel == 2) {
        config |= (6 << 12);  // MUX = AIN2 - GND
        config |= (1 << 9);   // PGA = ±4.096V
    }
    config |= (1 << 15);      // OS = 1 启动单次转换

    /* 1. 写入 Config 寄存器 */
    I2C_Start(BUS_I2C1);
    I2C_SendByte(BUS_I2C1, ADS1115_ADDR_WRITE);
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    I2C_SendByte(BUS_I2C1, ADS1115_REG_POINTER_CONFIG);
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    I2C_SendByte(BUS_I2C1, (uint8_t)(config >> 8));
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    I2C_SendByte(BUS_I2C1, (uint8_t)(config & 0xFF));
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    I2C_Stop(BUS_I2C1);

    /* 2. 精确等待 860SPS 转换完成 (1.28ms) */
    delay_us(1280);

    /* 3. 指向 Conversion 寄存器 */
    I2C_Start(BUS_I2C1);
    I2C_SendByte(BUS_I2C1, ADS1115_ADDR_WRITE);
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    I2C_SendByte(BUS_I2C1, ADS1115_REG_POINTER_CONVERT);
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    I2C_Stop(BUS_I2C1);

    /* 4. 读取 16位结果 */
    int16_t result = 0;
    I2C_Start(BUS_I2C1);
    I2C_SendByte(BUS_I2C1, ADS1115_ADDR_READ);
    if (I2C_WaitAck(BUS_I2C1)) { I2C_Stop(BUS_I2C1); goto i2c_fail; }
    result = (int16_t)((uint16_t)I2C_ReadByte(BUS_I2C1, 1) << 8);
    result |= I2C_ReadByte(BUS_I2C1, 0);
    I2C_Stop(BUS_I2C1);

    s_fail_streak = 0;
    if (ok_flag) *ok_flag = 1;
    return result;

i2c_fail:
    if (s_fail_streak < 250) {
        s_fail_streak++;
    }
    if (s_fail_streak >= 4) {
        s_i2c_error_latched = 1;
    }
    if (ok_flag) *ok_flag = 0;
    return 0;
}

int16_t ADS1115_ReadChannel(uint8_t channel)
{
    uint8_t ok = 0;
    return ADS1115_ReadChannelChecked(channel, &ok);
}

static float ADS1115_ReadAveraged(uint8_t channel, uint8_t samples, float scale)
{
    int32_t sum = 0;
    uint8_t valid = 0;
    for (uint8_t i = 0; i < samples; i++) {
        uint8_t ok = 0;
        int16_t raw = ADS1115_ReadChannelChecked(channel, &ok);
        if (ok) {
            sum += raw;
            valid++;
        }
    }
    if (valid == 0) {
        return 0.0f;
    }
    float val = (float)sum / (float)valid;
    if (val < 0.0f) val = 0.0f;
    return val * scale;
}

#define ADS1115_VOLT_SCALE (0.00278458f * VOLTAGE_CALIBRATION_FACTOR * s_user_v_cal)
#define ADS1115_CURR_SCALE (0.00015625f * CURRENT_CALIBRATION_FACTOR * s_user_i_cal)

float ADS1115_GetVoltage(void)
{
    // R10=100k, R11=4.7k -> 分压比 4.7/104.7 = 0.04489, LSB=0.125mV
    return ADS1115_ReadAveraged(2, 4, ADS1115_VOLT_SCALE);
}

float ADS1115_GetCurrent(void)
{
    // R4=50mΩ, PGA=±0.256V -> LSB=0.0078125mV
    return ADS1115_ReadAveraged(0, 4, ADS1115_CURR_SCALE);
}

float ADS1115_GetVoltageFast(void)
{
    return ADS1115_ReadAveraged(2, 2, ADS1115_VOLT_SCALE);
}

float ADS1115_GetCurrentFast(void)
{
    return ADS1115_ReadAveraged(0, 2, ADS1115_CURR_SCALE);
}

float ADS1115_ReadVoltageStandbyOnce(uint8_t *ok_flag)
{
    uint8_t ok = 0;
    int16_t raw = ADS1115_ReadChannelChecked(2, &ok);
    s_i2c_error_latched = 0;
    if (ok_flag) *ok_flag = ok;
    if (!ok || raw <= 0) {
        return 0.0f;
    }
    return (float)raw * ADS1115_VOLT_SCALE;
}
