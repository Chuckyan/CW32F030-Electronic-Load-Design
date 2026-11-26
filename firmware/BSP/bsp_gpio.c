#include "bsp_gpio.h"

void GPIO_Init_All(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    __RCC_GPIOA_CLK_ENABLE();
    __RCC_GPIOB_CLK_ENABLE();

    // ==========================================
    // 1. I2C Pins (Software I2C)
    // I2C1 (ADS1115): PB09 (ASCL / SCL), PB08 (ASDA / SDA)
    // I2C2 (OLED):    PB10 (OSCL / SCL), PB11 (OSDA / SDA)
    // ==========================================
    GPIO_WritePin(CW_GPIOB, GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11, GPIO_Pin_SET);
    GPIO_InitStruct.Pins = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOB, &GPIO_InitStruct);

    PB08_PUR_ENABLE();
    PB09_PUR_ENABLE();
    PB10_PUR_ENABLE();
    PB11_PUR_ENABLE();

    // ==========================================
    // 2. Encoder Pins
    // PB13 (SWA), PB14 (SWB), PB15 (SWSW)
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
    // 3. PWM, Buzzer & Fan Power Switch Output Pins (安全预拉低防上电毛刺)
    // PA01 (GTIM2 蜂鸣器), PA04 (FANSW 风扇 +12V 电源开关), PA08 (ATIM 恒流基准), PA11 (GTIM3 风扇 PWM)
    // ==========================================
    PA04_AFx_GPIO();
    GPIO_WritePin(CW_GPIOA, GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_8 | GPIO_PIN_11, GPIO_Pin_RESET);
    GPIO_InitStruct.Pins = GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_8 | GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOA, &GPIO_InitStruct);

    // ==========================================
    // 4. NTC 散热片测温模拟输入引脚
    // PA00 -> ADC_IN0 (MF52 10k B3435)
    // ==========================================
    PA00_ANALOG_ENABLE();

    // ==========================================
    // 5. 预留风扇测速输入引脚 PA12
    // ==========================================
    GPIO_InitStruct.Pins = GPIO_PIN_12;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOA, &GPIO_InitStruct);
}
