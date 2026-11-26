/**
 * @file    board.c
 * @brief   电子负载 - 板级初始化与 1ms 实时节拍服务
 */

#include "board.h"
#include "drv_encoder.h"
#include "bsp_buzzer.h"
#include "bsp_pwm.h"

volatile uint32_t g_system_tick = 0;

// DYN 1ms 中断级零抖动方波发生器状态
static volatile uint8_t  s_dyn_enable = 0;
static volatile uint8_t  s_dyn_phase = 0;
static volatile uint16_t s_dyn_ccr1 = 0;
static volatile uint16_t s_dyn_ccr2 = 0;
static volatile uint16_t s_dyn_half_ms = 500;
static volatile uint16_t s_dyn_cnt_ms = 0;

void Board_DynConfig(uint8_t enable, uint16_t ccr_i1, uint16_t ccr_i2, uint16_t half_period_ms)
{
    if (half_period_ms < 1U) half_period_ms = 1U;
    __disable_irq();
    s_dyn_ccr1 = ccr_i1;
    s_dyn_ccr2 = ccr_i2;
    s_dyn_half_ms = half_period_ms;
    if (!enable) {
        s_dyn_enable = 0;
        s_dyn_phase = 0;
        s_dyn_cnt_ms = 0;
        PWM_SetCCR(0);
    } else {
        if (!s_dyn_enable) {
            s_dyn_phase = 0;
            s_dyn_cnt_ms = 0;
            PWM_SetCCR(ccr_i1);
        }
        s_dyn_enable = 1;
    }
    __enable_irq();
}

// 深度待机双源唤醒标志
static volatile uint8_t s_standby_enc_wake = 0;
static volatile uint8_t s_standby_awt_wake = 0;

void board_init(void)
{
    /* 1. 启用外部高速晶振 HSE (8MHz) */
    RCC_HSE_Enable(RCC_HSE_MODE_OSC, 8000000, RCC_HSE_DRIVER_NORMAL, RCC_HSE_FLT_CLOSE);

    /* 2. HCLK = SYSCLK, PCLK = HCLK */
    RCC_HCLKPRS_Config(RCC_HCLK_DIV1);
    RCC_PCLKPRS_Config(RCC_PCLK_DIV1);

    /* 3. PLL = HSE 8MHz * 8 = 64MHz */
    RCC_PLL_Enable(RCC_PLLSOURCE_HSEOSC, 8000000, RCC_PLL_MUL_8);

    /* 4. FLASH 等待周期设为 3 (64MHz 必需) */
    RCC_AHBPeriphClk_Enable(RCC_AHB_PERIPH_FLASH, ENABLE);
    FLASH_SetLatency(FLASH_Latency_3);

    /* 5. 切换系统时钟到 PLL */
    RCC_SysClk_Switch(RCC_SYSCLKSRC_PLL);
    RCC_SystemCoreClockUpdate(64000000);

    /* 6. 配置 SysTick 为 1ms 节拍 */
    SysTick->LOAD = (uint32_t)((64000000UL / 1000UL) - 1UL);
    SysTick->VAL  = 0UL;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
}

void GPIOB_IRQHandler(void)
{
    if (CW_GPIOB->ISR & (GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15)) {
        GPIOB_INTFLAG_CLR(GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
        s_standby_enc_wake = 1U;
    }
}

void AWT_IRQHandler(void)
{
    if (AWT_GetITStatus(AWT_IT_UD) == SET) {
        AWT_ClearITPendingBit(AWT_IT_UD);
        s_standby_awt_wake = 1U;
    }
}

void Board_StandbyEnter(void)
{
    AWT_TimeCntInitTypeDef AWT_InitStruct;

    // 1. 开启编码器 GPIOB 边沿唤醒中断 (PB13/PB14 任意旋转双边沿 + PB15 按键下降沿)
    REGBITS_SET(CW_GPIOB->RISEIE, GPIO_PIN_13 | GPIO_PIN_14);
    REGBITS_SET(CW_GPIOB->FALLIE, GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
    GPIOB_INTFLAG_CLR(GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
    NVIC_ClearPendingIRQ(GPIOB_IRQn);
    NVIC_SetPriority(GPIOB_IRQn, 1);
    NVIC_EnableIRQ(GPIOB_IRQn);

    // 2. 开启 LSI (32.8kHz) 与 AWT 自动唤醒定时器 (~500ms 唤醒检测一次 XT30)
    RCC_LSI_Enable();
    __RCC_AWT_CLK_ENABLE();
    AWT_TimeCntStructInit(&AWT_InitStruct);
    AWT_InitStruct.AWT_ClkSource = AWT_CLKSOURCE_LSI;
    AWT_InitStruct.AWT_Prescaler = AWT_PRS_DIV32; // 32800 / 32 = 1025Hz
    AWT_InitStruct.AWT_Mode = AWT_MODE_TIMECNT;
    AWT_InitStruct.AWT_Period = 512U;             // ~500ms
    AWT_TimeCntInit(&AWT_InitStruct);
    AWT_ClearITPendingBit(AWT_IT_UD);
    AWT_ITConfig(AWT_IT_UD, ENABLE);
    NVIC_ClearPendingIRQ(AWT_IRQn);
    NVIC_SetPriority(AWT_IRQn, 2);
    NVIC_EnableIRQ(AWT_IRQn);
    AWT_Cmd(ENABLE);

    // 3. 配置 DeepSleep 唤醒自动使用 HSI，并使能 Flash 待机低功耗
    RCC_WAKEUPCLK_Config(RCC_SYSCTRL_WAKEUPCLKEN);
    __RCC_FLASH_CLK_ENABLE();
    REGBITS_SET(CW_FLASH->CR1, FLASH_CR1_STANDBY_Msk);
    __RCC_FLASH_CLK_DISABLE();

    SysTick->CTRL = 0UL;
    RCC_HSI_Enable(RCC_HSIOSC_DIV12); // HCLK = 4MHz (进入 DeepSleep 必须 <= 4MHz)
    RCC_SysClk_Switch(RCC_SYSCLKSRC_HSI);
    RCC_PLL_Disable();
    RCC_HSE_Disable();

    s_standby_enc_wake = 0U;
    s_standby_awt_wake = 0U;
}

uint8_t Board_StandbySleepStep(void)
{
    PWR_InitTypeDef PWR_InitStruct;
    PWR_InitStruct.PWR_Sevonpend = PWR_Sevonpend_Disable;
    PWR_InitStruct.PWR_SleepDeep = PWR_SleepDeep_Enable;
    PWR_InitStruct.PWR_SleepOnExit = PWR_SleepOnExit_Disable;
    PWR_Config(&PWR_InitStruct);

    while (1) {
        __disable_irq();
        if (s_standby_enc_wake) {
            __enable_irq();
            return 1U;
        }
        s_standby_awt_wake = 0U;
        SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
        PWR_GotoLpmMode();
        __enable_irq();

        if (s_standby_enc_wake) {
            return 1U;
        }
        if (s_standby_awt_wake) {
            // 临时切至 HSI 24MHz + SysTick 轮询延时，供 ADS1115 单次采样的 1.4ms I2C 时序使用
            RCC_HSI_Enable(RCC_HSIOSC_DIV2);
            RCC_SysClk_Switch(RCC_SYSCLKSRC_HSI);
            SysTick->LOAD = (24000UL - 1UL);
            SysTick->VAL  = 0UL;
            SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
            return 0U;
        }
    }
}

void Board_StandbyResumeSleep(void)
{
    SysTick->CTRL = 0UL;
    RCC_HSI_Enable(RCC_HSIOSC_DIV12); // 回退至 4MHz 准备再次进入 DeepSleep
    RCC_SysClk_Switch(RCC_SYSCLKSRC_HSI);
}

uint8_t Board_StandbyHasEncoderWake(void)
{
    return s_standby_enc_wake;
}

void Board_StandbyExit(void)
{
    AWT_Cmd(DISABLE);
    AWT_ITConfig(AWT_IT_UD, DISABLE);
    AWT_ClearITPendingBit(AWT_IT_UD);
    NVIC_DisableIRQ(AWT_IRQn);
    __RCC_AWT_CLK_DISABLE();
    RCC_LSI_Disable();

    REGBITS_CLR(CW_GPIOB->RISEIE, GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
    REGBITS_CLR(CW_GPIOB->FALLIE, GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
    GPIOB_INTFLAG_CLR(GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
    NVIC_DisableIRQ(GPIOB_IRQn);

    SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
    __RCC_FLASH_CLK_ENABLE();
    REGBITS_CLR(CW_FLASH->CR1, FLASH_CR1_STANDBY_Msk);
    __RCC_FLASH_CLK_DISABLE();

    board_init(); // 重新启动 8MHz HSE + 64MHz PLL 与 1ms SysTick
    RCC_HSI_Disable();
}

void SysTick_Handler(void)
{
    g_system_tick++;
    Encoder_Scan();
    Buzzer_Tick_1ms();

    if (s_dyn_enable) {
        s_dyn_cnt_ms++;
        if (s_dyn_cnt_ms >= s_dyn_half_ms) {
            s_dyn_cnt_ms = 0;
            s_dyn_phase = !s_dyn_phase;
            PWM_SetCCR(s_dyn_phase ? s_dyn_ccr2 : s_dyn_ccr1);
        }
    }
}

void delay_us(unsigned long __us)
{
    uint32_t ticks;
    uint32_t told, tnow, tcnt;
    uint32_t mhz = SystemCoreClock / 1000000UL;
    if (mhz == 0UL) mhz = 1UL;

    tcnt = (mhz >= 48UL) ? 38UL : 0UL;
    ticks = __us * mhz;
    told = SysTick->VAL;

    while (1)
    {
        tnow = SysTick->VAL;
        if (tnow != told)
        {
            if (tnow < told)
            {
                tcnt += told - tnow;
            }
            else
            {
                tcnt += SysTick->LOAD - tnow + told;
            }
            told = tnow;

            if (tcnt >= ticks)
                break;
        }
    }
}

void delay_ms(unsigned long ms)
{
    delay_us(ms * 1000UL);
}

void delay_1us(unsigned long __us)
{
    delay_us(__us);
}

void delay_1ms(unsigned long ms)
{
    delay_ms(ms);
}

void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    while (1)
    {
    }
}
