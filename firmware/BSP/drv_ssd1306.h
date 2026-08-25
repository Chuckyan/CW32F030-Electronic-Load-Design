#ifndef __DRV_SSD1306_H__
#define __DRV_SSD1306_H__

#include "board.h"
#include "bsp_i2c.h"

// OLED I2C 写入地址 (从机地址 0x3C 左移一位)
#define OLED_I2C_ADDR 0x78

// 颜色枚举
typedef enum {
    OLED_COLOR_BLACK = 0,
    OLED_COLOR_WHITE = 1,
    OLED_COLOR_INVERSE = 2
} OLED_Color_t;

// 基础控制
void OLED_Init(void);
void OLED_Clear(void);
void OLED_SetCursor(uint8_t x, uint8_t y);

// 文本显示 API
void OLED_ShowChar(uint8_t x, uint8_t y, char chr);
void OLED_ShowString(uint8_t x, uint8_t y, const char *str);
void OLED_ShowChinese(uint8_t x, uint8_t y, const char *str);

#endif /* __DRV_SSD1306_H__ */
