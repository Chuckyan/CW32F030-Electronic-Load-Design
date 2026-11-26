#ifndef __DRV_SSD1306_H__
#define __DRV_SSD1306_H__

#include "board.h"
#include "bsp_i2c.h"

// OLED I2C 写入地址 (从机地址 0x3C 左移一位)
#define OLED_I2C_ADDR 0x78

typedef enum {
    OLED_COLOR_BLACK = 0,
    OLED_COLOR_WHITE = 1,
    OLED_COLOR_INVERSE = 2
} OLED_Color_t;

void OLED_Init(void);
void OLED_Clear(void);
void OLED_SetPower(uint8_t on);
void OLED_SetContrast(uint8_t contrast);
void OLED_SetCursor(uint8_t x, uint8_t y);
void OLED_DrawPageBurst(uint8_t page, const uint8_t *buf128);

// 1KB RAM 显存 + 脏页增量刷新 API (支持 16x16 中文 + 8x16 ASCII 混排与零闪烁刷新)
void OLED_FB_Clear(void);
void OLED_FB_Flush(void);
void OLED_FB_ForceRefresh(void);
void OLED_FB_InvertRect(uint8_t x, uint8_t y_px, uint8_t w, uint8_t h);
void OLED_FB_DrawVLine(uint8_t x, uint8_t y0, uint8_t y1);
void OLED_FB_DrawText16(uint8_t x, uint8_t page, const char *str);
void OLED_FB_DrawText16Right(uint8_t right_x, uint8_t page, const char *str);
void OLED_FB_DrawText16Center(uint8_t page, const char *str);
void OLED_FB_DrawText8(uint8_t x, uint8_t page, const char *str);
void OLED_FB_DrawText8Right(uint8_t right_x, uint8_t page, const char *str);
void OLED_FB_DrawText8Center(uint8_t page, const char *str);

// 2D 矢量图形原语（支持负数越界裁剪与黑白/反色绘制，用于开机动画与弹窗控件）
void OLED_FB_SetPixel(int16_t x, int16_t y, uint8_t color);
void OLED_FB_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);
void OLED_FB_DrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
void OLED_FB_FillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
void OLED_FB_DrawCircle(int16_t xc, int16_t yc, int16_t r, uint8_t color);

// 锂电池放电电压曲线绘制 API (直接绘入显存 start_page .. start_page + page_cnt - 1)
void OLED_FB_DrawCurveGraph(uint8_t start_page, uint8_t page_cnt,
                            const uint16_t *pts_mv, uint16_t count,
                            uint16_t v_min_mv, uint16_t v_max_mv);

#endif /* __DRV_SSD1306_H__ */
