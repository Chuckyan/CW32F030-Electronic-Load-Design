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
#include "cw32f030_pwr.h"
#include "cw32f030_awt.h"

extern volatile uint32_t g_system_tick;

void board_init(void);
void delay_us(unsigned long __us);
void delay_ms(unsigned long ms);
void delay_1us(unsigned long __us);
void delay_1ms(unsigned long ms);

// DYN 动态负载 1ms 硬件中断精准方波调度接口
void Board_DynConfig(uint8_t enable, uint16_t ccr_i1, uint16_t ccr_i2, uint16_t half_period_ms);

// 深度待机与双源唤醒接口 (GPIOB 旋钮即时唤醒 / AWT 500ms 周期唤醒检测 XT30)
void Board_StandbyEnter(void);
uint8_t Board_StandbySleepStep(void);
void Board_StandbyResumeSleep(void);
uint8_t Board_StandbyHasEncoderWake(void);
void Board_StandbyExit(void);

#ifdef __cplusplus
}
#endif

#endif /* __BOARD_H__ */
