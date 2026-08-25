#ifndef __DRV_ADS1115_H__
#define __DRV_ADS1115_H__

#include "board.h"
#include "bsp_i2c.h"

// ADS1115 I2C 地址 (ADDR引脚接GND，地址为0x48)
// 左移一位后：写地址为 0x90，读地址为 0x91
#define ADS1115_ADDR_WRITE  0x90
#define ADS1115_ADDR_READ   0x91

// 寄存器指针定义
#define ADS1115_REG_POINTER_CONVERT     0x00
#define ADS1115_REG_POINTER_CONFIG      0x01
#define ADS1115_REG_POINTER_LOWTHRESH   0x02
#define ADS1115_REG_POINTER_HITHRESH    0x03

void ADS1115_Init(void);
int16_t ADS1115_ReadChannel(uint8_t channel);
float ADS1115_GetVoltage(void);
float ADS1115_GetCurrent(void);

#endif /* __DRV_ADS1115_H__ */
