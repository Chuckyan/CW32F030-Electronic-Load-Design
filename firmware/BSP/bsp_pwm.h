#ifndef __BSP_PWM_H__
#define __BSP_PWM_H__

#include "board.h"

// 恒流基准 PWM 初始化 (使用 ATIM_CH1A, PA08)
void PWM_Init(void);

// 设置 PWM 占空比来调节恒流设定值
// 参数 duty: 0 ~ 10000，对应 0% ~ 100.00%
// 100% 对应最大电流 (约 66A 理论值，实际受限于运放和 MOS 管，5A 对应约 7.57% 的占空比)
void PWM_SetDuty(uint16_t duty);

// 散热风扇 PWM 初始化 (使用 GTIM3_CH3, PA11)
void Fan_PWM_Init(void);

// 设置风扇占空比
// 参数 duty: 0 ~ 100，对应 0% ~ 100%
void Fan_SetDuty(uint8_t duty);

#endif /* __BSP_PWM_H__ */
