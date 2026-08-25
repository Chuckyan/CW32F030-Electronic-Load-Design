#include "bsp_fan.h"

// GTIM3_CH3 (PA11)
void Fan_Init(void)
{
    GTIM_InitTypeDef GTIM_InitStruct = {0};
    
    // 1. 使能 GTIM3 时钟
    __RCC_GTIM3_CLK_ENABLE();
    
    // 2. 配置 PA11 复用功能为 GTIM3_CH3
    PA11_AFx_GTIM3CH3();
    
    // 3. 配置 GTIM 基础参数
    // 4-pin 电脑风扇标准的 PWM 频率为 25kHz
    // 时钟源 PCLK = 64MHz，64MHz / 25kHz = 2560，所以 ARR = 2559
    GTIM_InitStruct.Mode = GTIM_MODE_TIME;
    GTIM_InitStruct.OneShotMode = GTIM_COUNT_CONTINUE;
    GTIM_InitStruct.Prescaler = GTIM_PRESCALER_DIV1;
    GTIM_InitStruct.ReloadValue = 2559; 
    GTIM_InitStruct.ToggleOutState = DISABLE;
    GTIM_TimeBaseInit(CW_GTIM3, &GTIM_InitStruct);
    
    // 4. 配置 GTIM 输出比较通道 3
    // 使用 PWM1 模式 (这里是 GTIM_OC_OUTPUT_PWM_HIGH)
    GTIM_OCInit(CW_GTIM3, GTIM_CHANNEL3, GTIM_OC_OUTPUT_PWM_HIGH);
    
    // 5. 初始占空比设为 0 (风扇停转)
    GTIM_SetCompare3(CW_GTIM3, 0);
    
    // 6. 启动定时器
    GTIM_Cmd(CW_GTIM3, ENABLE);
}

// 设置风扇转速，范围 0~100
void Fan_SetSpeed(uint8_t duty)
{
    if (duty > 100) duty = 100;
    
    // ARR 是 2559，周期总数 2560
    uint32_t ccr = (2560UL * duty) / 100;
    GTIM_SetCompare3(CW_GTIM3, ccr);
}
