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

static void I2C1_Delay(void)
{
    delay_1us(2);
}

// 64MHz 下按 SysTick 精确延时（避免 delay_us 除法开销，OLED 总线稳定运行在 ~370kHz）
static void I2C2_DelayTicks(uint32_t ticks)
{
    uint32_t told = SysTick->VAL;
    uint32_t tcnt = 0UL;
    while (tcnt < ticks) {
        uint32_t tnow = SysTick->VAL;
        if (tnow <= told) {
            tcnt += (told - tnow);
        } else {
            tcnt += (SysTick->LOAD - tnow + told);
        }
        told = tnow;
    }
}

static void I2C2_Delay(void)
{
    // 开漏输出(OD)配 4.7kΩ 上拉实测约 ~250kHz 稳态半周期，保证 SDA/SCL 电平完全爬升
    I2C2_DelayTicks(72UL);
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
        I2C1_Delay();
        I2C1_SDA_L();
        I2C1_Delay();
        I2C1_SCL_L();
        I2C1_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H();
        I2C2_SCL_H();
        I2C2_Delay();
        I2C2_SDA_L();
        I2C2_Delay();
        I2C2_SCL_L();
        I2C2_Delay();
    }
}

void I2C_Stop(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_L();
        I2C1_SCL_L();
        I2C1_Delay();
        I2C1_SCL_H();
        I2C1_Delay();
        I2C1_SDA_H();
        I2C1_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_L();
        I2C2_SCL_L();
        I2C2_Delay();
        I2C2_SCL_H();
        I2C2_Delay();
        I2C2_SDA_H();
        I2C2_Delay();
    }
}

uint8_t I2C_WaitAck(uint8_t bus)
{
    uint8_t ack = 0;
    if (bus == BUS_I2C1) {
        I2C1_SDA_H();
        I2C1_Delay();
        I2C1_SCL_H();
        I2C1_Delay();
        if (I2C1_SDA_READ()) ack = 1;
        I2C1_SCL_L();
        I2C1_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H();
        I2C2_Delay();
        I2C2_SCL_H();
        I2C2_Delay();
        if (I2C2_SDA_READ()) ack = 1;
        I2C2_SCL_L();
        I2C2_Delay();
    }
    return ack;
}

void I2C_Ack(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_L();
        I2C1_Delay();
        I2C1_SCL_H();
        I2C1_Delay();
        I2C1_SCL_L();
        I2C1_Delay();
        I2C1_SDA_H();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_L();
        I2C2_Delay();
        I2C2_SCL_H();
        I2C2_Delay();
        I2C2_SCL_L();
        I2C2_Delay();
        I2C2_SDA_H();
    }
}

void I2C_NAck(uint8_t bus)
{
    if (bus == BUS_I2C1) {
        I2C1_SDA_H();
        I2C1_Delay();
        I2C1_SCL_H();
        I2C1_Delay();
        I2C1_SCL_L();
        I2C1_Delay();
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H();
        I2C2_Delay();
        I2C2_SCL_H();
        I2C2_Delay();
        I2C2_SCL_L();
        I2C2_Delay();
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
            I2C1_Delay();
            I2C1_SCL_H();
            I2C1_Delay();
            I2C1_SCL_L();
            I2C1_Delay();
        }
    } else if (bus == BUS_I2C2) {
        for (i = 0; i < 8; i++) {
            if (data & 0x80) I2C2_SDA_H();
            else I2C2_SDA_L();
            data <<= 1;
            I2C2_DelayTicks(60UL); // >=0.95us SDA建立时间，兼容 OD + 4.7kΩ 上拉边沿
            I2C2_SCL_H();
            I2C2_DelayTicks(84UL); // >=1.3us SCL高电平
            I2C2_SCL_L();
            I2C2_DelayTicks(64UL); // 连同建立时间累计 >=2.0us SCL低电平 (~255kHz)
        }
    }
}

uint8_t I2C_ReadByte(uint8_t bus, uint8_t ack)
{
    uint8_t i, receive = 0;

    if (bus == BUS_I2C1) {
        I2C1_SDA_H();
        for (i = 0; i < 8; i++) {
            receive <<= 1;
            I2C1_Delay();
            I2C1_SCL_H();
            I2C1_Delay();
            if (I2C1_SDA_READ()) {
                receive |= 1;
            }
            I2C1_SCL_L();
        }
    } else if (bus == BUS_I2C2) {
        I2C2_SDA_H();
        for (i = 0; i < 8; i++) {
            receive <<= 1;
            I2C2_Delay();
            I2C2_SCL_H();
            I2C2_Delay();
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
