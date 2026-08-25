/**
 * @file    board.h
 * @brief   电子负载 - 板级初始化头文件
 * @note    CW32F030C8T6 系统时钟 64MHz (HSE 8MHz * PLL 8x)
 */

#ifndef __BOARD_H__
#define __BOARD_H__

#ifdef __cplusplus
extern "C" {
#endif

/* ========== CW32F030 标准外设库头文件 ========== */
#include "base_types.h"
#include "cw32f030.h"
#include "system_cw32f030.h"

#include "cw32f030_rcc.h"
#include "cw32f030_systick.h"
#include "cw32f030_gpio.h"
#include "cw32f030_flash.h"
#include "cw32f030_adc.h"
#include "cw32f030_atim.h"
#include "cw32f030_gtim.h"
#include "cw32f030_i2c.h"
#include "cw32f030_uart.h"
#include "cw32f030_dma.h"
extern volatile uint32_t g_system_tick;

/**
 * @brief  板级初始化
 * @note   配置 HSE 8MHz -> PLL x8 -> 64MHz 系统时钟，SysTick 1ms 节拍
 */
void board_init(void);

/**
 * @brief  微秒级延时（SysTick 计数差值法）
 * @param  __us: 延时微秒数
 */
void delay_us(unsigned long __us);

/**
 * @brief  毫秒级延时
 * @param  ms: 延时毫秒数
 */
void delay_ms(unsigned long ms);

/* 兼容别名 */
void delay_1us(unsigned long __us);
void delay_1ms(unsigned long ms);

#ifdef __cplusplus
}
#endif

#endif /* __BOARD_H__ */
