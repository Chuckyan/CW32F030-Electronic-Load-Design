/**
 * @file    board.c
 * @brief   电子负载 - 板级初始化实现
 * @note    系统时钟: HSE 8MHz -> PLL x8 = 64MHz
 *          SysTick: 配置为 1ms 节拍，同时用于 delay_us 精确延时
 */

#include "board.h"
#include "cw32f030_systick.h"
#include "cw32f030_rcc.h"
#include "cw32f030_gpio.h"
#include "drv_encoder.h" // For Encoder_Scan()

volatile uint32_t g_system_tick = 0;

/**
 * @brief  板级初始化 —— 时钟树配置 + SysTick
 *
 * 时钟链路:
 *   HSE 8MHz 晶振 -> PLL x8 -> SYSCLK 64MHz -> HCLK 64MHz
 *
 * FLASH 等待周期:
 *   64MHz 需要 3 个等待周期 (Latency_3)
 */
void board_init(void)
{
    /* 1. 启用外部高速晶振 HSE，8MHz 无源晶振模式 */
    RCC_HSE_Enable(RCC_HSE_MODE_OSC, 8000000, RCC_HSE_DRIVER_NORMAL, RCC_HSE_FLT_CLOSE);

    /* 2. AHB 总线不分频，HCLK = SYSCLK */
    RCC_HCLKPRS_Config(RCC_HCLK_DIV1);

    /* 3. 使能 PLL，输入源为 HSE 8MHz，倍频 x8 = 64MHz */
    RCC_PLL_Enable(RCC_PLLSOURCE_HSEOSC, 8000000, RCC_PLL_MUL_8);

    /* 4. 使能 FLASH 外设时钟，并设置等待周期为 3（64MHz 要求） */
    RCC_AHBPeriphClk_Enable(RCC_AHB_PERIPH_FLASH, ENABLE);
    FLASH_SetLatency(FLASH_Latency_3);

    /* 5. 切换系统时钟源到 PLL */
    RCC_SysClk_Switch(RCC_SYSCLKSRC_PLL);

    /* 6. 更新内核时钟变量为 64MHz */
    RCC_SystemCoreClockUpdate(64000000);

    /* 7. 配置 SysTick 为 1ms 周期，并开启中断 */
    SysTick->LOAD = (uint32_t)((64000000 / 1000UL) - 1UL);
    SysTick->VAL  = 0UL;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
}

/**
 * @brief  SysTick 中断服务函数，每 1ms 触发一次
 */
void SysTick_Handler(void)
{
    g_system_tick++;
    // 在这里扫描编码器，实现精准非阻塞消抖
    Encoder_Scan();
}

/**
 * @brief  微秒级精确延时（SysTick 计数差值法）
 * @param  __us: 延时微秒数
 *
 * @note   原理：SysTick 是递减计数器，通过累计前后读数之差来判断
 *         是否达到目标节拍数。初始偏移 tcnt=38 用于补偿函数调用开销。
 *         当计数器发生回绕时（tnow > told），用 LOAD 值修正差值。
 */
void delay_us(unsigned long __us)
{
    uint32_t ticks;
    uint32_t told, tnow, tcnt = 38;

    /* 计算目标节拍数：64MHz 下每微秒 64 个节拍 */
    ticks = __us * (64000000 / 1000000);

    /* 记录起始 SysTick 计数值 */
    told = SysTick->VAL;

    while (1)
    {
        tnow = SysTick->VAL;
        if (tnow != told)
        {
            if (tnow < told)
            {
                /* 正常递减：累加差值 */
                tcnt += told - tnow;
            }
            else
            {
                /* 计数器回绕：从 LOAD 开始重新计数 */
                tcnt += SysTick->LOAD - tnow + told;
            }
            told = tnow;

            if (tcnt >= ticks)
                break;
        }
    }
}

/**
 * @brief  毫秒级延时
 * @param  ms: 延时毫秒数
 */
void delay_ms(unsigned long ms)
{
    delay_us(ms * 1000);
}

/**
 * @brief  兼容别名：微秒延时
 */
void delay_1us(unsigned long __us)
{
    delay_us(__us);
}

/**
 * @brief  兼容别名：毫秒延时
 */
void delay_1ms(unsigned long ms)
{
    delay_ms(ms);
}

/**
 * @brief  断言失败处理函数（标准外设库要求）
 * @param  file: 发生断言的源文件名
 * @param  line: 发生断言的行号
 * @note   进入死循环，方便调试时定位问题
 */
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    /* 断言失败，进入死循环，可在此处设置断点排查 */
    while (1)
    {
    }
}
