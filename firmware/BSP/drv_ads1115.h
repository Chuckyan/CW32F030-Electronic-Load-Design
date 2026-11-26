#ifndef __DRV_ADS1115_H__
#define __DRV_ADS1115_H__

#include "board.h"
#include "bsp_i2c.h"

// ADS1115 I2C 地址 (ADDR引脚接GND，7位地址为0x48)
#define ADS1115_ADDR_WRITE  0x90
#define ADS1115_ADDR_READ   0x91

// 寄存器指针定义
#define ADS1115_REG_POINTER_CONVERT     0x00
#define ADS1115_REG_POINTER_CONFIG      0x01
#define ADS1115_REG_POINTER_LOWTHRESH   0x02
#define ADS1115_REG_POINTER_HITHRESH    0x03

void ADS1115_Init(void);
int16_t ADS1115_ReadChannel(uint8_t channel);

// 常规 4 倍过采样滤波读取 (兼顾抗抖动与约 15ms 低延迟)
float ADS1115_GetVoltage(void);
float ADS1115_GetCurrent(void);

// 快速 2 倍采样读取 (专用于 DCIR 100ms 瞬态脉冲同步抓拍，总耗时 < 7ms)
float ADS1115_GetVoltageFast(void);
float ADS1115_GetCurrentFast(void);
// 待机单次低压差轮询 (~1.4ms, 转换后芯片自动回休眠且不锁定 I2C 故障)
float ADS1115_ReadVoltageStandbyOnce(uint8_t *ok_flag);

// I2C 通信断线/NACK 异常监控与运行时校准系数
uint8_t ADS1115_HasError(void);
void ADS1115_ClearError(void);
void ADS1115_SetCalibration(float v_cal, float i_cal);

#endif /* __DRV_ADS1115_H__ */
