#ifndef __BSP_PWM_H__
#define __BSP_PWM_H__

#include "board.h"

// 硬件参数说明（对应最终版原理图）：
// PA08 (3.30V PWM) -> R1(10k) + R2(10k) 与对地 R21(2k) 构成分压比 2 / 22 = 1 / 11
// 100% 占空比时运放同相端最大基准电压 Vref_max = 3.30V / 11 = 0.300V
// 采样电阻 R4 = 50mΩ (0.05Ω)，故硬件满量程限流值 I_max = 0.300V / 0.05Ω = 6.00A
#define PWM_ARR_COUNTS              6400.0f
#define PWM_FULL_SCALE_CURRENT_A    6.00f
// 设定电流软件微调系数（若实测恒流值与设定值有固定比例偏差，可微调此系数：目标值/实测值）
#define PWM_CURRENT_CALIB_FACTOR    1.0000f

// 恒流基准 PWM 初始化 (ATIM_CH1A, PA08, 10kHz, 6400 级分辨率)
void PWM_Init(void);

// 直接按目标电流 (0.00A ~ 5.00A) 设置高分辨率 PWM 比较值 (约 0.94mA/步)
void PWM_SetCurrent(float current_a);
void PWM_SetCalibration(float pwm_cal);

// 将目标电流换算为底层 CCR 计数值 (供 1ms 中断内 DYN 模式零浮点开销极速切换)
uint16_t PWM_CurrentToCCR(float current_a);
void PWM_SetCCR(uint16_t ccr);

// 兼容百分比占空比接口 (0 ~ 10000 -> 0.00% ~ 100.00%)
void PWM_SetDuty(uint16_t duty);

// 散热风扇控制与测速 (PA04 FANSW +12V 开关 + GTIM3_CH3 PA11 PWM + PA12 SPED 测速)
void Fan_PWM_Init(void);
void Fan_SetPower(uint8_t enable);
uint8_t Fan_GetPower(void);
void Fan_SetDuty(uint8_t duty);
void Fan_TachInit(void);
uint16_t Fan_GetRPM(void);
void PWM_PowerDown(void);

#endif /* __BSP_PWM_H__ */
