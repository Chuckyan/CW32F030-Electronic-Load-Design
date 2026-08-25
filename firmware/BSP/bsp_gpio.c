#include "bsp_gpio.h"

void GPIO_Init_All(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    __RCC_GPIOA_CLK_ENABLE();
    __RCC_GPIOB_CLK_ENABLE();

    // ==========================================
    // 1. I2C Pins (Software I2C)
    // I2C1 (ADS1115): PB08 (SCL), PB09 (SDA)
    // I2C2 (OLED):    PB10 (SCL), PB11 (SDA)
    // ==========================================
    GPIO_InitStruct.Pins = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD; // 开漏输出 (Open Drain)
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOB, &GPIO_InitStruct);
    
    // 强制开启内部上拉电阻，防止外部无上拉时死锁
    PB08_PUR_ENABLE();
    PB09_PUR_ENABLE();
    PB10_PUR_ENABLE();
    PB11_PUR_ENABLE();
    
    // 初始状态拉高
    GPIO_WritePin(CW_GPIOB, GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11, GPIO_Pin_SET);

    // ==========================================
    // 2. Encoder Pins
    // PB13 (A), PB14 (B), PB15 (SW)
    // ==========================================
    GPIO_InitStruct.Pins = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOB, &GPIO_InitStruct);
    
    PB13_AFx_GPIO();
    PB14_AFx_GPIO();
    PB15_AFx_GPIO();
    
    PB13_PUR_ENABLE();
    PB14_PUR_ENABLE();
    PB15_PUR_ENABLE();

    // ==========================================
    // 3. PWM Pins
    // PA08 (ATIM PWM), PA11 (GTIM3 PWM)
    // ==========================================
    GPIO_InitStruct.Pins = GPIO_PIN_8 | GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP; 
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOA, &GPIO_InitStruct);

    // ==========================================
    // 4. Fan Tachometer Input
    // PA12
    // ==========================================
    GPIO_InitStruct.Pins = GPIO_PIN_12;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOA, &GPIO_InitStruct);
}
