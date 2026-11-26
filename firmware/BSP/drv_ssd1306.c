#include "drv_ssd1306.h"
#include "font.h"
#include "font_chinese.h"
#include <string.h>

// 双 1KB 帧缓冲：s_oled_fb 为工作显存，s_oled_front 记录当前屏幕已显示内容以实现脏页增量 Burst 刷新
static uint8_t s_oled_fb[8][128];
static uint8_t s_oled_front[8][128];
static uint8_t s_force_full_flush = 0;

static void OLED_WriteCmd(uint8_t cmd)
{
    I2C_Start(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, OLED_I2C_ADDR);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x00);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, cmd);
    I2C_WaitAck(BUS_I2C2);
    I2C_Stop(BUS_I2C2);
}

// 连续突发写入一整页 (128 字节，页/列命令合并为单次控制流减少总线开销)
void OLED_DrawPageBurst(uint8_t page, const uint8_t *buf128)
{
    if (page >= 8U) return;

    I2C_Start(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, OLED_I2C_ADDR);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x00U);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, (uint8_t)(0xB0U + page));
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x00U);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x10U);
    I2C_WaitAck(BUS_I2C2);
    I2C_Stop(BUS_I2C2);

    I2C_Start(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, OLED_I2C_ADDR);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x40U);
    I2C_WaitAck(BUS_I2C2);
    for (uint8_t j = 0; j < 128U; j++) {
        I2C_SendByte(BUS_I2C2, buf128 ? buf128[j] : 0x00U);
        I2C_WaitAck(BUS_I2C2);
    }
    I2C_Stop(BUS_I2C2);
}

void OLED_Init(void)
{
    delay_ms(200);

    OLED_WriteCmd(0xAE);
    OLED_WriteCmd(0x00);
    OLED_WriteCmd(0x10);
    OLED_WriteCmd(0x40);
    OLED_WriteCmd(0x81);
    OLED_WriteCmd(0xCF);
    OLED_WriteCmd(0xA1);
    OLED_WriteCmd(0xC8);
    OLED_WriteCmd(0xA6);
    OLED_WriteCmd(0xA8);
    OLED_WriteCmd(0x3F);
    OLED_WriteCmd(0xD3);
    OLED_WriteCmd(0x00);
    OLED_WriteCmd(0xD5);
    OLED_WriteCmd(0x80);
    OLED_WriteCmd(0xD9);
    OLED_WriteCmd(0xF1);
    OLED_WriteCmd(0xDA);
    OLED_WriteCmd(0x12);
    OLED_WriteCmd(0xDB);
    OLED_WriteCmd(0x30);
    OLED_WriteCmd(0x20);
    OLED_WriteCmd(0x02);
    OLED_WriteCmd(0x8D);
    OLED_WriteCmd(0x14);
    OLED_Clear();
    OLED_WriteCmd(0xAF);
}

void OLED_SetCursor(uint8_t x, uint8_t y)
{
    OLED_WriteCmd((uint8_t)(0xB0U + y));
    OLED_WriteCmd((uint8_t)(((x & 0xF0U) >> 4) | 0x10U));
    OLED_WriteCmd((uint8_t)(x & 0x0FU));
}

void OLED_SetPower(uint8_t on)
{
    OLED_WriteCmd(on ? 0xAFU : 0xAEU);
}

void OLED_SetContrast(uint8_t contrast)
{
    OLED_WriteCmd(0x81U);
    OLED_WriteCmd(contrast);
}

void OLED_Clear(void)
{
    memset(s_oled_fb, 0, sizeof(s_oled_fb));
    memset(s_oled_front, 0, sizeof(s_oled_front));
    for (uint8_t i = 0; i < 8U; i++) {
        OLED_DrawPageBurst(i, 0);
    }
}

void OLED_FB_Clear(void)
{
    memset(s_oled_fb, 0, sizeof(s_oled_fb));
}

void OLED_FB_ForceRefresh(void)
{
    s_force_full_flush = 1U;
}

void OLED_FB_Flush(void)
{
    for (uint8_t p = 0; p < 8U; p++) {
        if (s_force_full_flush || memcmp(s_oled_fb[p], s_oled_front[p], 128U) != 0) {
            OLED_DrawPageBurst(p, s_oled_fb[p]);
            memcpy(s_oled_front[p], s_oled_fb[p], 128U);
        }
    }
    s_force_full_flush = 0U;
}

static void FB_SetPixel(uint8_t x, uint8_t py)
{
    if (x >= 128U || py >= 64U) return;
    s_oled_fb[py >> 3][x] |= (uint8_t)(1U << (py & 0x07U));
}

void OLED_FB_InvertRect(uint8_t x, uint8_t y_px, uint8_t w, uint8_t h)
{
    if (x >= 128U || y_px >= 64U) return;
    uint8_t x_end = (uint8_t)((x + w > 128U) ? 128U : (x + w));
    uint8_t y_end = (uint8_t)((y_px + h > 64U) ? 64U : (y_px + h));

    for (uint8_t py = y_px; py < y_end; py++) {
        uint8_t p = (uint8_t)(py >> 3);
        uint8_t mask = (uint8_t)(1U << (py & 0x07U));
        for (uint8_t px = x; px < x_end; px++) {
            s_oled_fb[p][px] ^= mask;
        }
    }
}

void OLED_FB_DrawVLine(uint8_t x, uint8_t y0, uint8_t y1)
{
    if (x >= 128U) return;
    if (y1 >= 64U) y1 = 63U;
    for (uint8_t y = y0; y <= y1; y++) {
        FB_SetPixel(x, y);
    }
}

void OLED_FB_SetPixel(int16_t x, int16_t y, uint8_t color)
{
    if (x < 0 || x >= 128 || y < 0 || y >= 64) return;
    uint8_t page = (uint8_t)((uint16_t)y >> 3);
    uint8_t mask = (uint8_t)(1U << ((uint16_t)y & 0x07U));
    if (color == OLED_COLOR_WHITE) {
        s_oled_fb[page][x] |= mask;
    } else if (color == OLED_COLOR_BLACK) {
        s_oled_fb[page][x] &= (uint8_t)(~mask);
    } else {
        s_oled_fb[page][x] ^= mask;
    }
}

void OLED_FB_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
    int16_t dx = (x1 >= x0) ? (int16_t)(x1 - x0) : (int16_t)(x0 - x1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = (y1 >= y0) ? (int16_t)-(y1 - y0) : (int16_t)-(y0 - y1);
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = (int16_t)(dx + dy);

    for (uint16_t steps = 0; steps < 384U; steps++) {
        OLED_FB_SetPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = (int16_t)(2 * err);
        if (e2 >= dy) {
            err = (int16_t)(err + dy);
            x0 = (int16_t)(x0 + sx);
        }
        if (e2 <= dx) {
            err = (int16_t)(err + dx);
            y0 = (int16_t)(y0 + sy);
        }
    }
}

void OLED_FB_FillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color)
{
    if (w <= 0 || h <= 0) return;
    int16_t x0 = (x < 0) ? 0 : x;
    int16_t y0 = (y < 0) ? 0 : y;
    int16_t x1 = (int16_t)(x + w);
    int16_t y1 = (int16_t)(y + h);
    if (x1 > 128) x1 = 128;
    if (y1 > 64) y1 = 64;
    if (x0 >= x1 || y0 >= y1) return;

    for (int16_t py = y0; py < y1; py++) {
        uint8_t page = (uint8_t)((uint16_t)py >> 3);
        uint8_t mask = (uint8_t)(1U << ((uint16_t)py & 0x07U));
        for (int16_t px = x0; px < x1; px++) {
            if (color == OLED_COLOR_WHITE) {
                s_oled_fb[page][px] |= mask;
            } else if (color == OLED_COLOR_BLACK) {
                s_oled_fb[page][px] &= (uint8_t)(~mask);
            } else {
                s_oled_fb[page][px] ^= mask;
            }
        }
    }
}

void OLED_FB_DrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color)
{
    if (w <= 0 || h <= 0) return;
    int16_t x2 = (int16_t)(x + w - 1);
    int16_t y2 = (int16_t)(y + h - 1);
    OLED_FB_DrawLine(x, y, x2, y, color);
    OLED_FB_DrawLine(x, y2, x2, y2, color);
    if (h > 2) {
        OLED_FB_DrawLine(x, (int16_t)(y + 1), x, (int16_t)(y2 - 1), color);
        if (w > 1) {
            OLED_FB_DrawLine(x2, (int16_t)(y + 1), x2, (int16_t)(y2 - 1), color);
        }
    }
}

void OLED_FB_DrawCircle(int16_t xc, int16_t yc, int16_t r, uint8_t color)
{
    if (r < 0) return;
    int16_t x = 0;
    int16_t y = r;
    int16_t d = (int16_t)(3 - 2 * r);
    while (y >= x) {
        OLED_FB_SetPixel((int16_t)(xc + x), (int16_t)(yc + y), color);
        OLED_FB_SetPixel((int16_t)(xc - x), (int16_t)(yc + y), color);
        OLED_FB_SetPixel((int16_t)(xc + x), (int16_t)(yc - y), color);
        OLED_FB_SetPixel((int16_t)(xc - x), (int16_t)(yc - y), color);
        if (x != y) {
            OLED_FB_SetPixel((int16_t)(xc + y), (int16_t)(yc + x), color);
            OLED_FB_SetPixel((int16_t)(xc - y), (int16_t)(yc + x), color);
            OLED_FB_SetPixel((int16_t)(xc + y), (int16_t)(yc - x), color);
            OLED_FB_SetPixel((int16_t)(xc - y), (int16_t)(yc - x), color);
        }
        x++;
        if (d > 0) {
            y--;
            d = (int16_t)(d + 4 * (x - y) + 10);
        } else {
            d = (int16_t)(d + 4 * x + 6);
        }
    }
}

static uint16_t OLED_MeasureText16Width(const char *str)
{
    uint16_t w = 0;
    while (str != 0 && *str != '\0') {
        uint8_t ch = (uint8_t)*str;
        if (ch < 0x80U) {
            w += 8U;
            str++;
        } else if ((ch & 0xE0U) == 0xC0U) {
            if (str[1] == '\0') break;
            w += 8U;
            str += 2;
        } else if ((ch & 0xF0U) == 0xE0U) {
            if (str[1] == '\0' || str[2] == '\0') break;
            w += 16U;
            str += 3;
        } else {
            str++;
        }
    }
    return w;
}

void OLED_FB_DrawText16(uint8_t x, uint8_t page, const char *str)
{
    if (page >= 7U || str == 0) return;

    const uint16_t hz_cnt = (uint16_t)(sizeof(HZ_16x16) / sizeof(HZ_16x16[0]));

    while (*str != '\0' && x < 128U) {
        uint8_t ch = (uint8_t)*str;
        if (ch < 0x80U) {
            if (ch < ' ' || ch > '~') {
                ch = ' ';
            }
            if ((uint16_t)x + 8U <= 128U) {
                uint8_t idx = (uint8_t)(ch - ' ');
                memcpy(&s_oled_fb[page][x], &font_8x16[idx][0], 8U);
                memcpy(&s_oled_fb[page + 1U][x], &font_8x16[idx][8], 8U);
            }
            x = (uint8_t)(x + 8U);
            str++;
        } else if ((ch & 0xE0U) == 0xC0U) {
            // 2 字节 UTF-8: 支持 '°' (U+00B0 -> 0xC2 0xB0), 使用 font_8x16[95]
            if (str[1] == '\0') break;
            if ((uint8_t)str[0] == 0xC2U && (uint8_t)str[1] == 0xB0U && (uint16_t)x + 8U <= 128U) {
                memcpy(&s_oled_fb[page][x], &font_8x16[95][0], 8U);
                memcpy(&s_oled_fb[page + 1U][x], &font_8x16[95][8], 8U);
            }
            x = (uint8_t)(x + 8U);
            str += 2;
        } else if ((ch & 0xF0U) == 0xE0U) {
            // 3 字节 UTF-8 中文/符号
            if (str[1] == '\0' || str[2] == '\0') break;
            if ((uint16_t)x + 16U <= 128U) {
                for (uint16_t i = 0; i < hz_cnt; i++) {
                    if (HZ_16x16[i].Index[0] == str[0] &&
                        HZ_16x16[i].Index[1] == str[1] &&
                        HZ_16x16[i].Index[2] == str[2]) {
                        memcpy(&s_oled_fb[page][x], &HZ_16x16[i].Msk[0], 16U);
                        memcpy(&s_oled_fb[page + 1U][x], &HZ_16x16[i].Msk[16], 16U);
                        break;
                    }
                }
            }
            x = (uint8_t)(x + 16U);
            str += 3;
        } else {
            str++;
        }
    }
}

void OLED_FB_DrawText16Right(uint8_t right_x, uint8_t page, const char *str)
{
    uint16_t w = OLED_MeasureText16Width(str);
    uint8_t x = (w < (uint16_t)right_x) ? (uint8_t)(right_x - w) : 0U;
    OLED_FB_DrawText16(x, page, str);
}

void OLED_FB_DrawText16Center(uint8_t page, const char *str)
{
    uint16_t w = OLED_MeasureText16Width(str);
    uint8_t x = (w < 128U) ? (uint8_t)((128U - w) / 2U) : 0U;
    OLED_FB_DrawText16(x, page, str);
}

void OLED_FB_DrawText8(uint8_t x, uint8_t page, const char *str)
{
    if (page >= 8U || str == 0) return;

    while (*str != '\0' && (uint16_t)x + 6U <= 128U) {
        uint8_t ch = (uint8_t)*str++;
        if (ch < ' ' || ch > '~') {
            ch = ' ';
        }
        memcpy(&s_oled_fb[page][x], font_6x8[ch - ' '], 6U);
        x = (uint8_t)(x + 6U);
    }
}

void OLED_FB_DrawText8Right(uint8_t right_x, uint8_t page, const char *str)
{
    if (str == 0) return;
    uint16_t w = (uint16_t)strlen(str) * 6U;
    uint8_t x = (w < (uint16_t)right_x) ? (uint8_t)(right_x - w) : 0U;
    OLED_FB_DrawText8(x, page, str);
}

void OLED_FB_DrawText8Center(uint8_t page, const char *str)
{
    if (str == 0) return;
    uint16_t w = (uint16_t)strlen(str) * 6U;
    uint8_t x = (w < 128U) ? (uint8_t)((128U - w) / 2U) : 0U;
    OLED_FB_DrawText8(x, page, str);
}

void OLED_FB_DrawCurveGraph(uint8_t start_page, uint8_t page_cnt,
                            const uint16_t *pts_mv, uint16_t count,
                            uint16_t v_min_mv, uint16_t v_max_mv)
{
    if (start_page >= 8U || page_cnt < 2U) return;
    if ((uint16_t)start_page + page_cnt > 8U) {
        page_cnt = (uint8_t)(8U - start_page);
    }

    for (uint8_t p = 0; p < page_cnt; p++) {
        memset(s_oled_fb[start_page + p], 0, 128U);
    }

    if (v_max_mv <= v_min_mv + 50U) {
        v_max_mv = (uint16_t)(v_min_mv + 50U);
    }

    uint8_t y_base = (uint8_t)(start_page * 8U);
    uint8_t height = (uint8_t)(page_cnt * 8U);
    uint8_t y_axis = (uint8_t)(height - 1U);      // X 轴底线
    uint8_t y_span = (uint8_t)(height - 2U);      // 有效绘图高度 (0 = Vmax, y_span = Vmin)
    uint8_t y_mid  = (uint8_t)(y_span / 2U);

    // 1. 坐标轴与 50% 参考虚线
    for (uint8_t py = 0; py < height; py++) {
        FB_SetPixel(0, (uint8_t)(y_base + py));
    }
    FB_SetPixel(1, y_base);                     FB_SetPixel(2, y_base);
    FB_SetPixel(1, (uint8_t)(y_base + y_mid));  FB_SetPixel(2, (uint8_t)(y_base + y_mid));
    FB_SetPixel(1, (uint8_t)(y_base + y_span)); FB_SetPixel(2, (uint8_t)(y_base + y_span));

    for (uint8_t x = 0; x < 128U; x++) {
        FB_SetPixel(x, (uint8_t)(y_base + y_axis));
        if ((x & 0x03U) == 0U) {
            FB_SetPixel(x, (uint8_t)(y_base + y_mid));
        }
    }
    FB_SetPixel(33,  (uint8_t)(y_base + y_span));
    FB_SetPixel(65,  (uint8_t)(y_base + y_span));
    FB_SetPixel(96,  (uint8_t)(y_base + y_span));
    FB_SetPixel(127, (uint8_t)(y_base + y_span));

    // 2. 放电电压曲线 (x = 2 .. 127, 平滑插值 + 纵向连线)
    if (pts_mv != 0 && count > 0U) {
        uint32_t span_mv = (uint32_t)(v_max_mv - v_min_mv);
        uint8_t prev_py = 0;

        if (count == 1U) {
            uint16_t v = pts_mv[0];
            if (v < v_min_mv) v = v_min_mv;
            if (v > v_max_mv) v = v_max_mv;
            uint8_t py = (uint8_t)(y_span - ((uint32_t)(v - v_min_mv) * (uint32_t)y_span) / span_mv);
            FB_SetPixel(2, (uint8_t)(y_base + py));
            FB_SetPixel(3, (uint8_t)(y_base + py));
        } else {
            uint8_t plot_w = 125U;
            for (uint8_t dx = 0; dx <= plot_w; dx++) {
                uint32_t pos_fp = ((uint32_t)dx * (uint32_t)(count - 1U) * 256UL) / (uint32_t)plot_w;
                uint16_t idx = (uint16_t)(pos_fp >> 8);
                uint8_t frac = (uint8_t)(pos_fp & 0xFFU);

                uint32_t v_interp;
                if (idx >= count - 1U) {
                    v_interp = pts_mv[count - 1U];
                } else {
                    v_interp = ((uint32_t)pts_mv[idx] * (256UL - frac) + (uint32_t)pts_mv[idx + 1U] * frac) >> 8;
                }

                if (v_interp < v_min_mv) v_interp = v_min_mv;
                if (v_interp > v_max_mv) v_interp = v_max_mv;

                uint8_t py = (uint8_t)(y_span - ((v_interp - v_min_mv) * (uint32_t)y_span) / span_mv);
                uint8_t x = (uint8_t)(2U + dx);

                if (dx == 0U) {
                    FB_SetPixel(x, (uint8_t)(y_base + py));
                } else {
                    uint8_t y0 = (prev_py < py) ? prev_py : py;
                    uint8_t y1 = (prev_py < py) ? py : prev_py;
                    for (uint8_t y = y0; y <= y1; y++) {
                        FB_SetPixel(x, (uint8_t)(y_base + y));
                    }
                }
                prev_py = py;
            }
        }
    }
}
