#include "bsp_pwm.h"

// ATIM_CH1A 引脚配置
void PWM_Init(void)
{
    ATIM_InitTypeDef ATIM_InitStruct = {0};
    ATIM_OCInitTypeDef ATIM_OCInitStruct = {0};
    
    // 1. 使能 ATIM 时钟
    __RCC_ATIM_CLK_ENABLE();
    
    // 2. 配置 PA08 复用功能为 ATIM_CH1A
    PA08_AFx_ATIMCH1A();
    
    // 3. 配置 ATIM 基础参数
    // 时钟源为 PCLK = 64MHz
    // 设定 PWM 频率为 10kHz： (64,000,000 / (6399 + 1)) = 10,000 Hz
    // 我们需要高分辨率来控制直流基准，ARR = 6399 可提供 6400 级调节，对于 5A 满量程大约是 1mA 级别的步进
    ATIM_InitStruct.BufferState = ENABLE;
    ATIM_InitStruct.ClockSelect = ATIM_CLOCK_PCLK;
    ATIM_InitStruct.CounterAlignedMode = ATIM_COUNT_MODE_EDGE_ALIGN;
    ATIM_InitStruct.CounterDirection = ATIM_COUNTING_UP;
    ATIM_InitStruct.CounterOPMode = ATIM_OP_MODE_REPETITIVE;
    ATIM_InitStruct.Prescaler = ATIM_Prescaler_DIV1;
    ATIM_InitStruct.ReloadValue = 6399; 
    ATIM_InitStruct.RepetitionCounter = 0;
    ATIM_Init(&ATIM_InitStruct);
    
    // 4. 配置 ATIM 输出比较通道 1A
    ATIM_OCInitStruct.BufferState = ENABLE;
    ATIM_OCInitStruct.OCInterruptSelect = ATIM_OC_IT_NONE;
    ATIM_OCInitStruct.OCInterruptState = DISABLE;
    ATIM_OCInitStruct.OCMode = ATIM_OCMODE_PWM1; // PWM1 模式
    ATIM_OCInitStruct.OCPolarity = ATIM_OCPOLARITY_NONINVERT; // 高电平有效
    ATIM_OC1AInit(&ATIM_OCInitStruct);
    
    // 5. 初始占空比设为 0（关断恒流设定）
    ATIM_SetCompare1A(0);
    
    // 6. 使能高级定时器主输出 (MOE) 及启动定时器
    ATIM_CtrlPWMOutputs(ENABLE);
    ATIM_Cmd(ENABLE);
}

// 设置占空比 (0 ~ 10000 -> 0% ~ 100.00%)
void PWM_SetDuty(uint16_t duty)
{
    if (duty > 10000) {
        duty = 10000;
    }
    // ARR 是 6399，即周期长度为 6400 个 count
    // 目标 CCR = 6400 * duty / 10000
    uint32_t ccr = (6400UL * duty) / 10000UL;
    ATIM_SetCompare1A(ccr);
}

// 散热风扇 PWM 初始化 (GTIM3_CH3, PA11)
void Fan_PWM_Init(void)
{
    GTIM_InitTypeDef GTIM_InitStruct = {0};
    
    // 1. 开启时钟
    __RCC_GTIM3_CLK_ENABLE();
    __RCC_GPIOA_CLK_ENABLE();
    
    // 2. 配置引脚复用 (PA11 -> GTIM3_CH3)
    PA11_AFx_GTIM3CH3();
    
    // 3. 定时器基础配置
    // PCLK = 64MHz. 预分频器 DIV64 -> 1MHz 计数频率
    // PWM 频率 25kHz -> 周期为 40us -> 对应 40 个 count
    // ARR = 39, 即 ReloadValue
    GTIM_InitStruct.Mode = GTIM_MODE_TIME;
    GTIM_InitStruct.Prescaler = GTIM_PRESCALER_DIV64; 
    GTIM_InitStruct.ReloadValue = 39; 
    GTIM_InitStruct.ToggleOutState = DISABLE;
    GTIM_TimeBaseInit(CW_GTIM3, &GTIM_InitStruct);
    
    // 4. 配置 PWM 比较通道3
    GTIM_OCInit(CW_GTIM3, GTIM_CHANNEL3, GTIM_OC_OUTPUT_PWM_HIGH);
    
    // 5. 初始风扇占空比设为 0
    GTIM_SetCompare3(CW_GTIM3, 0);
    
    // 6. 启动定时器
    GTIM_Cmd(CW_GTIM3, ENABLE);
}

// 设置风扇占空比 (0 ~ 100)
void Fan_SetDuty(uint8_t duty)
{
    if (duty > 100) duty = 100;
    // 周期为 40，目标 CCR = 40 * duty / 100 = 4 * duty / 10
    uint32_t ccr = (4UL * duty) / 10UL;
    GTIM_SetCompare3(CW_GTIM3, ccr);
}
