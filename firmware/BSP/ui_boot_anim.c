#include "ui_boot_anim.h"
#include "drv_ssd1306.h"
#include "drv_encoder.h"
#include "bsp_buzzer.h"
#include <stdio.h>
#include <string.h>

// 256 等分全圆周正弦表（仅存 1/4 周期 65 点 Q8 定点数 [0..256]，极省 Flash）
static const uint16_t s_sin_q8[65] = {
      0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
     98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256,
    256
};

static int16_t isin_q8(int32_t ang256)
{
    uint8_t a = (uint8_t)(ang256 & 0xFF);
    if (a < 64U)  return (int16_t)s_sin_q8[a];
    if (a < 128U) return (int16_t)s_sin_q8[128U - a];
    if (a < 192U) return -(int16_t)s_sin_q8[a - 128U];
    return -(int16_t)s_sin_q8[256U - a];
}

static int16_t icos_q8(int32_t ang256)
{
    return isin_q8(ang256 + 64);
}

static uint32_t anim_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352DUL;
    x ^= x >> 15;
    x *= 0x846CA68BUL;
    x ^= x >> 16;
    return x;
}

static const char * const s_anim_names[BOOT_ANIM_COUNT] = {
    "01:3D立方",
    "02:示波器",
    "03:雷达波",
    "04:矩阵雨",
    "05:超空间",
    "06:粒子环",
    "07:李萨如",
    "08:光电路",
    "09:频谱柱",
    "10:指针表"
};

const char *BootAnim_GetName(uint8_t anim_id)
{
    if (anim_id < 1U || anim_id > BOOT_ANIM_COUNT) {
        anim_id = 1U;
    }
    return s_anim_names[anim_id - 1U];
}

// ====================================================================
// 01: 3D 透视旋转立方体 + 内嵌八面体 (f: 0..63 适配 2.15s)
// ====================================================================
static void Anim_Render_Cube3D(uint8_t f)
{
    static const int8_t cv[8][3] = {
        {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
        {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}
    };
    static const uint8_t ce[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4}, {0,4},{1,5},{2,6},{3,7}
    };
    static const int8_t ov[6][3] = {
        { 1, 0, 0}, {-1, 0, 0}, { 0, 1, 0}, { 0,-1, 0}, { 0, 0, 1}, { 0, 0,-1}
    };
    static const uint8_t oe[12][2] = {
        {0,2},{0,3},{0,4},{0,5}, {1,2},{1,3},{1,4},{1,5}, {2,4},{4,3},{3,5},{5,2}
    };

    int16_t scale = (f < 14U) ? (int16_t)(5 + (f * 13) / 14) :
                    ((f < 20U) ? (int16_t)(18 - ((20 - f) / 3)) : 16);
    int16_t ax = (int16_t)(f * 4 + 18);
    int16_t ay = (int16_t)(f * 7);
    int16_t sx = isin_q8(ax), cx = icos_q8(ax);
    int16_t sy = isin_q8(ay), cy = icos_q8(ay);

    int16_t px[8], py[8];
    for (uint8_t i = 0; i < 8U; i++) {
        int32_t x = (int32_t)cv[i][0] * scale;
        int32_t y = (int32_t)cv[i][1] * scale;
        int32_t z = (int32_t)cv[i][2] * scale;
        int32_t x1 = (x * cy + z * sy) >> 8;
        int32_t z1 = (-x * sy + z * cy) >> 8;
        int32_t y2 = (y * cx - z1 * sx) >> 8;
        int32_t z2 = (y * sx + z1 * cx) >> 8;
        int32_t d = 76 + z2;
        if (d < 24) d = 24;
        px[i] = (int16_t)(30 + (x1 * 68) / d);
        py[i] = (int16_t)(32 + (y2 * 68) / d);
    }
    for (uint8_t e = 0; e < 12U; e++) {
        OLED_FB_DrawLine(px[ce[e][0]], py[ce[e][0]], px[ce[e][1]], py[ce[e][1]], OLED_COLOR_WHITE);
    }

    int16_t ox[6], oy[6];
    int16_t oscale = (int16_t)((scale * 13) / 16);
    int16_t syi = isin_q8(-ay), cyi = icos_q8(-ay);
    for (uint8_t i = 0; i < 6U; i++) {
        int32_t x = (int32_t)ov[i][0] * oscale;
        int32_t y = (int32_t)ov[i][1] * oscale;
        int32_t z = (int32_t)ov[i][2] * oscale;
        int32_t x1 = (x * cyi + z * syi) >> 8;
        int32_t z1 = (-x * syi + z * cyi) >> 8;
        int32_t y2 = (y * cx - z1 * sx) >> 8;
        int32_t z2 = (y * sx + z1 * cx) >> 8;
        int32_t d = 76 + z2;
        if (d < 24) d = 24;
        ox[i] = (int16_t)(30 + (x1 * 68) / d);
        oy[i] = (int16_t)(32 + (y2 * 68) / d);
    }
    for (uint8_t e = 0; e < 12U; e++) {
        OLED_FB_DrawLine(ox[oe[e][0]], oy[oe[e][0]], ox[oe[e][1]], oy[oe[e][1]], OLED_COLOR_WHITE);
    }

    if (f >= 6U)  OLED_FB_DrawText16(64U, 0U, "CW32 35W");
    if (f >= 16U) OLED_FB_DrawText16(64U, 2U, "智能负载");
    if (f >= 26U) OLED_FB_DrawText8(68U, 5U, (f >= 54U) ? "SYSTEM OK" : "BOOTING..");
    OLED_FB_DrawRect(64, 51, 62, 8, OLED_COLOR_WHITE);
    int16_t fill_w = (int16_t)((f * 58) / (BOOT_ANIM_FRAMES - 1U));
    if (fill_w > 0) OLED_FB_FillRect(66, 53, fill_w, 4, OLED_COLOR_WHITE);
}

// ====================================================================
// 02: 双踪谐波示波器收敛
// ====================================================================
static void Anim_Render_Scope(uint8_t f)
{
    for (int16_t y = 0; y < 64; y += 16) {
        for (int16_t x = 0; x < 128; x += 4) OLED_FB_SetPixel(x, y, OLED_COLOR_WHITE);
    }
    for (int16_t x = 0; x < 128; x += 16) {
        for (int16_t y = 0; y < 64; y += 4) OLED_FB_SetPixel(x, y, OLED_COLOR_WHITE);
    }
    for (int16_t x = 0; x < 128; x += 2) OLED_FB_SetPixel(x, 32, OLED_COLOR_WHITE);

    int16_t damp = (f < 30U) ? 256 : ((f < 44U) ? (int16_t)(256 - ((f - 30U) * 256) / 14) : 0);
    if (damp > 0) {
        int16_t py1 = 32;
        for (int16_t x = 0; x < 128; x += 2) {
            int32_t s1 = (isin_q8(x * 6 + f * 17) * 14 + isin_q8(x * 18 - f * 22) * 5) >> 8;
            int32_t s2 = (icos_q8(x * 4 - f * 13) * 12) >> 8;
            int16_t y1 = (int16_t)(32 - ((s1 * damp) >> 8));
            int16_t y2 = (int16_t)(32 - ((s2 * damp) >> 8));
            if (x > 0) {
                OLED_FB_DrawLine(x - 2, py1, x, y1, OLED_COLOR_WHITE);
                OLED_FB_SetPixel(x, y2, OLED_COLOR_WHITE);
            }
            py1 = y1;
        }
    } else {
        OLED_FB_DrawLine(0, 32, 127, 32, OLED_COLOR_WHITE);
    }

    if (f >= 37U) {
        int16_t hw = (f < 46U) ? (int16_t)(((f - 36U) * 50) / 10) : 50;
        OLED_FB_FillRect(64 - hw, 14, hw * 2, 36, OLED_COLOR_BLACK);
        OLED_FB_DrawRect(64 - hw, 14, hw * 2, 36, OLED_COLOR_WHITE);
        if (f >= 45U) {
            OLED_FB_DrawText16Center(2U, "智能电子负载");
            OLED_FB_DrawText16Center(4U, "CW32 35W");
        }
    }
}

// ====================================================================
// 03: 360度相控阵雷达扫描
// ====================================================================
static void Anim_Render_Radar(uint8_t f)
{
    static const int8_t b_dx[5] = { 12, -16,  8, -10,  18 };
    static const int8_t b_dy[5] = { -14, -8, 15,  14,  -4 };
    static const uint8_t b_a[5] = { 220, 148, 36,  92, 248 };

    const int16_t cx = 31, cy = 32;
    OLED_FB_DrawCircle(cx, cy, 30, OLED_COLOR_WHITE);
    OLED_FB_DrawCircle(cx, cy, 20, OLED_COLOR_WHITE);
    OLED_FB_DrawCircle(cx, cy, 10, OLED_COLOR_WHITE);
    for (int16_t d = -30; d <= 30; d += 3) {
        OLED_FB_SetPixel(cx + d, cy, OLED_COLOR_WHITE);
        OLED_FB_SetPixel(cx, cy + d, OLED_COLOR_WHITE);
    }

    uint8_t beam = (uint8_t)(f * 8U);
    for (uint8_t t = 0; t < 4U; t++) {
        uint8_t ta = (uint8_t)(beam - t * 6U);
        int16_t ex = (int16_t)(cx + (icos_q8(ta) * 29) / 256);
        int16_t ey = (int16_t)(cy + (isin_q8(ta) * 29) / 256);
        if (t == 0U) {
            OLED_FB_DrawLine(cx, cy, ex, ey, OLED_COLOR_WHITE);
        } else {
            for (uint8_t k = 2U; k < 29U; k += (uint8_t)(t + 1U)) {
                OLED_FB_SetPixel(cx + (icos_q8(ta) * k) / 256,
                                 cy + (isin_q8(ta) * k) / 256, OLED_COLOR_WHITE);
            }
        }
    }

    uint8_t locks = 0;
    for (uint8_t i = 0; i < 5U; i++) {
        uint8_t age = (uint8_t)(beam - b_a[i]);
        if (age < 150U || f >= 54U) {
            int16_t bx = cx + b_dx[i], by = cy + b_dy[i];
            if (age < 45U || f >= 54U) {
                OLED_FB_FillRect(bx - 1, by - 1, 3, 3, OLED_COLOR_WHITE);
            } else {
                OLED_FB_SetPixel(bx, by, OLED_COLOR_WHITE);
            }
            locks++;
        }
    }

    OLED_FB_DrawText16(64U, 0U, "CW32负载");
    OLED_FB_DrawText16(64U, 2U, "35W 精密");
    char sbuf[16];
    uint16_t deg = ((uint16_t)beam * 360U) >> 8;
    snprintf(sbuf, sizeof(sbuf), "AZM:%3u", (unsigned)deg);
    OLED_FB_DrawText8(68U, 5U, sbuf);
    snprintf(sbuf, sizeof(sbuf), "TGT:%u/5", (unsigned)locks);
    OLED_FB_DrawText8(68U, 6U, sbuf);
    OLED_FB_DrawRect(68, 57, 56, 5, OLED_COLOR_WHITE);
    OLED_FB_FillRect(70, 59, (int16_t)((f * 52) / (BOOT_ANIM_FRAMES - 1U)), 1, OLED_COLOR_WHITE);
}

// ====================================================================
// 04: 赛博数字矩阵雨
// ====================================================================
static void Anim_Render_Matrix(uint8_t f)
{
    for (uint8_t c = 0; c < 21U; c++) {
        uint32_t h = anim_hash((uint32_t)c * 7919UL + 17UL);
        int16_t spd = (int16_t)(3 + (h % 3U));
        int16_t off = (int16_t)(h % 88U);
        int16_t head = (int16_t)((off + (int16_t)f * spd) % 92);
        int16_t x = (int16_t)(c * 6 + 2);
        for (int16_t k = 0; k < 7; k++) {
            int16_t y = (int16_t)(head - k * 5);
            if (y >= 0 && y < 64) {
                if (k == 0) {
                    OLED_FB_FillRect(x, y, 3, 3, OLED_COLOR_WHITE);
                } else if (k < 4) {
                    OLED_FB_FillRect(x, y, 2, 3, OLED_COLOR_WHITE);
                } else {
                    OLED_FB_SetPixel(x + 1, y, OLED_COLOR_WHITE);
                    OLED_FB_SetPixel(x, y + 1, OLED_COLOR_WHITE);
                }
            }
        }
    }

    if (f >= 36U) {
        int16_t h = (f < 45U) ? (int16_t)(((f - 35U) * 18) / 10) : 18;
        OLED_FB_FillRect(12, 32 - h, 104, h * 2, OLED_COLOR_BLACK);
        OLED_FB_DrawRect(12, 32 - h, 104, h * 2, OLED_COLOR_WHITE);
        if (f >= 45U) {
            OLED_FB_DrawText16Center(2U, "智能电子负载");
            OLED_FB_DrawText16Center(4U, "CW32F030 35W");
        }
    }
}

// ====================================================================
// 05: 3D 星际曲速穿梭 (无易漏单帧条件，全程连贯爆发)
// ====================================================================
static void Anim_Render_Warp(uint8_t f)
{
    int16_t spd = (f < 16U) ? 3 : ((f < 36U) ? 6 : 8);
    for (uint8_t i = 0; i < 36U; i++) {
        uint32_t h = anim_hash((uint32_t)i * 3571UL + 99UL);
        int16_t sx = (int16_t)((int32_t)(h & 0x7FU) - 64);
        int16_t sy = (int16_t)((int32_t)((h >> 7) & 0x7FU) - 64);
        if (sx > -6 && sx < 6 && sy > -6 && sy < 6) sx += 18;
        uint8_t z0 = (uint8_t)((h >> 14) & 0x7FU);
        int16_t z = (int16_t)(128 - ((z0 + (uint16_t)f * (uint16_t)spd) & 0x7FU));
        int16_t z_prev = (int16_t)(z + spd * 3 + 2);
        if (z < 6) z = 6;
        int16_t x1 = (int16_t)(64 + (sx * 48) / z);
        int16_t y1 = (int16_t)(32 + (sy * 28) / z);
        int16_t x0 = (int16_t)(64 + (sx * 48) / z_prev);
        int16_t y0 = (int16_t)(32 + (sy * 28) / z_prev);
        OLED_FB_DrawLine(x0, y0, x1, y1, OLED_COLOR_WHITE);
    }

    if (f >= 38U && f <= 48U) {
        OLED_FB_DrawCircle(64, 32, (int16_t)((f - 37U) * 6), OLED_COLOR_WHITE);
    }
    if (f >= 43U) {
        OLED_FB_FillRect(14, 14, 100, 36, OLED_COLOR_BLACK);
        OLED_FB_DrawRect(14, 14, 100, 36, OLED_COLOR_WHITE);
        OLED_FB_DrawText16Center(2U, "CW32 35W");
        OLED_FB_DrawText16Center(4U, "智能电子负载");
    }
}

// ====================================================================
// 06: 黄金螺旋粒子聚爆
// ====================================================================
static void Anim_Render_Particle(uint8_t f)
{
    for (uint8_t i = 0; i < 42U; i++) {
        int16_t ang = (int16_t)((uint16_t)i * 97U + (uint16_t)f * (uint16_t)(6U + f / 10U));
        int16_t r;
        if (f < 36U) {
            int16_t base_r = (int16_t)(62 - (f * 60) / 36);
            r = (int16_t)((base_r * (int16_t)(55 + (i % 45))) / 100);
        } else {
            int16_t ex = (int16_t)(f - 36U);
            r = (int16_t)(4 + (ex * (int16_t)(38 + (i % 55))) / 20);
        }
        int16_t x = (int16_t)(64 + (icos_q8(ang) * r) / 256);
        int16_t y = (int16_t)(32 + (isin_q8(ang) * r) / 512);
        if (f < 36U && r > 6) {
            int16_t tx = (int16_t)(64 + (icos_q8(ang - 12) * (r + 5)) / 256);
            int16_t ty = (int16_t)(32 + (isin_q8(ang - 12) * (r + 5)) / 512);
            OLED_FB_DrawLine(x, y, tx, ty, OLED_COLOR_WHITE);
        } else {
            OLED_FB_FillRect(x, y, 2, 2, OLED_COLOR_WHITE);
        }
    }

    if (f >= 36U) {
        int16_t r1 = (int16_t)((f - 36U) * 5);
        int16_t r2 = (int16_t)((f - 39U) * 4);
        if (r1 < 76) OLED_FB_DrawCircle(64, 32, r1, OLED_COLOR_WHITE);
        if (r2 > 0 && r2 < 76) OLED_FB_DrawCircle(64, 32, r2, OLED_COLOR_WHITE);
    }
    if (f >= 41U) {
        OLED_FB_FillRect(14, 14, 100, 36, OLED_COLOR_BLACK);
        OLED_FB_DrawRect(14, 14, 100, 36, OLED_COLOR_WHITE);
        OLED_FB_DrawText16Center(2U, "智能电子负载");
        OLED_FB_DrawText16Center(4U, "CW32 35W");
    }
}

// ====================================================================
// 07: 李萨如谐振轨线 (3:4 Attractor)
// ====================================================================
static void Anim_Render_Lissajous(uint8_t f)
{
    uint8_t segs = (f < 28U) ? (uint8_t)(8U + f * 2U) : 64U;
    int16_t phi = (int16_t)(f * 6);
    int16_t px = 0, py = 0;

    for (uint8_t i = 0; i <= segs; i++) {
        int16_t t = (int16_t)(i * 4);
        int16_t x = (int16_t)(64 + (isin_q8(3 * t + phi) * 56) / 256);
        int16_t y = (int16_t)(32 + (isin_q8(4 * t) * 28) / 256);
        if (i > 0U) {
            OLED_FB_DrawLine(px, py, x, y, OLED_COLOR_WHITE);
        }
        px = x;
        py = y;
    }

    if (f >= 39U) {
        OLED_FB_FillRect(16, 14, 96, 36, OLED_COLOR_BLACK);
        OLED_FB_DrawRect(16, 14, 96, 36, OLED_COLOR_WHITE);
        OLED_FB_DrawText16Center(2U, "CW32 35W");
        OLED_FB_DrawText16Center(4U, "智能负载");
    }
}

// ====================================================================
// 08: PCB 光电路脉冲激活 (修正上下对称拐点精确插值)
// ====================================================================
static void Anim_Render_Circuit(uint8_t f)
{
    static const int8_t tr_x[4][3] = {
        { 0, 22, 42}, { 0, 26, 42}, {127, 105, 85}, {127, 101, 85}
    };
    static const int8_t tr_y[4][3] = {
        { 6,  6, 20}, {42, 42, 34}, {  6,   6, 20}, { 42,  42, 34}
    };

    OLED_FB_DrawRect(42, 14, 44, 30, OLED_COLOR_WHITE);
    OLED_FB_DrawRect(44, 16, 40, 26, OLED_COLOR_WHITE);
    for (int16_t i = 0; i < 5; i++) {
        OLED_FB_FillRect(48 + i * 7, 10, 2, 4, OLED_COLOR_WHITE);
        OLED_FB_FillRect(48 + i * 7, 44, 2, 3, OLED_COLOR_WHITE);
    }

    for (uint8_t k = 0; k < 4U; k++) {
        OLED_FB_DrawLine(tr_x[k][0], tr_y[k][0], tr_x[k][1], tr_y[k][1], OLED_COLOR_WHITE);
        OLED_FB_DrawLine(tr_x[k][1], tr_y[k][1], tr_x[k][2], tr_y[k][2], OLED_COLOR_WHITE);
        OLED_FB_DrawCircle(tr_x[k][1], tr_y[k][1], 2, OLED_COLOR_WHITE);

        if (f < 40U) {
            int16_t p = (int16_t)((f * 44) / 36);
            if (p > 44) p = 44;
            int16_t px, py;
            if (p <= 22) {
                px = (int16_t)(tr_x[k][0] + ((tr_x[k][1] - tr_x[k][0]) * p) / 22);
                py = tr_y[k][0];
            } else {
                int16_t sub = (int16_t)(p - 22);
                px = (int16_t)(tr_x[k][1] + ((tr_x[k][2] - tr_x[k][1]) * sub) / 22);
                py = (int16_t)(tr_y[k][1] + ((tr_y[k][2] - tr_y[k][1]) * sub) / 22);
            }
            OLED_FB_FillRect(px - 2, py - 2, 5, 5, OLED_COLOR_WHITE);
        }
    }

    if (f >= 30U) {
        OLED_FB_DrawText16(48U, 3U, "CW32");
    }
    if (f >= 39U) {
        OLED_FB_FillRect(0, 48, 128, 16, OLED_COLOR_BLACK);
        OLED_FB_DrawText16Center(6U, "35W 智能负载");
    }
}

// ====================================================================
// 09: 16 段钢琴音乐频谱与峰值悬浮
// ====================================================================
static void Anim_Render_Spectrum(uint8_t f)
{
    OLED_FB_DrawText16Center(0U, "CW32 智能负载");
    OLED_FB_DrawLine(0, 17, 127, 17, OLED_COLOR_WHITE);

    for (uint8_t b = 0; b < 16U; b++) {
        int16_t h = 4;
        int16_t peak = 4;
        for (int8_t lag = 0; lag < 6; lag++) {
            int16_t ff = (int16_t)f - (int16_t)lag * 2;
            if (ff < 0) ff = 0;
            int32_t s = 18 + ((isin_q8(ff * 15 + b * 29) * 14 + icos_q8(ff * 10 - b * 43) * 10) >> 8);
            int16_t val = (int16_t)s;
            if (f > 50U) {
                int16_t chord = (int16_t)(10 + ((isin_q8(b * 8) * 16) >> 8));
                int16_t mix = (int16_t)(f - 50U);
                val = (int16_t)((val * (13 - mix) + chord * mix) / 13);
            }
            if (val < 3) val = 3;
            if (val > 42) val = 42;
            if (lag == 0) h = val;
            int16_t dec_val = (int16_t)(val - lag);
            if (dec_val > peak) peak = dec_val;
        }

        int16_t x = (int16_t)(b * 8 + 1);
        for (int16_t seg = 0; seg < h; seg += 4) {
            int16_t sh = (seg + 3 <= h) ? 3 : (h - seg);
            OLED_FB_FillRect(x, 63 - seg - sh, 6, sh, OLED_COLOR_WHITE);
        }
        int16_t py = (int16_t)(62 - peak);
        if (py >= 19 && py <= 63) {
            OLED_FB_DrawLine(x, py, x + 5, py, OLED_COLOR_WHITE);
        }
    }
}

// ====================================================================
// 10: 精密模拟指针仪表自检
// ====================================================================
static void Anim_Render_Gauge(uint8_t f)
{
    const int16_t cx = 64, cy = 50, r = 33;
    OLED_FB_DrawText16Center(0U, "CW32 智能负载");

    for (int16_t a = 136; a <= 248; a += 2) {
        int16_t ax = (int16_t)(cx + (icos_q8(a) * r) / 256);
        int16_t ay = (int16_t)(cy + (isin_q8(a) * r) / 256);
        OLED_FB_SetPixel(ax, ay, OLED_COLOR_WHITE);
        OLED_FB_SetPixel(cx + (icos_q8(a) * (r - 1)) / 256,
                         cy + (isin_q8(a) * (r - 1)) / 256, OLED_COLOR_WHITE);
    }
    for (uint8_t t = 0; t <= 10U; t++) {
        int16_t a = (int16_t)(136 + (t * 112) / 10);
        int16_t len = (t % 2U == 0U) ? 6 : 3;
        OLED_FB_DrawLine(cx + (icos_q8(a) * (r - 2)) / 256,
                         cy + (isin_q8(a) * (r - 2)) / 256,
                         cx + (icos_q8(a) * (r - 2 - len)) / 256,
                         cy + (isin_q8(a) * (r - 2 - len)) / 256, OLED_COLOR_WHITE);
    }

    int16_t pct;
    if (f < 28U) {
        pct = (int16_t)((f * 105) / 28);
    } else if (f < 46U) {
        pct = (int16_t)(105 - ((f - 28U) * 40) / 18);
    } else {
        pct = 65;
    }
    int16_t na = (int16_t)(136 + (pct * 112) / 100);
    int16_t nx = (int16_t)(cx + (icos_q8(na) * (r - 7)) / 256);
    int16_t ny = (int16_t)(cy + (isin_q8(na) * (r - 7)) / 256);
    OLED_FB_DrawLine(cx, cy, nx, ny, OLED_COLOR_WHITE);
    OLED_FB_DrawLine(cx + 1, cy, nx, ny, OLED_COLOR_WHITE);
    OLED_FB_FillRect(cx - 2, cy - 2, 5, 5, OLED_COLOR_WHITE);

    char rbuf[16];
    uint16_t p_tenths = (uint16_t)((pct * 350) / 100);
    snprintf(rbuf, sizeof(rbuf), "%2u.%uW", (unsigned)(p_tenths / 10U), (unsigned)(p_tenths % 10U));
    OLED_FB_FillRect(47, 31, 34, 10, OLED_COLOR_BLACK);
    OLED_FB_DrawText8(49U, 4U, rbuf);
    OLED_FB_DrawText8Center(7U, (f >= 47U) ? "READY" : "SELF-TEST");
}

void BootAnim_RenderFrame(uint8_t anim_id, uint8_t frame)
{
    if (anim_id < 1U || anim_id > BOOT_ANIM_COUNT) anim_id = 1U;
    if (frame >= BOOT_ANIM_FRAMES) frame = BOOT_ANIM_FRAMES - 1U;

    OLED_FB_Clear();
    switch (anim_id) {
        case 1:  Anim_Render_Cube3D(frame);    break;
        case 2:  Anim_Render_Scope(frame);     break;
        case 3:  Anim_Render_Radar(frame);     break;
        case 4:  Anim_Render_Matrix(frame);    break;
        case 5:  Anim_Render_Warp(frame);      break;
        case 6:  Anim_Render_Particle(frame);  break;
        case 7:  Anim_Render_Lissajous(frame); break;
        case 8:  Anim_Render_Circuit(frame);   break;
        case 9:  Anim_Render_Spectrum(frame);  break;
        case 10: Anim_Render_Gauge(frame);     break;
        default: Anim_Render_Cube3D(frame);    break;
    }
}

void BootAnim_Play(uint8_t anim_id)
{
    uint16_t music_ms = Buzzer_GetBootMusicDurationMs();
    uint32_t target_ms = (music_ms > 0U) ? (uint32_t)music_ms : BOOT_ANIM_MS_SILENT;
    uint32_t start_tick = g_system_tick;
    uint8_t last_f = 0xFFU;

    (void)Encoder_GetButton();
    (void)Encoder_GetLongButton();
    (void)Encoder_GetDirection();

    while (1) {
        uint32_t elapsed = (uint32_t)(g_system_tick - start_tick);
        if (music_ms > 0U && !Buzzer_IsBusy() && elapsed >= 500UL) {
            break; // 最后一个音符落音瞬间立刻进入系统
        }
        if (music_ms == 0U && elapsed >= target_ms) {
            break;
        }

        uint32_t f = (elapsed * (uint32_t)(BOOT_ANIM_FRAMES + 3U)) / target_ms;
        if (f >= BOOT_ANIM_FRAMES) {
            f = BOOT_ANIM_FRAMES - 1U;
        }

        if ((uint8_t)f != last_f) {
            last_f = (uint8_t)f;
            BootAnim_RenderFrame(anim_id, last_f);
            OLED_FB_Flush();
        }

        if (Encoder_GetButton()) {
            break;
        }
    }

    Encoder_ResetSync();
}
