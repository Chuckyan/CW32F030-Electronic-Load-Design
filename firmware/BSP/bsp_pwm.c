#include "bsp_pwm.h"

void PWM_Init(void)
{
    ATIM_InitTypeDef ATIM_InitStruct = {0};
    ATIM_OCInitTypeDef ATIM_OCInitStruct = {0};

    __RCC_ATIM_CLK_ENABLE();
    PA08_AFx_ATIMCH1A();

    // PCLK = 64MHz, ARR = 6399 -> PWM 频率 = 10kHz, 6400 级分辨率
    // 配合 R21=2kΩ 硬件分压，0~5A 占用 0~5333 级，步进分辨率达 0.94mA
    ATIM_InitStruct.BufferState = ENABLE;
    ATIM_InitStruct.ClockSelect = ATIM_CLOCK_PCLK;
    ATIM_InitStruct.CounterAlignedMode = ATIM_COUNT_MODE_EDGE_ALIGN;
    ATIM_InitStruct.CounterDirection = ATIM_COUNTING_UP;
    ATIM_InitStruct.CounterOPMode = ATIM_OP_MODE_REPETITIVE;
    ATIM_InitStruct.Prescaler = ATIM_Prescaler_DIV1;
    ATIM_InitStruct.ReloadValue = 6399;
    ATIM_InitStruct.RepetitionCounter = 0;
    ATIM_Init(&ATIM_InitStruct);

    ATIM_OCInitStruct.BufferState = ENABLE;
    ATIM_OCInitStruct.OCInterruptSelect = ATIM_OC_IT_NONE;
    ATIM_OCInitStruct.OCInterruptState = DISABLE;
    ATIM_OCInitStruct.OCMode = ATIM_OCMODE_PWM1;
    ATIM_OCInitStruct.OCPolarity = ATIM_OCPOLARITY_NONINVERT;
    ATIM_OC1AInit(&ATIM_OCInitStruct);

    ATIM_SetCompare1A(0);
    ATIM_CtrlPWMOutputs(ENABLE);
    ATIM_Cmd(ENABLE);
}

static float s_pwm_cal = 1.000f;

void PWM_SetCalibration(float pwm_cal)
{
    if (pwm_cal < 0.80f) pwm_cal = 0.80f;
    if (pwm_cal > 1.20f) pwm_cal = 1.20f;
    s_pwm_cal = pwm_cal;
}

uint16_t PWM_CurrentToCCR(float current_a)
{
    if (current_a <= 0.0f) {
        return 0;
    }
    if (current_a > 5.10f) {
        current_a = 5.10f;
    }
    float scaled = (current_a * PWM_CURRENT_CALIB_FACTOR * s_pwm_cal / PWM_FULL_SCALE_CURRENT_A) * PWM_ARR_COUNTS;
    if (scaled < 0.0f) scaled = 0.0f;
    if (scaled > 6400.0f) scaled = 6400.0f;
    return (uint16_t)(scaled + 0.5f);
}

void PWM_SetCCR(uint16_t ccr)
{
    if (ccr > 6400U) {
        ccr = 6400U;
    }
    ATIM_SetCompare1A(ccr);
}

void PWM_SetCurrent(float current_a)
{
    ATIM_SetCompare1A(PWM_CurrentToCCR(current_a));
}

void PWM_SetDuty(uint16_t duty)
{
    if (duty > 10000U) {
        duty = 10000U;
    }
    uint32_t ccr = (6400UL * duty) / 10000UL;
    ATIM_SetCompare1A((uint16_t)ccr);
}

// ====================================================================
// PA12 (SPED) 4 针风扇霍尔测速 (标准 2 脉冲/转，下降沿中断 + 微秒周期测速)
// ====================================================================
static volatile uint32_t s_fan_last_edge_us = 0UL;
static volatile uint32_t s_fan_win_start_us = 0UL;
static volatile uint32_t s_fan_last_edge_ms = 0UL;
static volatile uint16_t s_fan_win_edges = 0U;
static volatile uint16_t s_fan_rpm_raw = 0U;
static volatile uint8_t  s_fan_has_prev = 0U;
static uint8_t s_fan_pwr_on = 0U;

static uint32_t Fan_GetTimestampUs(void)
{
    uint32_t ms1 = g_system_tick;
    uint32_t val = SysTick->VAL;
    uint32_t ms2 = g_system_tick;
    if (ms1 != ms2) {
        val = SysTick->VAL;
        ms1 = ms2;
    }
    if (val > 63999UL) val = 63999UL;
    return (ms1 * 1000UL) + ((63999UL - val) >> 6);
}

void GPIOA_IRQHandler(void)
{
    if (CW_GPIOA->ISR & GPIO_PIN_12) {
        GPIOA_INTFLAG_CLR(GPIO_PIN_12);

        // ~1us 电平确认，彻底滤除相邻 PA11 (25kHz PWM) 容性串扰毛刺
        for (volatile uint8_t d = 0; d < 12U; d++) { }
        if (CW_GPIOA->IDR & GPIO_PIN_12) {
            return;
        }

        uint32_t now_us = Fan_GetTimestampUs();
        uint32_t now_ms = g_system_tick;
        uint32_t dt_us = now_us - s_fan_last_edge_us;

        if (s_fan_has_prev && dt_us < 1500UL) {
            return; // 滤除 <1.5ms 换相抖动 (>20000 RPM)
        }

        s_fan_last_edge_us = now_us;
        s_fan_last_edge_ms = now_ms;

        if (!s_fan_has_prev || dt_us > 500000UL) {
            s_fan_has_prev = 1U;
            s_fan_win_start_us = now_us;
            s_fan_win_edges = 0U;
        } else {
            s_fan_win_edges++;
            uint32_t span_us = now_us - s_fan_win_start_us;
            if ((s_fan_win_edges >= 2U && span_us >= 250000UL) || s_fan_win_edges >= 40U) {
                uint32_t rpm_new = (uint32_t)(((uint64_t)s_fan_win_edges * 30000000ULL + (span_us >> 1)) / span_us);
                if (rpm_new > 19999UL) rpm_new = 19999UL;
                s_fan_rpm_raw = (uint16_t)rpm_new;
                s_fan_win_start_us = now_us;
                s_fan_win_edges = 0U;
            }
        }
    }
}

void Fan_TachInit(void)
{
    __disable_irq();
    s_fan_last_edge_us = 0UL;
    s_fan_win_start_us = 0UL;
    s_fan_last_edge_ms = 0UL;
    s_fan_win_edges = 0U;
    s_fan_rpm_raw = 0U;
    s_fan_has_prev = 0U;

    PA12_AFx_GPIO();
    REGBITS_SET(CW_GPIOA->DIR, GPIO_PIN_12);
    REGBITS_SET(CW_GPIOA->PUR, GPIO_PIN_12);
    REGBITS_CLR(CW_GPIOA->RISEIE, GPIO_PIN_12);
    REGBITS_CLR(CW_GPIOA->HIGHIE, GPIO_PIN_12);
    REGBITS_CLR(CW_GPIOA->LOWIE, GPIO_PIN_12);
    REGBITS_SET(CW_GPIOA->FALLIE, GPIO_PIN_12);
    GPIOA_INTFLAG_CLR(GPIO_PIN_12);
    __enable_irq();

    NVIC_SetPriority(SysTick_IRQn, 1U);
    NVIC_ClearPendingIRQ(GPIOA_IRQn);
    NVIC_SetPriority(GPIOA_IRQn, 2U);
    NVIC_EnableIRQ(GPIOA_IRQn);
}

uint16_t Fan_GetRPM(void)
{
    __disable_irq();
    uint16_t rpm = s_fan_rpm_raw;
    uint32_t last_ms = s_fan_last_edge_ms;
    uint8_t has_prev = s_fan_has_prev;
    if (!has_prev || (uint32_t)(g_system_tick - last_ms) > 1000UL) {
        s_fan_rpm_raw = 0U;
        s_fan_has_prev = 0U;
        rpm = 0U;
    }
    __enable_irq();
    return rpm;
}

void Fan_SetPower(uint8_t enable)
{
    if (enable) {
        if (!s_fan_pwr_on) {
            PA04_AFx_GPIO();
            GPIO_WritePin(CW_GPIOA, GPIO_PIN_4, GPIO_Pin_SET);
            s_fan_pwr_on = 1U;
            // 清空上电瞬间可能产生的 SPED 抖动状态，并延时 2ms 等待 +12V 与风扇内部电容稳定
            __disable_irq();
            s_fan_has_prev = 0U;
            s_fan_win_edges = 0U;
            GPIOA_INTFLAG_CLR(GPIO_PIN_12);
            __enable_irq();
            delay_ms(2);
        }
    } else {
        GPIO_WritePin(CW_GPIOA, GPIO_PIN_4, GPIO_Pin_RESET);
        PA04_AFx_GPIO();
        if (s_fan_pwr_on) {
            s_fan_pwr_on = 0U;
            // 切断 +12V 后立即清空测速缓存并归零，避免惯性滑行残留显示
            __disable_irq();
            s_fan_has_prev = 0U;
            s_fan_win_edges = 0U;
            s_fan_rpm_raw = 0U;
            GPIOA_INTFLAG_CLR(GPIO_PIN_12);
            __enable_irq();
        }
    }
}

uint8_t Fan_GetPower(void)
{
    return s_fan_pwr_on;
}

// 散热风扇 PWM 初始化 (GTIM3_CH3, PA11, 25kHz, 2560 级 + PA04 FANSW +12V 电源开关)
void Fan_PWM_Init(void)
{
    GTIM_InitTypeDef GTIM_InitStruct = {0};

    __RCC_GTIM3_CLK_ENABLE();
    __RCC_GPIOA_CLK_ENABLE();

    PA04_AFx_GPIO();
    GPIO_WritePin(CW_GPIOA, GPIO_PIN_4, GPIO_Pin_RESET);
    s_fan_pwr_on = 0U;

    PA11_AFx_GTIM3CH3();

    // 64MHz / 25kHz = 2560 -> ARR = 2559
    GTIM_InitStruct.Mode = GTIM_MODE_TIME;
    GTIM_InitStruct.OneShotMode = GTIM_COUNT_CONTINUE;
    GTIM_InitStruct.Prescaler = GTIM_PRESCALER_DIV1;
    GTIM_InitStruct.ReloadValue = 2559;
    GTIM_InitStruct.ToggleOutState = DISABLE;
    GTIM_TimeBaseInit(CW_GTIM3, &GTIM_InitStruct);

    GTIM_SetCompare3(CW_GTIM3, 0);
    // 注意：CW32 的 GTIM_OC_OUTPUT_PWM_LOW (0xF) 才是 CNT < CCR 输出高电平
    GTIM_OCInit(CW_GTIM3, GTIM_CHANNEL3, GTIM_OC_OUTPUT_PWM_LOW);
    GTIM_Cmd(CW_GTIM3, ENABLE);

    // 默认 0% 时同时拉低 PA11 与 PA04 (切断风扇 +12V 供电)，避免待机转扇与信号倒灌
    Fan_SetDuty(0U);
    Fan_TachInit();
}

void Fan_SetDuty(uint8_t duty)
{
    if (duty == 0U) {
        // 先将 PWM 引脚硬拉低至 0V，再由 PA04 切断 +12V 高侧开关，防止信号倒灌
        GTIM_SetCompare3(CW_GTIM3, 0);
        GPIO_WritePin(CW_GPIOA, GPIO_PIN_11, GPIO_Pin_RESET);
        PA11_AFx_GPIO();
        Fan_SetPower(0U);
        return;
    }
    // 先打开 PA04 为风扇供 +12V 并等待稳定，再切换 PA11 输出 25kHz PWM
    Fan_SetPower(1U);
    PA11_AFx_GTIM3CH3();
    if (duty >= 100U) {
        GTIM_SetCompare3(CW_GTIM3, 2560); // > ARR(2559)，保持 100% 恒高电平
        return;
    }
    uint32_t ccr = (2560UL * duty) / 100UL;
    GTIM_SetCompare3(CW_GTIM3, ccr);
}

void PWM_PowerDown(void)
{
    Fan_SetPower(0U);
    REGBITS_CLR(CW_GPIOA->FALLIE, GPIO_PIN_12);
    GPIOA_INTFLAG_CLR(GPIO_PIN_12);
    NVIC_DisableIRQ(GPIOA_IRQn);

    ATIM_SetCompare1A(0);
    ATIM_CtrlPWMOutputs(DISABLE);
    ATIM_Cmd(DISABLE);

    GTIM_SetCompare3(CW_GTIM3, 0);
    GTIM_Cmd(CW_GTIM3, DISABLE);

    GPIO_WritePin(CW_GPIOA, GPIO_PIN_4 | GPIO_PIN_8 | GPIO_PIN_11, GPIO_Pin_RESET);
    PA04_AFx_GPIO();
    PA08_AFx_GPIO();
    PA11_AFx_GPIO();
    s_fan_pwr_on = 0U;

    __RCC_ATIM_CLK_DISABLE();
    __RCC_GTIM3_CLK_DISABLE();
}
