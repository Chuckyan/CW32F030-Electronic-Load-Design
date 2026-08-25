#ifndef __BSP_FLASH_H__
#define __BSP_FLASH_H__

#include "board.h"

// 使用 CW32F030 64KB Flash 的最后一页 (Page 127)
#define PARAMS_FLASH_PAGE 127
#define PARAMS_FLASH_ADDR 0x0000FE00

#define PARAMS_MAGIC_WORD 0xABCD1235

typedef struct {
    uint32_t magic;
    float set_current;
    float bat_set_i;
    float bat_cut_v;
    float bat_accum_As;
    float bat_accum_Ws;
    float cp_set_p;
    float cr_set_r;
    float dyn_i1;
    float dyn_i2;
    uint32_t dyn_freq; // Hz
} SysParams_t;

void Params_Init(SysParams_t *params);
void Params_Save(SysParams_t *params);
void Params_FactoryReset(SysParams_t *params);

#endif /* __BSP_FLASH_H__ */
