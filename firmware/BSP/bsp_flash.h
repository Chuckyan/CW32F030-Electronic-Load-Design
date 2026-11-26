#ifndef __BSP_FLASH_H__
#define __BSP_FLASH_H__

#include "board.h"

// Flash 存储分区规划 (CW32F030C8T6 共 64KB = 128 Pages × 512B):
// - Page 0 ~ 125  (0x0000 ~ 0xFBFF, 63KB): 应用程序代码与常量字库
// - Page 126      (0xFC00 ~ 0xFDFF, 512B): 锂电池完整放电曲线与 0%~100% SoC 查表记录
// - Page 127      (0xFE00 ~ 0xFFFF, 512B): 系统各工作模式与系统设置参数掉电记忆

#define CURVE_FLASH_PAGE    126
#define CURVE_FLASH_ADDR    0x0000FC00UL
#define CURVE_MAGIC_WORD    0x55AA3435UL

#define PARAMS_FLASH_PAGE   127
#define PARAMS_FLASH_ADDR   0x0000FE00UL
#define PARAMS_MAGIC_WORD   0xABCD1239UL

#define BAT_CURVE_MAX_PTS   120

typedef struct {
    uint32_t magic;
    float set_current;      // CC 设定电流 (0.00 ~ 5.00 A)
    float bat_set_i;        // BATT 放电电流 (0.05 ~ 5.00 A)
    float bat_cut_v;        // BATT 截止电压 (0.50 ~ 30.00 V)
    uint64_t bat_accum_uAs; // 累计微安秒 (高精度无浮点漂移)
    uint64_t bat_accum_uWs; // 累计微瓦秒
    float cp_set_p;         // CP 设定功率 (0.1 ~ opp_limit_w)
    float cr_set_r;         // CR 设定阻值 (0.1 ~ 99.9 Ohm)
    float dyn_i1;           // DYN 低阶电流 (0.0 ~ 5.0 A)
    float dyn_i2;           // DYN 高阶电流 (0.0 ~ 5.0 A)
    uint32_t dyn_freq;      // DYN 频率 (1 ~ 25 Hz)
    float opp_limit_w;      // 过功率保护上限 (5.0 ~ 60.0 W, 默认 35.0 W)
    float ovp_limit_v;      // 过压保护上限 (10.0 ~ 50.0 V, 默认 50.0 V)
    float ocp_limit_a;      // 过流保护上限 (0.5 ~ 5.2 A, 默认 5.2 A)
    float v_cal;            // 电压读数软件校准系数 (0.850 ~ 1.150)
    float i_cal;            // 电流读数软件校准系数 (0.850 ~ 1.150)
    float pwm_cal;          // 恒流输出软件校准系数 (0.850 ~ 1.150)
    uint8_t buzzer_mode;    // 0: 全开启(ON), 1: 仅报警(ALM), 2: 关闭(OFF)
    uint8_t fan_on_temp;    // 风扇开启温度 (30 ~ 65 ℃, 默认 45 ℃)
    uint8_t fan_post_cool_s;// 关机后余热延时吹风 (0/15/30/60 s, 默认 0 s)
    uint8_t otp_temp;       // 过温保护阈值 (60 ~ 105 ℃, 默认 85 ℃)
    uint8_t boot_anim_id;   // 开机动画风格 (1 ~ 10)
} SysParams_t;

typedef struct {
    uint32_t magic;
    uint16_t count;                     // 有效采样点数 (0 .. 120)
    uint16_t sample_interval_s;         // 相邻两点间隔秒数
    uint32_t total_mah;                 // 本次完整放电总容量 (mAh)
    uint32_t total_mwh;                 // 本次完整放电总能量 (mWh)
    uint16_t discharge_current_ma;      // 放电设定电流 (mA)
    uint16_t cutoff_voltage_mv;         // 截止电压 (mV)
    uint16_t v_max_mv;                  // 曲线最高电压 (mV)
    uint16_t v_min_mv;                  // 曲线最低电压 (mV)
    uint16_t soc_mv[11];                // soc_mv[0]=0% .. soc_mv[10]=100% 实测电压 (mV)
    uint16_t reserved_pad;              // 4字节对齐填充
    uint16_t pts_mv[BAT_CURVE_MAX_PTS]; // 最多 120 点完整放电电压曲线 (mV)
} BatCurveRecord_t;

void Params_Init(SysParams_t *params, BatCurveRecord_t *curve);
void Params_Save(SysParams_t *params);
void Params_FactoryReset(SysParams_t *params);

void Curve_Load(BatCurveRecord_t *curve);
void Curve_Save(BatCurveRecord_t *curve);
void Curve_Clear(BatCurveRecord_t *curve);

#endif /* __BSP_FLASH_H__ */
