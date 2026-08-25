#include "bsp_i2c.h"

// I2C1 (ADS1115): PB09=SCL, PB08=SDA
#define I2C1_SCL_H()    (CW_GPIOB->BSRR = GPIO_PIN_9)
#define I2C1_SCL_L()    (CW_GPIOB->BRR  = GPIO_PIN_9)
#define I2C1_SDA_H()    (CW_GPIOB->BSRR = GPIO_PIN_8)
#define I2C1_SDA_L()    (CW_GPIOB->BRR  = GPIO_PIN_8)
#define I2C1_SDA_READ() ((CW_GPIOB->IDR & GPIO_PIN_8) ? 1 : 0)

// I2C2 (OLED): PB10=SCL, PB11=SDA
#define I2C2_SCL_H()    (CW_GPIOB->BSRR = GPIO_PIN_10)
#define I2C2_SCL_L()    (CW_GPIOB->BRR  = GPIO_PIN_10)
#define I2C2_SDA_H()    (CW_GPIOB->BSRR = GPIO_PIN_11)
#define I2C2_SDA_L()    (CW_GPIOB->BRR  = GPIO_PIN_11)
#define I2C2_SDA_READ() ((CW_GPIOB->IDR & GPIO_PIN_11) ? 1 : 0)

#include "board.h" // For delay_1us

static void I2C_Delay(void)
{
    // 由于只有内部上拉电阻 (约40k欧姆)，电平上升非常缓慢。
    // 如果延时太短，SCL/SDA 还未升至高电平就被再次拉低，导致通信彻底失败(黑屏)。
    // 2微秒延时 (总周期4微秒 -> 250kHz) 足够电平上升，且速度可观。
    delay_1us(2);
}

void I2C_Init(void)
{
    I2C1_SCL_H();
    I2C1_SDA_H();
    I2C2_SCL_H();
    I2C2_SDA_H();
}

void I2C_Start(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_H();
        I2C1_SCL_H();
        I2C_Delay();
        I2C1_SDA_L();
        I2C_Delay();
        I2C1_SCL_L();
        I2C_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H();
        I2C2_SCL_H();
        I2C_Delay();
        I2C2_SDA_L();
        I2C_Delay();
        I2C2_SCL_L();
        I2C_Delay();
    }
}

void I2C_Stop(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_L();
        I2C1_SCL_L();
        I2C_Delay();
        I2C1_SCL_H();
        I2C_Delay();
        I2C1_SDA_H();
        I2C_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_L();
        I2C2_SCL_L();
        I2C_Delay();
        I2C2_SCL_H();
        I2C_Delay();
        I2C2_SDA_H();
        I2C_Delay();
    }
}

uint8_t I2C_WaitAck(uint8_t bus)
{
    uint8_t ack = 0;
    if (bus == BUS_I2C1) {
        I2C1_SDA_H(); // 开漏模式下输出高电平即释放总线
        I2C_Delay();
        I2C1_SCL_H();
        I2C_Delay();
        if (I2C1_SDA_READ()) ack = 1;
        I2C1_SCL_L();
        I2C_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H(); // 开漏模式下输出高电平即释放总线
        I2C_Delay();
        I2C2_SCL_H();
        I2C_Delay();
        if (I2C2_SDA_READ()) ack = 1;
        I2C2_SCL_L();
        I2C_Delay();
    }
    return ack;
}

void I2C_Ack(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_L();
        I2C_Delay();
        I2C1_SCL_H();
        I2C_Delay();
        I2C1_SCL_L();
        I2C_Delay();
        I2C1_SDA_H();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_L();
        I2C_Delay();
        I2C2_SCL_H();
        I2C_Delay();
        I2C2_SCL_L();
        I2C_Delay();
        I2C2_SDA_H();
    }
}

void I2C_NAck(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_H();
        I2C_Delay();
        I2C1_SCL_H();
        I2C_Delay();
        I2C1_SCL_L();
        I2C_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H();
        I2C_Delay();
        I2C2_SCL_H();
        I2C_Delay();
        I2C2_SCL_L();
        I2C_Delay();
    }
}

void I2C_SendByte(uint8_t bus, uint8_t data)
{
    uint8_t i;
    if (bus == BUS_I2C1) {
        for (i = 0; i < 8; i++) {
            if (data & 0x80) I2C1_SDA_H();
            else I2C1_SDA_L();
            data <<= 1;
            I2C_Delay();
            I2C1_SCL_H();
            I2C_Delay();
            I2C1_SCL_L();
            I2C_Delay();
        }
    } else if (bus == BUS_I2C2) {
        for (i = 0; i < 8; i++) {
            if (data & 0x80) I2C2_SDA_H();
            else I2C2_SDA_L();
            data <<= 1;
            I2C_Delay();
            I2C2_SCL_H();
            I2C_Delay();
            I2C2_SCL_L();
            I2C_Delay();
        }
    }
}

uint8_t I2C_ReadByte(uint8_t bus, uint8_t ack)
{
    uint8_t i, receive = 0;
    
    if (bus == BUS_I2C1) {
        I2C1_SDA_H(); // 释放SDA
        for (i = 0; i < 8; i++) {
            receive <<= 1;
            I2C_Delay();
            I2C1_SCL_H();
            I2C_Delay();
            if (I2C1_SDA_READ()) {
                receive |= 1;
            }
            I2C1_SCL_L();
        }
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H(); // 释放SDA
        for (i = 0; i < 8; i++) {
            receive <<= 1;
            I2C_Delay();
            I2C2_SCL_H();
            I2C_Delay();
            if (I2C2_SDA_READ()) {
                receive |= 1;
            }
            I2C2_SCL_L();
        }
    }
    
    if (ack) {
        I2C_Ack(bus);
    } else {
        I2C_NAck(bus);
    }
    
    return receive;
}
