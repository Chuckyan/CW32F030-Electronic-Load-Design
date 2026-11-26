#ifndef __DRV_TEMP_H__
#define __DRV_TEMP_H__

#include "board.h"

// NTC 热敏电阻硬件参数: R24=10kΩ 上拉至 +3V3, R22=MF52 10kΩ B=3435K 接地, 接 PA00(ADC_IN0)
#define NTC_PULLUP_RES_OHM      10000.0f
#define NTC_NOMINAL_RES_OHM     10000.0f
#define NTC_B_VALUE             3435.0f

typedef enum {
    NTC_STATUS_OPEN   = 0,  // 探头未接/断路 (自动回退显示 MCU 内部温度)
    NTC_STATUS_OK     = 1,  // 探头正常，返回散热片真实温度
    NTC_STATUS_SHORT  = 2   // 探头短路或极端超温
} NTC_Status_t;

void MCU_Temp_Init(void);
void MCU_Temp_DeInit(void);
float MCU_GetTemp(void);
float NTC_GetTemp(NTC_Status_t *status);

#endif /* __DRV_TEMP_H__ */
