#ifndef __UI_BOOT_ANIM_H__
#define __UI_BOOT_ANIM_H__

#include "board.h"

#define BOOT_ANIM_COUNT     10U
#define BOOT_ANIM_FRAMES    64U
#define BOOT_ANIM_MS_SILENT 2150UL

// 获取开机动画名称（如 "01:3D立方"），用于系统设置页显示
const char *BootAnim_GetName(uint8_t anim_id);

// 渲染指定动画的单个进度帧到 OLED 显存（frame: 0..63）
void BootAnim_RenderFrame(uint8_t anim_id, uint8_t frame);

// 播放按音乐/实测节拍同步的 2.15 秒开机动画（短按旋钮可提前跳过）
void BootAnim_Play(uint8_t anim_id);

#endif /* __UI_BOOT_ANIM_H__ */
