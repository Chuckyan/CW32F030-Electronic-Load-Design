#ifndef __BSP_FAN_H__
#define __BSP_FAN_H__

#include "board.h"

// 散热风扇 PWM 初始化 (使用 GTIM3_CH3, PA11)
void Fan_Init(void);

// 设置风扇转速占空比
// 参数 duty: 0 ~ 100，对应 0% ~ 100% 转速
void Fan_SetSpeed(uint8_t duty);

#endif /* __BSP_FAN_H__ */
