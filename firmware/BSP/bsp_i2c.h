#ifndef __BSP_I2C_H__
#define __BSP_I2C_H__

#include "board.h"

// I2C 总线定义
#define BUS_I2C1    1   // 用于 ADS1115
#define BUS_I2C2    2   // 用于 OLED

void I2C_Init(void);
void I2C_Start(uint8_t bus);
void I2C_Stop(uint8_t bus);
uint8_t I2C_WaitAck(uint8_t bus);
void I2C_Ack(uint8_t bus);
void I2C_NAck(uint8_t bus);
void I2C_SendByte(uint8_t bus, uint8_t data);
uint8_t I2C_ReadByte(uint8_t bus, uint8_t ack);

#endif /* __BSP_I2C_H__ */
