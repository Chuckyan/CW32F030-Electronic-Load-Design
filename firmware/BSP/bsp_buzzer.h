#ifndef __BSP_BUZZER_H__
#define __BSP_BUZZER_H__

#include "board.h"

typedef enum {
    BUZZER_MODE_ON         = 0, // 全音效开启（按键+切模式+完成+报警）
    BUZZER_MODE_ALARM_ONLY = 1, // 仅完成与安全报警响（按键静音）
    BUZZER_MODE_OFF        = 2  // 彻底关闭蜂鸣器
} BuzzerMode_t;

// 无源电磁蜂鸣器驱动 (XHXDZ-7525-3V, 2700Hz 谐振, PA01 -> GTIM2_CH2)
void Buzzer_Init(void);
void Buzzer_PowerDown(void);
void Buzzer_Tick_1ms(void);
void Buzzer_Stop(void);
void Buzzer_SetMode(uint8_t mode);

// 非阻塞音效接口
void Buzzer_BeepShort(void);        // 按键短促清脆提示音
void Buzzer_BeepMode(void);         // 长按返回/切换提示音
void Buzzer_BeepDone(void);         // 电池测容/内阻测试完成三连音
void Buzzer_BeepAlarm(void);        // 过压/过流/过功率/过温故障急促报警音
void Buzzer_PlayBootMusic(void);         // 开机经典钢琴旋律（仅系统蜂鸣器开启时）
void Buzzer_PlayShutdownMusic(void);     // 手动关机钢琴收尾旋律（仅系统蜂鸣器开启时）
uint8_t Buzzer_IsBusy(void);             // 查询当前是否正在播放音效/旋律
uint16_t Buzzer_GetBootMusicDurationMs(void); // 返回开机旋律总时长（静音时为 0）

#endif /* __BSP_BUZZER_H__ */
