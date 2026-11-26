#ifndef __DRV_ENCODER_H__
#define __DRV_ENCODER_H__

#include "board.h"

// 供 SysTick 中断调用的扫描函数（每 1ms 调用一次）
void Encoder_Scan(void);
void Encoder_ResetSync(void);

// 获取编码器旋转方向
// 返回值： >0 表示顺时针步数，<0 表示逆时针步数，0 表示没有旋转
// 调用此函数后内部累加的步数会自动清零
int8_t Encoder_GetDirection(void);

// 获取编码器按键状态 (短按)
// 返回值： 1 表示发生了单击，0 表示无动作
// 调用此函数后内部状态会自动清零
uint8_t Encoder_GetButton(void);

// 获取编码器长按状态 (长按)
// 返回值： 1 表示发生了长按，0 表示无动作
// 调用此函数后内部状态会自动清零
uint8_t Encoder_GetLongButton(void);

#endif /* __DRV_ENCODER_H__ */
