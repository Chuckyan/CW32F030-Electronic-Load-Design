#include "board.h"
#include "bsp_gpio.h"
#include "drv_ssd1306.h"
#include "drv_encoder.h"
#include "drv_ads1115.h"
#include "bsp_pwm.h"
#include "drv_temp.h"
#include "bsp_flash.h"
#include "bsp_buzzer.h"
#include "bsp_uart.h"
#include "ui_boot_anim.h"
#include <stdio.h>
#include <string.h>

// ====================================================================
// 系统设置项与默认值定义
// ====================================================================
#define SET_ITEM_COUNT          12U
#define UI_MENU_COUNT           7U
#define UI_DIM_TIMEOUT_MS       180000UL  // 无操作 3 分钟屏幕变暗
#define UI_SLEEP_TIMEOUT_MS     300000UL  // 无任务且无操作 5 分钟息屏并进入深度待机
#define OLED_CONTRAST_BRIGHT    0xCFU
#define OLED_CONTRAST_DIM       0x08U
#define XT30_PLUG_ON_V          0.50f
#define XT30_PLUG_OFF_V         0.25f

typedef enum {
    ERR_NONE = 0,
    ERR_OVP  = 1,
    ERR_OCP  = 2,
    ERR_OPP  = 3,
    ERR_OTP  = 4,
    ERR_ADC  = 5
} ErrorCode_t;

// ====================================================================
// 显存 UI 排版与定点格式化辅助函数（避免链接 printf_float 与 double 库，省 ~12KB Flash）
// ====================================================================
static uint8_t g_ui_dirty = 1;

static void Fmt_Fixed(char *out, uint16_t sz, float val, uint8_t dec, const char *suffix)
{
    static const uint32_t pow10_tbl[4] = {1UL, 10UL, 100UL, 1000UL};
    if (dec > 3U) dec = 3U;
    uint8_t neg = 0U;
    if (val < 0.0f) {
        neg = 1U;
        val = -val;
    }
    uint32_t scale = pow10_tbl[dec];
    uint32_t scaled = (uint32_t)(val * (float)scale + 0.5f);
    uint32_t ip = scaled / scale;
    uint32_t fp = scaled % scale;
    const char *sgn = (neg && scaled > 0UL) ? "-" : "";
    if (dec == 0U) {
        snprintf(out, sz, "%s%lu%s", sgn, (unsigned long)ip, suffix);
    } else if (dec == 1U) {
        snprintf(out, sz, "%s%lu.%01lu%s", sgn, (unsigned long)ip, (unsigned long)fp, suffix);
    } else if (dec == 2U) {
        snprintf(out, sz, "%s%lu.%02lu%s", sgn, (unsigned long)ip, (unsigned long)fp, suffix);
    } else {
        snprintf(out, sz, "%s%lu.%03lu%s", sgn, (unsigned long)ip, (unsigned long)fp, suffix);
    }
}

static void Fmt_Milli(char *out, uint16_t sz, uint32_t milli, uint8_t dec, const char *suffix)
{
    if (dec == 0U) {
        snprintf(out, sz, "%lu%s", (unsigned long)((milli + 500UL) / 1000UL), suffix);
    } else if (dec == 1U) {
        uint32_t v = (milli + 50UL) / 100UL;
        snprintf(out, sz, "%lu.%01lu%s", (unsigned long)(v / 10UL), (unsigned long)(v % 10UL), suffix);
    } else if (dec == 2U) {
        uint32_t v = (milli + 5UL) / 10UL;
        snprintf(out, sz, "%lu.%02lu%s", (unsigned long)(v / 100UL), (unsigned long)(v % 100UL), suffix);
    } else {
        snprintf(out, sz, "%lu.%03lu%s", (unsigned long)(milli / 1000UL), (unsigned long)(milli % 1000UL), suffix);
    }
}

static uint8_t UI_MeasureText16Width(const char *str)
{
    uint16_t w = 0U;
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
    return (w > 255U) ? 255U : (uint8_t)w;
}

static uint8_t UI_FormatTemp(char *out, uint16_t sz, int temp_int, NTC_Status_t ntc_status)
{
    if (ntc_status == NTC_STATUS_OK) {
        snprintf(out, sz, "%d℃", temp_int);
    } else {
        snprintf(out, sz, "%d°c", temp_int); // 未插 NTC 时以 °c 标识内核温度
    }
    uint8_t digits = (temp_int >= 100 || temp_int <= -10) ? 3U :
                     ((temp_int >= 10 || temp_int < 0) ? 2U : 1U);
    return (uint8_t)(digits * 8U + 16U); // ℃ 与 °c 宽度均为 16px
}

static void UI_DrawHeader(const char *mode_str, const char *state_str, uint8_t highlight_state,
                          uint16_t fan_rpm, int temp_int, NTC_Status_t ntc_status)
{
    char tbuf[16];
    char rbuf[12];

    uint8_t mode_w = UI_MeasureText16Width(mode_str);
    uint8_t state_x = (uint8_t)(mode_w + 3U);
    uint8_t state_w = UI_MeasureText16Width(state_str);
    uint8_t left_end = (uint8_t)(state_x + state_w + 1U);

    OLED_FB_DrawText16(0U, 0U, mode_str);
    // 模式与状态之间留 3px 清晰间隔，无多余分隔竖线
    OLED_FB_DrawText16(state_x, 0U, state_str);
    if (highlight_state && state_w > 0U) {
        OLED_FB_InvertRect((uint8_t)(state_x - 1U), 0U, (uint8_t)(state_w + 2U), 15U);
    }

    uint8_t temp_w = UI_FormatTemp(tbuf, sizeof(tbuf), temp_int, ntc_status);
    OLED_FB_DrawText16Right(128U, 0U, tbuf);

    // 紧贴温度左侧以双行 6x8 显示 PA12 实测风扇真实转速 (如 1250 / RPM)
    uint8_t spd_right = (uint8_t)(128U - temp_w - 2U);
    uint8_t avail = (spd_right > (uint8_t)(left_end + 2U)) ? (uint8_t)(spd_right - left_end - 2U) : 0U;
    if (fan_rpm < 1000U || (avail >= 24U && fan_rpm < 10000U)) {
        snprintf(rbuf, sizeof(rbuf), "%u", (unsigned)fan_rpm);
    } else if (avail >= 24U) {
        snprintf(rbuf, sizeof(rbuf), "%u.%uk", (unsigned)(fan_rpm / 1000U), (unsigned)((fan_rpm % 1000U) / 100U));
    } else {
        snprintf(rbuf, sizeof(rbuf), "%uk", (unsigned)((fan_rpm + 500U) / 1000U));
    }
    OLED_FB_DrawText8Right(spd_right, 0U, rbuf);
    OLED_FB_DrawText8Right(spd_right, 1U, (avail >= 18U) ? "RPM" : "R");
}

static void UI_DrawPair16(uint8_t page, const char *left, const char *right)
{
    OLED_FB_DrawText16(0U, page, left);
    OLED_FB_DrawText16Right(128U, page, right);
}

static void UI_DrawLoadLine(uint8_t page, const char *label_4u, float cur_a, float pwr_w)
{
    char lbuf[16], cbuf[16], pbuf[16];
    snprintf(lbuf, sizeof(lbuf), "%s:", label_4u);
    Fmt_Fixed(cbuf, sizeof(cbuf), cur_a, 2U, "A");
    Fmt_Fixed(pbuf, sizeof(pbuf), pwr_w, 1U, "W");
    OLED_FB_DrawText16(0U, page, lbuf);
    OLED_FB_DrawText16((pwr_w >= 100.0f) ? 40U : 44U, page, cbuf);
    OLED_FB_DrawText16Right(128U, page, pbuf);
}

// ====================================================================
// 全局状态与二级菜单导航
// 0: CC, 1: CP, 2: CR, 3: DYN, 4: BATT, 5: DCIR, 6: SYS(系统设置)
// ====================================================================
static uint8_t g_work_mode = 0U;
static uint8_t g_ui_level = 0U;          // 0: 一级主菜单, 1: 二级功能页
static uint8_t g_menu_focus = 0U;        // 主菜单当前光标 0..6
static uint8_t g_menu_top = 0U;          // 主菜单可见顶行 0..4
static uint8_t g_shutdown_dlg = 0U;      // 1: 关机确认对话框弹出中
static uint8_t g_shutdown_choice = 1U;   // 0: [关机], 1: [取消](默认防误触)
static uint8_t g_req_manual_shutdown = 0U;

static const char * const s_menu_titles[UI_MENU_COUNT] = {
    "1.恒流负载",
    "2.恒功率",
    "3.恒电阻",
    "4.动态脉冲",
    "5.电池测容",
    "6.内阻测试",
    "7.系统设置"
};

static const char * const s_menu_tags[UI_MENU_COUNT] = {
    "CC", "CP", "CR", "DYN", "BAT", "IR", "SET"
};

static SysParams_t g_sys_params;
static BatCurveRecord_t g_curve_rec;
static uint8_t g_params_dirty = 0;
static uint32_t g_last_param_change_time = 0;

static void Mark_Params_Dirty(void)
{
    g_params_dirty = 1;
    g_last_param_change_time = g_system_tick;
}

static void Apply_Runtime_Settings(void)
{
    Buzzer_SetMode(g_sys_params.buzzer_mode);
    ADS1115_SetCalibration(g_sys_params.v_cal, g_sys_params.i_cal);
    PWM_SetCalibration(g_sys_params.pwm_cal);
    if (g_sys_params.cp_set_p > g_sys_params.opp_limit_w) {
        g_sys_params.cp_set_p = g_sys_params.opp_limit_w;
    }
}

// 公共运行与故障状态
static uint8_t g_load_enable = 0;
static uint8_t g_error_state = ERR_NONE;
static float   g_fault_snapshot = 0.0f;

// BATT 与锂电池曲线采集状态
static uint8_t  g_bat_state = 0;      // 0: SET设置, 1: RUN放电采集中, 2: END完成/曲线查看
static uint8_t  g_bat_focus = 0;      // 0: I-SET, 1: V-CUT, 2: START, 3: CURVE(查看历史曲线/查表)
static uint8_t  g_bat_editing = 0;
static uint8_t  g_bat_run_page = 0;   // RUN期间旋钮翻页: 0=实时仪表, 1=实时放电曲线图
static uint8_t  g_bat_end_page = 0;   // END/CURVE期间旋钮翻页: 0=容量汇总, 1=完整曲线图, 2=SoC表(100~50%), 3=SoC表(40~0%)
static uint32_t g_bat_last_int_tick = 0;
static uint32_t g_bat_start_tick = 0;
static uint32_t g_bat_last_sec_tick = 0;
static uint16_t g_bat_sub_sec_cnt = 0;

// DCIR 内阻测量状态
static uint8_t  g_dcir_state = 0;     // 0: Idle, 1: 预载稳定, 2: 大电流脉冲, 3: 完成
static uint32_t g_dcir_timer = 0;
static float    g_dcir_i_low = 0.50f, g_dcir_i_high = 2.00f;
static float    g_dcir_v1 = 0.0f, g_dcir_i1 = 0.0f;
static float    g_dcir_v2 = 0.0f, g_dcir_i2 = 0.0f;
static float    g_dcir_res_mohm = 0.0f;

// DYN 动态脉冲模式状态
static uint8_t  g_dyn_state = 0;      // 0: 设置, 1: 运行(由 SysTick 1ms 精准驱动)
static uint8_t  g_dyn_focus = 0;      // 0: I1, 1: I2, 2: Freq, 3: START
static uint8_t  g_dyn_editing = 0;

// 风扇迟滞与延时控制状态
static uint8_t  g_fan_active = 0;
static uint32_t g_last_load_active_tick = 0;
static uint8_t  g_ever_loaded = 0;

// 系统设置页状态
static uint8_t  g_set_focus = 0;
static uint8_t  g_set_top = 0;
static uint8_t  g_set_editing = 0;
static uint8_t  g_set_reset_confirm = 0;

static void UI_DrawSettingLine(uint8_t page, uint8_t idx)
{
    char lbuf[28], vbuf[20];
    char mark = ' ';
    if (idx == g_set_focus) {
        mark = g_set_editing ? '*' : '>';
    }
    switch (idx) {
        case 0:
            snprintf(lbuf, sizeof(lbuf), "%c蜂鸣模式:", mark);
            snprintf(vbuf, sizeof(vbuf), "%s",
                     (g_sys_params.buzzer_mode == BUZZER_MODE_ON) ? "全开" :
                     (g_sys_params.buzzer_mode == BUZZER_MODE_ALARM_ONLY) ? "报警" : "静音");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 1:
            snprintf(lbuf, sizeof(lbuf), "%c起转温度:", mark);
            snprintf(vbuf, sizeof(vbuf), "%u℃", (unsigned)g_sys_params.fan_on_temp);
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 2:
            snprintf(lbuf, sizeof(lbuf), "%c延后散热:", mark);
            snprintf(vbuf, sizeof(vbuf), "%u秒", (unsigned)g_sys_params.fan_post_cool_s);
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 3:
            snprintf(lbuf, sizeof(lbuf), "%c过温保护:", mark);
            snprintf(vbuf, sizeof(vbuf), "%u℃", (unsigned)g_sys_params.otp_temp);
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 4:
            snprintf(lbuf, sizeof(lbuf), "%c过功保护:", mark);
            Fmt_Fixed(vbuf, sizeof(vbuf), g_sys_params.opp_limit_w, 1U, "W");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 5:
            snprintf(lbuf, sizeof(lbuf), "%c过压保护:", mark);
            Fmt_Fixed(vbuf, sizeof(vbuf), g_sys_params.ovp_limit_v, 1U, "V");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 6:
            snprintf(lbuf, sizeof(lbuf), "%c过流保护:", mark);
            Fmt_Fixed(vbuf, sizeof(vbuf), g_sys_params.ocp_limit_a, 2U, "A");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 7:
            snprintf(lbuf, sizeof(lbuf), "%c电压校准:", mark);
            Fmt_Fixed(vbuf, sizeof(vbuf), g_sys_params.v_cal, 3U, "");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 8:
            snprintf(lbuf, sizeof(lbuf), "%c电流校准:", mark);
            Fmt_Fixed(vbuf, sizeof(vbuf), g_sys_params.i_cal, 3U, "");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 9:
            snprintf(lbuf, sizeof(lbuf), "%c输出校准:", mark);
            Fmt_Fixed(vbuf, sizeof(vbuf), g_sys_params.pwm_cal, 3U, "");
            UI_DrawPair16(page, lbuf, vbuf);
            break;
        case 10:
            snprintf(lbuf, sizeof(lbuf), "%c动画:", mark);
            UI_DrawPair16(page, lbuf, BootAnim_GetName(g_sys_params.boot_anim_id));
            break;
        case 11:
            if (g_set_reset_confirm) {
                snprintf(lbuf, sizeof(lbuf), "%c确定恢复?再按!", mark);
            } else {
                snprintf(lbuf, sizeof(lbuf), "%c[恢复出厂设置]", mark);
            }
            OLED_FB_DrawText16(0U, page, lbuf);
            break;
        default:
            break;
    }
}

// ====================================================================
// 锂电池放电曲线记录与 0%~100% SoC 电压查表算法
// ====================================================================
static void BatCurve_ComputeSOCTable(BatCurveRecord_t *rec)
{
    if (rec->count == 0) {
        memset(rec->soc_mv, 0, sizeof(rec->soc_mv));
        return;
    }
    if (rec->count == 1) {
        for (uint8_t i = 0; i <= 10; i++) {
            rec->soc_mv[i] = rec->pts_mv[0];
        }
        return;
    }

    // 恒流放电下，采样索引与放出电量严格线性对应：
    // index = 0 对应 100% 满电，index = count - 1 对应 0% 截止
    for (uint8_t p = 0; p <= 10; p++) {
        // p=0 -> 0% SoC (末尾点), p=10 -> 100% SoC (起始点)
        uint32_t num = (uint32_t)(10U - p) * (uint32_t)(rec->count - 1U) * 256UL;
        uint32_t pos_fp = num / 10UL;
        uint16_t idx = (uint16_t)(pos_fp >> 8);
        uint8_t  frac = (uint8_t)(pos_fp & 0xFFU);

        uint32_t v_mv;
        if (idx >= rec->count - 1U) {
            v_mv = rec->pts_mv[rec->count - 1U];
        } else {
            v_mv = ((uint32_t)rec->pts_mv[idx] * (256UL - frac) +
                    (uint32_t)rec->pts_mv[idx + 1U] * frac) >> 8;
        }
        rec->soc_mv[p] = (uint16_t)v_mv;
    }

    // 单调性修正：确保 soc_mv[0] <= soc_mv[1] <= ... <= soc_mv[10]
    // 消除刚加载瞬间的极化回弹干扰，保证其他项目二分/线性查表永不跳变
    for (uint8_t p = 1; p <= 10; p++) {
        if (rec->soc_mv[p] < rec->soc_mv[p - 1]) {
            rec->soc_mv[p] = rec->soc_mv[p - 1];
        }
    }
}

static void BatCurve_AppendSample(BatCurveRecord_t *rec, uint16_t v_mv)
{
    // 若满 120 点，执行 2:1 自适应抽稀压缩，保留首点(100%)并将采样周期翻倍
    if (rec->count >= BAT_CURVE_MAX_PTS) {
        uint16_t new_cnt = BAT_CURVE_MAX_PTS / 2U;
        for (uint16_t i = 1; i < new_cnt; i++) {
            uint32_t avg = ((uint32_t)rec->pts_mv[2U * i] + (uint32_t)rec->pts_mv[2U * i + 1U]) / 2UL;
            rec->pts_mv[i] = (uint16_t)avg;
        }
        rec->count = new_cnt;
        if (rec->sample_interval_s < 16384U) {
            rec->sample_interval_s = (uint16_t)(rec->sample_interval_s * 2U);
        }
    }

    if (rec->count == 0) {
        rec->v_max_mv = v_mv;
        rec->v_min_mv = v_mv;
    } else {
        if (v_mv > rec->v_max_mv) rec->v_max_mv = v_mv;
        if (v_mv < rec->v_min_mv) rec->v_min_mv = v_mv;
    }

    rec->pts_mv[rec->count++] = v_mv;
}

// 通过 UART2 导出完整放电曲线数据及可直接复制到其他工程的 C 语言电量查表函数
static void UART_DumpBatteryCurve(const BatCurveRecord_t *rec)
{
    char line[128];
    char b_wh[16], b_i[16], b_v[16];

    if (rec->count == 0) {
        UART_SendString("# [INFO] No battery curve recorded yet.\r\n");
        return;
    }

    Fmt_Milli(b_wh, sizeof(b_wh), rec->total_mwh, 2U, "");
    Fmt_Milli(b_i,  sizeof(b_i),  rec->discharge_current_ma, 2U, "");
    Fmt_Milli(b_v,  sizeof(b_v),  rec->cutoff_voltage_mv, 2U, "");

    UART_SendString("\r\n# ==================== LI-ION BATTERY CURVE REPORT ====================\r\n");
    snprintf(line, sizeof(line),
             "# Capacity: %lu mAh | Energy: %s Wh | I_Set: %s A | V_Cut: %s V | Pts: %u (step %us)\r\n",
             (unsigned long)rec->total_mah, b_wh, b_i, b_v,
             rec->count, rec->sample_interval_s);
    UART_SendString(line);

    UART_SendString("$CURVE_BEGIN\r\n");
    snprintf(line, sizeof(line), "$META,%lu,%lu,%u,%u,%u,%u\r\n",
             (unsigned long)rec->total_mah,
             (unsigned long)rec->total_mwh,
             rec->discharge_current_ma,
             rec->cutoff_voltage_mv,
             rec->count,
             rec->sample_interval_s);
    UART_SendString(line);

    for (uint16_t i = 0; i < rec->count; i++) {
        uint32_t t_sec = (uint32_t)i * (uint32_t)rec->sample_interval_s;
        uint32_t mah_pt = (rec->count > 1U)
            ? ((uint32_t)rec->total_mah * (uint32_t)i) / (uint32_t)(rec->count - 1U)
            : 0UL;
        uint8_t soc_pct = (rec->count > 1U)
            ? (uint8_t)(100UL - ((uint32_t)i * 100UL) / (uint32_t)(rec->count - 1U))
            : 100U;
        snprintf(line, sizeof(line), "$PT,%u,%lu,%lu,%u,%u\r\n",
                 i, (unsigned long)t_sec, (unsigned long)mah_pt, soc_pct, rec->pts_mv[i]);
        UART_SendString(line);
    }
    UART_SendString("$CURVE_END\r\n\r\n");

    // 输出可直接粘贴至其他单片机项目的 C 语言电量百分比查表与线性插值代码
    UART_SendString("/* --- Copy C Lookup Table Below Into Your Target Project --- */\r\n");
    snprintf(line, sizeof(line),
             "// Measured: %lu mAh @ %sA, Cutoff %sV (0%%..100%%, 10%% step, unit: mV)\r\n",
             (unsigned long)rec->total_mah, b_i, b_v);
    UART_SendString(line);

    UART_SendString("static const uint16_t g_bat_soc_mv[11] = {\r\n    ");
    for (uint8_t p = 0; p <= 10; p++) {
        snprintf(line, sizeof(line), "%u%s", rec->soc_mv[p], (p < 10) ? ", " : "");
        UART_SendString(line);
    }
    UART_SendString("\r\n};\r\n");
    UART_SendString(
        "uint8_t Battery_CalcPercent(uint16_t bat_mv) {\r\n"
        "    if (bat_mv <= g_bat_soc_mv[0]) return 0;\r\n"
        "    if (bat_mv >= g_bat_soc_mv[10]) return 100;\r\n"
        "    for (uint8_t i = 0; i < 10; i++) {\r\n"
        "        uint16_t v0 = g_bat_soc_mv[i], v1 = g_bat_soc_mv[i + 1];\r\n"
        "        if (bat_mv <= v1) {\r\n"
        "            return (v1 == v0) ? (i * 10) : (uint8_t)(i * 10 + ((uint32_t)(bat_mv - v0) * 10U) / (v1 - v0));\r\n"
        "        }\r\n"
        "    }\r\n"
        "    return 100;\r\n"
        "}\r\n"
        "# =====================================================================\r\n\r\n");
}

static void Finalize_Battery_Discharge(float final_v)
{
    uint16_t final_mv = (uint16_t)(final_v * 1000.0f + 0.5f);
    BatCurve_AppendSample(&g_curve_rec, final_mv);

    g_curve_rec.total_mah = (uint32_t)((g_sys_params.bat_accum_uAs + 1800000ULL) / 3600000ULL);
    g_curve_rec.total_mwh = (uint32_t)((g_sys_params.bat_accum_uWs + 1800000ULL) / 3600000ULL);
    BatCurve_ComputeSOCTable(&g_curve_rec);
    Curve_Save(&g_curve_rec);
    Mark_Params_Dirty();

    UART_DumpBatteryCurve(&g_curve_rec);
}

static void Stop_All_Loads(void)
{
    Board_DynConfig(0, 0, 0, 500);
    PWM_SetCurrent(0.0f);
    g_load_enable = 0;
    g_dyn_state = 0;
    g_dcir_state = 0;
    if (g_bat_state == 1) {
        g_bat_state = 0;
    }
}

static uint8_t Is_Load_Task_Running(void)
{
    if (g_error_state != ERR_NONE || g_ui_level == 0U) return 0U;
    if ((g_work_mode <= 2U && g_load_enable) ||
        (g_work_mode == 3U && g_dyn_state == 1U) ||
        (g_work_mode == 4U && g_bat_state == 1U) ||
        (g_work_mode == 5U && (g_dcir_state == 1U || g_dcir_state == 2U))) {
        return 1U;
    }
    return 0U;
}

static void UI_WakeBrightness(uint32_t *last_activity_tick, uint8_t *disp_dimmed)
{
    *last_activity_tick = g_system_tick;
    if (*disp_dimmed) {
        OLED_SetContrast(OLED_CONTRAST_BRIGHT);
        *disp_dimmed = 0U;
    }
}

static void UI_RunBootSequence(void)
{
    OLED_SetPower(1U);
    OLED_SetContrast(OLED_CONTRAST_BRIGHT);
    OLED_FB_ForceRefresh();
    Buzzer_PlayBootMusic();
    BootAnim_Play(g_sys_params.boot_anim_id);
}

static void Enter_And_Run_DeepStandby(float current_v)
{
    if (g_params_dirty) {
        Params_Save(&g_sys_params);
        g_params_dirty = 0U;
    }

    UART_SendString("# Deep standby: OLED OFF, entering low power STOP...\r\n");

    Stop_All_Loads();
    Fan_SetDuty(0U);
    OLED_SetPower(0U);
    PWM_PowerDown();
    Buzzer_PowerDown();
    MCU_Temp_DeInit();
    UART_PowerDown();

    float sleep_base_v = current_v;
    uint8_t xt30_removed = (current_v < XT30_PLUG_OFF_V) ? 1U : 0U;

    Board_StandbyEnter();
    while (1) {
        if (Board_StandbySleepStep() != 0U) {
            break; // 旋钮旋转或按键即时唤醒
        }

        uint8_t ok = 0U;
        float v_now = ADS1115_ReadVoltageStandbyOnce(&ok);
        if (Board_StandbyHasEncoderWake()) {
            break;
        }
        if (ok) {
            if (v_now < XT30_PLUG_OFF_V) {
                xt30_removed = 1U;
                sleep_base_v = v_now;
            } else if ((xt30_removed && v_now >= XT30_PLUG_ON_V) ||
                       (v_now >= XT30_PLUG_ON_V && v_now >= sleep_base_v + 1.00f)) {
                break; // XT30 检测到新设备插入或供电开启，立即开机
            }
        }
        Board_StandbyResumeSleep();
    }
    Board_StandbyExit();

    PWM_Init();
    PWM_SetCurrent(0.0f);
    Fan_PWM_Init();
    Fan_SetDuty(0U);
    Buzzer_Init();
    UART_Init(115200);
    MCU_Temp_Init();
    Apply_Runtime_Settings();
    ADS1115_ClearError();

    Encoder_ResetSync();
    g_ui_level = 0U;
    g_shutdown_dlg = 0U;
    UI_RunBootSequence();
    UART_SendString("# System powered on from standby.\r\n");
}

static void Perform_Manual_Shutdown(float current_v)
{
    Stop_All_Loads();
    Fan_SetDuty(0U);
    OLED_FB_Clear();
    OLED_FB_DrawRect(8, 12, 112, 40, OLED_COLOR_WHITE);
    OLED_FB_DrawText16Center(2U, "正在关机待机");
    OLED_FB_DrawText16Center(4U, "旋钮/插电开机");
    OLED_FB_Flush();

    Buzzer_PlayShutdownMusic();
    uint32_t t0 = g_system_tick;
    if (Buzzer_IsBusy()) {
        while (Buzzer_IsBusy() && (uint32_t)(g_system_tick - t0) < 1800UL) {
            // 等待关机钢琴尾音播放完毕
        }
    } else {
        delay_ms(400);
    }

    Enter_And_Run_DeepStandby(current_v);
}

static void UI_DrawBatSocRow(uint8_t page, uint8_t pct_hi, uint16_t mv_hi, uint8_t pct_lo, uint16_t mv_lo)
{
    char lbuf[18], rbuf[18], vh[10], vl[10];
    Fmt_Milli(vh, sizeof(vh), mv_hi, 2U, "V");
    Fmt_Milli(vl, sizeof(vl), mv_lo, 2U, "V");
    snprintf(lbuf, sizeof(lbuf), "%3u%% %s", (unsigned)pct_hi, vh);
    snprintf(rbuf, sizeof(rbuf), "%2u%% %s", (unsigned)pct_lo, vl);
    OLED_FB_DrawText8(0U, page, lbuf);
    OLED_FB_DrawText8Right(128U, page, rbuf);
}

static void UI_DrawShutdownDialog(void)
{
    // 叠加关机确认模态弹窗（外框 x=8..119, y=4..59）
    OLED_FB_FillRect(8, 4, 112, 56, OLED_COLOR_BLACK);
    OLED_FB_DrawRect(8, 4, 112, 56, OLED_COLOR_WHITE);
    OLED_FB_DrawRect(10, 6, 108, 52, OLED_COLOR_WHITE);
    OLED_FB_DrawText16Center(1U, "确认关机待机?");
    OLED_FB_DrawLine(16, 26, 111, 26, OLED_COLOR_WHITE);

    OLED_FB_DrawText16(14U, 4U, "[关机]");
    OLED_FB_DrawText16(66U, 4U, "[取消]");
    if (g_shutdown_choice == 0U) {
        OLED_FB_InvertRect(14U, 32U, 48U, 16U);
    } else {
        OLED_FB_InvertRect(66U, 32U, 48U, 16U);
    }
}

static void Render_OLED_UI(float meas_v, float meas_i, float meas_p,
                           float disp_temp, uint16_t fan_rpm, NTC_Status_t ntc_status)
{
    char lbuf[36], rbuf[36], tbuf[16];
    int temp_int = (int)(disp_temp + ((disp_temp >= 0.0f) ? 0.5f : -0.5f));
    if (temp_int < -99) temp_int = -99;
    if (temp_int > 999) temp_int = 999;

    OLED_FB_Clear();

    if (g_error_state != ERR_NONE) {
        OLED_FB_DrawText16(0U, 0U, "! 安全保护触发 !");
        OLED_FB_InvertRect(0U, 0U, 128U, 15U);
        if (g_error_state == ERR_OVP) {
            Fmt_Fixed(tbuf, sizeof(tbuf), g_fault_snapshot, 1U, "");
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.ovp_limit_v, 1U, "V");
            snprintf(lbuf, sizeof(lbuf), "过压:%s>%s", tbuf, rbuf);
        } else if (g_error_state == ERR_OCP) {
            Fmt_Fixed(tbuf, sizeof(tbuf), g_fault_snapshot, 2U, "");
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.ocp_limit_a, 2U, "A");
            snprintf(lbuf, sizeof(lbuf), "过流:%s>%s", tbuf, rbuf);
        } else if (g_error_state == ERR_OPP) {
            Fmt_Fixed(tbuf, sizeof(tbuf), g_fault_snapshot, 1U, "");
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.opp_limit_w, 1U, "W");
            snprintf(lbuf, sizeof(lbuf), "过功:%s>%s", tbuf, rbuf);
        } else if (g_error_state == ERR_OTP) {
            Fmt_Fixed(tbuf, sizeof(tbuf), g_fault_snapshot, 1U, "");
            snprintf(lbuf, sizeof(lbuf), "过温:%s>%u℃", tbuf, (unsigned)g_sys_params.otp_temp);
        } else {
            snprintf(lbuf, sizeof(lbuf), "采样芯片通信故障");
        }
        OLED_FB_DrawText16(0U, 2U, lbuf);
        OLED_FB_DrawText16(0U, 4U, "输出已强制切断!");
        OLED_FB_DrawText16(0U, 6U, "短按旋钮解除锁定");
    } else if (g_ui_level == 0U) {
        // -- 第一层：主功能选择菜单 (顶部显示输入电压与温度，下部3行滚动菜单+右侧滚动条) --
        OLED_FB_DrawText16(0U, 0U, "主菜单");
        uint8_t temp_w = UI_FormatTemp(tbuf, sizeof(tbuf), temp_int, ntc_status);
        OLED_FB_DrawText16Right(128U, 0U, tbuf);
        Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 1U, "V");
        OLED_FB_DrawText16Right((uint8_t)(128U - temp_w - 4U), 0U, rbuf);

        for (uint8_t row = 0U; row < 3U; row++) {
            uint8_t idx = (uint8_t)(g_menu_top + row);
            if (idx < UI_MENU_COUNT) {
                uint8_t page = (uint8_t)(2U + row * 2U);
                OLED_FB_DrawText16(2U, page, s_menu_titles[idx]);
                OLED_FB_DrawText16Right(121U, page, s_menu_tags[idx]);
                if (idx == g_menu_focus) {
                    OLED_FB_InvertRect(0U, (uint8_t)(page * 8U), 122U, 15U);
                }
            }
        }
        // 右侧细滚动条 (x=125 导轨 + 滑块)
        OLED_FB_DrawLine(125, 17, 125, 62, OLED_COLOR_WHITE);
        int16_t thumb_h = 14;
        int16_t thumb_y = (int16_t)(17 + ((int16_t)g_menu_focus * (45 - thumb_h)) / (UI_MENU_COUNT - 1U));
        OLED_FB_FillRect(124, thumb_y, 3, thumb_h, OLED_COLOR_WHITE);

        if (g_shutdown_dlg) {
            UI_DrawShutdownDialog();
        }
    } else if (g_work_mode == 0U) {
        // -- CC 恒流模式 --
        UI_DrawHeader("恒流", g_load_enable ? "开启" : "关闭", g_load_enable, fan_rpm, temp_int, ntc_status);
        Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.set_current, 2U, "A");
        UI_DrawPair16(2U, "设定电流:", rbuf);
        Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 2U, "V");
        UI_DrawPair16(4U, "实测电压:", rbuf);
        UI_DrawLoadLine(6U, "实测", meas_i, meas_p);
    } else if (g_work_mode == 1U) {
        // -- CP 恒功率模式 --
        UI_DrawHeader("恒功率", g_load_enable ? "开" : "关", g_load_enable, fan_rpm, temp_int, ntc_status);
        Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.cp_set_p, 1U, "W");
        UI_DrawPair16(2U, "设定功率:", rbuf);
        Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 2U, "V");
        UI_DrawPair16(4U, "实测电压:", rbuf);
        UI_DrawLoadLine(6U, "实测", meas_i, meas_p);
    } else if (g_work_mode == 2U) {
        // -- CR 恒电阻模式 --
        UI_DrawHeader("恒电阻", g_load_enable ? "开" : "关", g_load_enable, fan_rpm, temp_int, ntc_status);
        Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.cr_set_r, 1U, "欧");
        UI_DrawPair16(2U, "设定电阻:", rbuf);
        Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 2U, "V");
        UI_DrawPair16(4U, "实测电压:", rbuf);
        UI_DrawLoadLine(6U, "实测", meas_i, meas_p);
    } else if (g_work_mode == 3U) {
        // -- DYN 动态脉冲模式 --
        if (g_dyn_state == 0U) {
            UI_DrawHeader("脉冲", "设置", 0U, fan_rpm, temp_int, ntc_status);

            char c0 = (g_dyn_focus == 0U) ? (g_dyn_editing ? '*' : '>') : ' ';
            snprintf(lbuf, sizeof(lbuf), "%c电流一:", c0);
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.dyn_i1, 1U, "A");
            UI_DrawPair16(2U, lbuf, rbuf);

            char c1 = (g_dyn_focus == 1U) ? (g_dyn_editing ? '*' : '>') : ' ';
            snprintf(lbuf, sizeof(lbuf), "%c电流二:", c1);
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.dyn_i2, 1U, "A");
            UI_DrawPair16(4U, lbuf, rbuf);

            if (g_dyn_focus == 3U) {
                OLED_FB_DrawText16(0U, 6U, "> [开始脉冲测试]");
            } else {
                char c2 = (g_dyn_focus == 2U) ? (g_dyn_editing ? '*' : '>') : ' ';
                snprintf(lbuf, sizeof(lbuf), "%c频率:%luHz", c2, (unsigned long)g_sys_params.dyn_freq);
                UI_DrawPair16(6U, lbuf, "开始");
            }
        } else {
            UI_DrawHeader("脉冲", "运行", 1U, fan_rpm, temp_int, ntc_status);
            Fmt_Fixed(tbuf, sizeof(tbuf), g_sys_params.dyn_i1, 1U, "A");
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.dyn_i2, 1U, "A");
            snprintf(lbuf, sizeof(lbuf), "%s~%s", tbuf, rbuf);
            snprintf(rbuf, sizeof(rbuf), "%luHz", (unsigned long)g_sys_params.dyn_freq);
            UI_DrawPair16(2U, lbuf, rbuf);
            Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 2U, "V");
            UI_DrawPair16(4U, "实测电压:", rbuf);
            UI_DrawLoadLine(6U, "均值", meas_i, meas_p);
        }
    } else if (g_work_mode == 4U) {
        // -- BATT 电池测容 & 锂电曲线 --
        if (g_bat_state == 0U) {
            UI_DrawHeader("电池", "设置", 0U, fan_rpm, temp_int, ntc_status);

            char ci = (g_bat_focus == 0U) ? (g_bat_editing ? '*' : '>') : ' ';
            snprintf(lbuf, sizeof(lbuf), "%c放电电流:", ci);
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.bat_set_i, 2U, "A");
            UI_DrawPair16(2U, lbuf, rbuf);

            char cv = (g_bat_focus == 1U) ? (g_bat_editing ? '*' : '>') : ' ';
            snprintf(lbuf, sizeof(lbuf), "%c截止电压:", cv);
            Fmt_Fixed(rbuf, sizeof(rbuf), g_sys_params.bat_cut_v, 2U, "V");
            UI_DrawPair16(4U, lbuf, rbuf);

            if (g_bat_focus == 2U) {
                OLED_FB_DrawText16(0U, 6U, ">[开始]  [曲线]");
            } else if (g_bat_focus == 3U) {
                OLED_FB_DrawText16(0U, 6U, " [开始] >[曲线]");
            } else {
                OLED_FB_DrawText16(0U, 6U, " [开始]  [曲线]");
            }
        } else if (g_bat_state == 1U) {
            uint32_t mah = (uint32_t)(g_sys_params.bat_accum_uAs / 3600000ULL);
            uint32_t mwh = (uint32_t)(g_sys_params.bat_accum_uWs / 3600000ULL);

            if (g_bat_run_page == 0U) {
                UI_DrawHeader("电池", "测容", 1U, fan_rpm, temp_int, ntc_status);
                Fmt_Fixed(tbuf, sizeof(tbuf), meas_v, 2U, "V");
                snprintf(lbuf, sizeof(lbuf), "压%s", tbuf);
                Fmt_Fixed(tbuf, sizeof(tbuf), meas_i, 2U, "A");
                snprintf(rbuf, sizeof(rbuf), "流%s", tbuf);
                UI_DrawPair16(2U, lbuf, rbuf);

                Fmt_Fixed(tbuf, sizeof(tbuf), meas_p, 1U, "W");
                snprintf(lbuf, sizeof(lbuf), "功%s", tbuf);
                Fmt_Fixed(tbuf, sizeof(tbuf), g_sys_params.bat_cut_v, 2U, "V");
                snprintf(rbuf, sizeof(rbuf), "止%s", tbuf);
                UI_DrawPair16(4U, lbuf, rbuf);

                snprintf(lbuf, sizeof(lbuf), "%lumAh", (unsigned long)mah);
                Fmt_Milli(rbuf, sizeof(rbuf), mwh, (mwh >= 100000UL) ? 1U : 2U, "Wh");
                UI_DrawPair16(6U, lbuf, rbuf);
            } else {
                uint16_t vmin = g_curve_rec.cutoff_voltage_mv;
                uint16_t vmax = (g_curve_rec.v_max_mv > vmin + 100U) ? g_curve_rec.v_max_mv : (uint16_t)(vmin + 1000U);
                Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 2U, "V");
                UI_DrawPair16(0U, "实时曲线", rbuf);
                OLED_FB_DrawCurveGraph(2U, 5U, g_curve_rec.pts_mv, g_curve_rec.count, vmin, vmax);

                snprintf(lbuf, sizeof(lbuf), "%lumAh", (unsigned long)mah);
                Fmt_Milli(tbuf, sizeof(tbuf), vmax, 2U, "");
                Fmt_Milli(rbuf, sizeof(rbuf), vmin, 2U, "V");
                char vrng[20];
                snprintf(vrng, sizeof(vrng), "%s~%s", tbuf, rbuf);
                OLED_FB_DrawText8(0U, 7U, lbuf);
                OLED_FB_DrawText8Right(128U, 7U, vrng);
            }
        } else {
            if (g_curve_rec.count < 2U) {
                OLED_FB_DrawText16(0U, 0U, "电池放电曲线记录");
                OLED_FB_DrawText16(0U, 2U, "暂无已保存曲线!");
                OLED_FB_DrawText16(0U, 4U, "请先执行电池测容");
                OLED_FB_DrawText16(0U, 6U, "短按旋钮返回设置");
            } else if (g_bat_end_page == 0U) {
                UI_DrawPair16(0U, "测容完成", "1/4页");
                snprintf(rbuf, sizeof(rbuf), "%lumAh", (unsigned long)g_curve_rec.total_mah);
                UI_DrawPair16(2U, "总容量:", rbuf);
                Fmt_Milli(rbuf, sizeof(rbuf), g_curve_rec.total_mwh,
                          (g_curve_rec.total_mwh >= 1000000UL) ? 1U : 2U, "Wh");
                UI_DrawPair16(4U, "总能量:", rbuf);
                UI_DrawPair16(6U, "旋:切页", "按:返回");
            } else if (g_bat_end_page == 1U) {
                Fmt_Milli(tbuf, sizeof(tbuf), g_curve_rec.soc_mv[10], 2U, "");
                Fmt_Milli(lbuf, sizeof(lbuf), g_curve_rec.soc_mv[0], 2U, "V");
                snprintf(rbuf, sizeof(rbuf), "%s~%s", tbuf, lbuf);
                UI_DrawPair16(0U, "曲线", rbuf);
                OLED_FB_DrawCurveGraph(2U, 5U, g_curve_rec.pts_mv, g_curve_rec.count,
                                       g_curve_rec.v_min_mv, g_curve_rec.v_max_mv);
                OLED_FB_DrawText8(0U, 7U, "100%");
                snprintf(lbuf, sizeof(lbuf), "%lumAh", (unsigned long)g_curve_rec.total_mah);
                OLED_FB_DrawText8Center(7U, lbuf);
                OLED_FB_DrawText8Right(128U, 7U, "0%");
            } else if (g_bat_end_page == 2U) {
                UI_DrawPair16(0U, "电量电压表", "3/4页");
                UI_DrawBatSocRow(2U, 100U, g_curve_rec.soc_mv[10], 90U, g_curve_rec.soc_mv[9]);
                UI_DrawBatSocRow(4U,  80U, g_curve_rec.soc_mv[8],  70U, g_curve_rec.soc_mv[7]);
                UI_DrawBatSocRow(6U,  60U, g_curve_rec.soc_mv[6],  50U, g_curve_rec.soc_mv[5]);
            } else {
                UI_DrawPair16(0U, "电量电压表", "4/4页");
                UI_DrawBatSocRow(2U, 40U, g_curve_rec.soc_mv[4], 30U, g_curve_rec.soc_mv[3]);
                UI_DrawBatSocRow(4U, 20U, g_curve_rec.soc_mv[2], 10U, g_curve_rec.soc_mv[1]);
                Fmt_Milli(tbuf, sizeof(tbuf), g_curve_rec.soc_mv[0], 2U, "V");
                snprintf(lbuf, sizeof(lbuf), "0%%:%s", tbuf);
                OLED_FB_DrawText16(0U, 6U, lbuf);
                OLED_FB_DrawText16Right(128U, 6U, "串口发D");
            }
        }
    } else if (g_work_mode == 5U) {
        // -- DCIR 电池直流内阻 --
        if (g_dcir_state == 0U) {
            UI_DrawHeader("内阻", "就绪", 0U, fan_rpm, temp_int, ntc_status);
            OLED_FB_DrawText16(0U, 2U, "短按旋钮开始测量");
            OLED_FB_DrawText16(0U, 4U, "双阶跃脉冲测内阻");
            Fmt_Fixed(rbuf, sizeof(rbuf), meas_v, 2U, "V");
            UI_DrawPair16(6U, "电池电压:", rbuf);
        } else if (g_dcir_state == 1U || g_dcir_state == 2U) {
            UI_DrawHeader("内阻", "测量", 1U, fan_rpm, temp_int, ntc_status);
            OLED_FB_DrawText16(0U, 2U, "正在脉冲采样...");
            Fmt_Fixed(tbuf, sizeof(tbuf), meas_v, 2U, "V");
            snprintf(lbuf, sizeof(lbuf), "压%s", tbuf);
            Fmt_Fixed(tbuf, sizeof(tbuf), meas_i, 2U, "A");
            snprintf(rbuf, sizeof(rbuf), "流%s", tbuf);
            UI_DrawPair16(4U, lbuf, rbuf);
            OLED_FB_DrawText16(0U, 6U, "测试中请勿断开!");
        } else {
            UI_DrawHeader("内阻", "完成", 0U, fan_rpm, temp_int, ntc_status);
            OLED_FB_DrawText16(0U, 2U, "直流内阻测量结果");
            if (g_dcir_res_mohm >= 9990.0f) {
                OLED_FB_DrawText16(0U, 4U, "未接电池或已开路");
            } else {
                Fmt_Fixed(rbuf, sizeof(rbuf), g_dcir_res_mohm,
                          (g_dcir_res_mohm >= 1000.0f) ? 0U : 1U, " 毫欧");
                UI_DrawPair16(4U, "内阻:", rbuf);
            }
            OLED_FB_DrawText16(0U, 6U, "短按旋钮重新测量");
        }
    } else if (g_work_mode == 6U) {
        // -- SYS 系统设置页面（完整"系统设置"标题 + 紧凑页码 + 右侧温度） --
        OLED_FB_DrawText16(0U, 0U, "系统设置");
        uint8_t temp_w = UI_FormatTemp(rbuf, sizeof(rbuf), temp_int, ntc_status);
        OLED_FB_DrawText16Right(128U, 0U, rbuf);
        snprintf(lbuf, sizeof(lbuf), "%u/%u",
                 (unsigned)(g_set_focus + 1U), (unsigned)SET_ITEM_COUNT);
        OLED_FB_DrawText8Right((uint8_t)(128U - temp_w - 3U), 1U, lbuf);

        for (uint8_t row = 0; row < 3U; row++) {
            uint8_t idx = (uint8_t)(g_set_top + row);
            if (idx < SET_ITEM_COUNT) {
                UI_DrawSettingLine((uint8_t)(2U + row * 2U), idx);
            }
        }
    }

    OLED_FB_Flush();
}

int main(void)
{
    uint32_t last_adc_time = 0;
    float meas_v = 0.0f, meas_i = 0.0f, meas_p = 0.0f, disp_temp = 25.0f;
    uint8_t fan_duty = 0;
    uint16_t fan_rpm = 0;
    NTC_Status_t ntc_status = NTC_STATUS_OPEN;

    board_init();
    GPIO_Init_All();

    // 最优先初始化并拉低 PWM 与蜂鸣器，确保上电 200ms OLED 等待期间绝对关断
    PWM_Init();
    PWM_SetCurrent(0.0f);
    Fan_PWM_Init();
    Fan_SetDuty(0);
    Buzzer_Init();
    UART_Init(115200);

    ADS1115_Init();
    MCU_Temp_Init();

    OLED_Init();
    Params_Init(&g_sys_params, &g_curve_rec);
    Apply_Runtime_Settings();
    OLED_Clear();

    meas_v = ADS1115_GetVoltage();
    if (meas_v < 0.0f) meas_v = 0.0f;
    uint8_t xt30_armed = (meas_v < XT30_PLUG_OFF_V) ? 1U : 0U;
    uint8_t disp_dimmed = 0U;

    UI_RunBootSequence();
    g_ui_level = 0U;
    g_menu_focus = 0U;
    g_menu_top = 0U;
    g_shutdown_dlg = 0U;
    uint32_t last_activity_tick = g_system_tick;
    g_ui_dirty = 1;

    UART_SendString("\r\n# CW32F030 Electronic Load Ready. Commands: [D]ump Curve, [S]tatus, [H]elp\r\n");

    while (1)
    {
        // -------------------------------------------------------------
        // 0. 串口非阻塞指令监听 (PA2=TX, PA3=RX, 115200)
        // -------------------------------------------------------------
        uint8_t rx_ch = 0;
        if (UART_TryReadByte(&rx_ch)) {
            if (rx_ch == 'D' || rx_ch == 'd') {
                UART_DumpBatteryCurve(&g_curve_rec);
            } else if (rx_ch == 'S' || rx_ch == 's') {
                char sbuf[96], sv[12], si[12], sp[12], st[12];
                Fmt_Fixed(sv, sizeof(sv), meas_v, 3U, "");
                Fmt_Fixed(si, sizeof(si), meas_i, 3U, "");
                Fmt_Fixed(sp, sizeof(sp), meas_p, 2U, "");
                Fmt_Fixed(st, sizeof(st), disp_temp, 1U, "");
                snprintf(sbuf, sizeof(sbuf),
                         "$STAT,mode=%u,V=%s,I=%s,P=%s,T=%s,ntc=%u,fan=%u%%,rpm=%u\r\n",
                         g_work_mode, sv, si, sp, st, (unsigned)ntc_status, fan_duty, (unsigned)fan_rpm);
                UART_SendString(sbuf);
            } else if (rx_ch == 'H' || rx_ch == 'h' || rx_ch == '?') {
                UART_SendString("# Commands:\r\n#   D - Dump saved Li-ion discharge curve & C SoC lookup table\r\n#   S - Print live status\r\n");
            }
        }

        // -------------------------------------------------------------
        // 1. 长按交互：二级页 -> 返回一级主菜单；一级主菜单 -> 弹出/取消关机对话框
        // -------------------------------------------------------------
        if (Encoder_GetLongButton()) {
            UI_WakeBrightness(&last_activity_tick, &disp_dimmed);
            if (g_error_state != ERR_NONE) {
                Stop_All_Loads();
                g_error_state = ERR_NONE;
                ADS1115_ClearError();
                Buzzer_BeepMode();
            } else if (g_ui_level == 1U) {
                if (g_work_mode == 4U && g_bat_state == 1U && g_curve_rec.count >= 2U) {
                    Finalize_Battery_Discharge(meas_v);
                }
                Stop_All_Loads();
                g_bat_state = 0U;
                g_bat_focus = 0U;
                g_bat_editing = 0U;
                g_bat_run_page = 0U;
                g_bat_end_page = 0U;
                g_dyn_focus = 0U;
                g_dyn_editing = 0U;
                g_set_editing = 0U;
                g_set_reset_confirm = 0U;

                g_ui_level = 0U;
                g_menu_focus = g_work_mode;
                if (g_menu_focus < g_menu_top) g_menu_top = g_menu_focus;
                if (g_menu_focus >= g_menu_top + 3U) g_menu_top = (uint8_t)(g_menu_focus - 2U);
                g_shutdown_dlg = 0U;
                Buzzer_BeepMode();
            } else {
                if (g_shutdown_dlg) {
                    g_shutdown_dlg = 0U;
                    Buzzer_BeepShort();
                } else {
                    g_shutdown_dlg = 1U;
                    g_shutdown_choice = 1U; // 默认落在[取消]防误触，左旋选[关机]
                    Buzzer_BeepMode();
                }
            }
            g_ui_dirty = 1;
        }

        int8_t dir = Encoder_GetDirection();
        uint8_t btn = Encoder_GetButton();
        if (dir != 0 || btn != 0) {
            UI_WakeBrightness(&last_activity_tick, &disp_dimmed);
            g_ui_dirty = 1;
        }

        // -------------------------------------------------------------
        // 2. 全局故障保护锁定拦截
        // -------------------------------------------------------------
        if (g_error_state != ERR_NONE) {
            if (btn) {
                g_error_state = ERR_NONE;
                ADS1115_ClearError();
                Buzzer_BeepShort();
            }
            dir = 0;
            btn = 0;
        }

        // -------------------------------------------------------------
        // 3. 关机对话框 / 一级主菜单 / 二级功能页 交互逻辑
        // -------------------------------------------------------------
        if (g_error_state == ERR_NONE) {
            if (g_ui_level == 0U && g_shutdown_dlg) {
                if (dir != 0) {
                    g_shutdown_choice = (uint8_t)(!g_shutdown_choice);
                    Buzzer_BeepShort();
                }
                if (btn) {
                    g_shutdown_dlg = 0U;
                    if (g_shutdown_choice == 0U) {
                        g_req_manual_shutdown = 1U;
                    } else {
                        Buzzer_BeepShort();
                    }
                }
                dir = 0;
                btn = 0;
            } else if (g_ui_level == 0U) {
                if (dir > 0) {
                    g_menu_focus = (uint8_t)((g_menu_focus + 1U) % UI_MENU_COUNT);
                } else if (dir < 0) {
                    g_menu_focus = (g_menu_focus == 0U) ? (UI_MENU_COUNT - 1U) : (uint8_t)(g_menu_focus - 1U);
                }
                if (g_menu_focus < g_menu_top) g_menu_top = g_menu_focus;
                if (g_menu_focus >= g_menu_top + 3U) g_menu_top = (uint8_t)(g_menu_focus - 2U);

                if (btn) {
                    Stop_All_Loads();
                    g_work_mode = g_menu_focus;
                    g_ui_level = 1U;
                    g_bat_state = 0U;
                    g_bat_focus = 0U;
                    g_bat_editing = 0U;
                    g_bat_run_page = 0U;
                    g_bat_end_page = 0U;
                    g_dyn_focus = 0U;
                    g_dyn_editing = 0U;
                    g_set_focus = 0U;
                    g_set_top = 0U;
                    g_set_editing = 0U;
                    g_set_reset_confirm = 0U;
                    Buzzer_BeepShort();
                }
                dir = 0;
                btn = 0;
            }
        }

        if (g_error_state == ERR_NONE && g_ui_level == 1U) {
            if (g_work_mode == 0) {
                // -- CC 恒流模式 --
                if (dir != 0) {
                    g_sys_params.set_current += dir * 0.01f;
                    if (g_sys_params.set_current < 0.00f) g_sys_params.set_current = 0.00f;
                    if (g_sys_params.set_current > 5.00f) g_sys_params.set_current = 5.00f;
                    Mark_Params_Dirty();
                    if (g_load_enable) PWM_SetCurrent(g_sys_params.set_current);
                }
                if (btn) {
                    Buzzer_BeepShort();
                    g_load_enable = !g_load_enable;
                    if (g_load_enable) PWM_SetCurrent(g_sys_params.set_current);
                    else PWM_SetCurrent(0.0f);
                }
            } else if (g_work_mode == 1) {
                // -- CP 恒功率模式 (跟随设定 OPP 上限) --
                if (dir != 0) {
                    g_sys_params.cp_set_p += dir * 0.1f;
                    if (g_sys_params.cp_set_p < 0.1f) g_sys_params.cp_set_p = 0.1f;
                    if (g_sys_params.cp_set_p > g_sys_params.opp_limit_w) g_sys_params.cp_set_p = g_sys_params.opp_limit_w;
                    Mark_Params_Dirty();
                }
                if (btn) {
                    Buzzer_BeepShort();
                    g_load_enable = !g_load_enable;
                    if (!g_load_enable) PWM_SetCurrent(0.0f);
                }
            } else if (g_work_mode == 2) {
                // -- CR 恒阻模式 --
                if (dir != 0) {
                    g_sys_params.cr_set_r += dir * 0.1f;
                    if (g_sys_params.cr_set_r < 0.1f) g_sys_params.cr_set_r = 0.1f;
                    if (g_sys_params.cr_set_r > 99.9f) g_sys_params.cr_set_r = 99.9f;
                    Mark_Params_Dirty();
                }
                if (btn) {
                    Buzzer_BeepShort();
                    g_load_enable = !g_load_enable;
                    if (!g_load_enable) PWM_SetCurrent(0.0f);
                }
            } else if (g_work_mode == 3) {
                // -- DYN 动态脉冲模式 (1ms 硬件节拍驱动) --
                if (g_dyn_state == 0) {
                    if (g_dyn_editing == 0) {
                        if (dir > 0) { g_dyn_focus = (uint8_t)((g_dyn_focus + 1U) % 4U); }
                        if (dir < 0) { g_dyn_focus = (g_dyn_focus == 0U) ? 3U : (uint8_t)(g_dyn_focus - 1U); }

                        if (btn) {
                            Buzzer_BeepShort();
                            if (g_dyn_focus == 3U) {
                                g_dyn_state = 1;
                                uint16_t half_ms = (uint16_t)(500UL / g_sys_params.dyn_freq);
                                Board_DynConfig(1,
                                                PWM_CurrentToCCR(g_sys_params.dyn_i1),
                                                PWM_CurrentToCCR(g_sys_params.dyn_i2),
                                                half_ms);
                            } else {
                                g_dyn_editing = 1;
                            }
                        }
                    } else {
                        if (dir != 0) {
                            if (g_dyn_focus == 0U) {
                                g_sys_params.dyn_i1 += dir * 0.1f;
                                if (g_sys_params.dyn_i1 < 0.0f) g_sys_params.dyn_i1 = 0.0f;
                                if (g_sys_params.dyn_i1 > 5.0f) g_sys_params.dyn_i1 = 5.0f;
                            } else if (g_dyn_focus == 1U) {
                                g_sys_params.dyn_i2 += dir * 0.1f;
                                if (g_sys_params.dyn_i2 < 0.0f) g_sys_params.dyn_i2 = 0.0f;
                                if (g_sys_params.dyn_i2 > 5.0f) g_sys_params.dyn_i2 = 5.0f;
                            } else if (g_dyn_focus == 2U) {
                                int32_t f = (int32_t)g_sys_params.dyn_freq + dir;
                                if (f < 1) f = 1;
                                if (f > 25) f = 25;
                                g_sys_params.dyn_freq = (uint32_t)f;
                            }
                            Mark_Params_Dirty();
                        }
                        if (btn) {
                            Buzzer_BeepShort();
                            g_dyn_editing = 0;
                        }
                    }
                } else {
                    // DYN 运行态：短按立即停止
                    if (btn) {
                        Buzzer_BeepShort();
                        g_dyn_state = 0;
                        Board_DynConfig(0, 0, 0, 500);
                    }
                }
            } else if (g_work_mode == 4) {
                // -- BATT 电池测容 & 锂电放电曲线测绘模式 --
                if (g_bat_state == 0) {
                    if (g_bat_editing == 0) {
                        if (dir > 0) { g_bat_focus = (uint8_t)((g_bat_focus + 1U) % 4U); }
                        if (dir < 0) { g_bat_focus = (g_bat_focus == 0U) ? 3U : (uint8_t)(g_bat_focus - 1U); }

                        if (btn) {
                            Buzzer_BeepShort();
                            if (g_bat_focus == 2U) {
                                // 启动新一轮放电与曲线采集
                                float cur_v = ADS1115_GetVoltage();
                                if (cur_v <= g_sys_params.bat_cut_v) {
                                    // 未接电池或电压已低于截止值，拒绝盲拉并响提示
                                    Buzzer_BeepAlarm();
                                } else {
                                    g_bat_state = 1;
                                    g_bat_run_page = 0;
                                    g_sys_params.bat_accum_uAs = 0ULL;
                                    g_sys_params.bat_accum_uWs = 0ULL;

                                    Curve_Clear(&g_curve_rec);
                                    g_curve_rec.discharge_current_ma = (uint16_t)(g_sys_params.bat_set_i * 1000.0f + 0.5f);
                                    g_curve_rec.cutoff_voltage_mv = (uint16_t)(g_sys_params.bat_cut_v * 1000.0f + 0.5f);

                                    g_bat_start_tick = g_system_tick;
                                    g_bat_last_int_tick = g_system_tick;
                                    g_bat_last_sec_tick = g_system_tick;
                                    g_bat_sub_sec_cnt = 0;

                                    PWM_SetCurrent(g_sys_params.bat_set_i);
                                    // 延迟少许记录带载起始点 (100% SoC 带载电压)
                                    delay_ms(40);
                                    float v_load0 = ADS1115_GetVoltage();
                                    BatCurve_AppendSample(&g_curve_rec, (uint16_t)(v_load0 * 1000.0f + 0.5f));

                                    UART_SendString("\r\n$BATT_START\r\n# Format: $BATT,sec,V,A,W,mAh,Wh,TempC\r\n");
                                }
                            } else if (g_bat_focus == 3U) {
                                // 查看上一次保存的放电曲线与 0%~100% SoC 电压表
                                g_bat_state = 2;
                                g_bat_end_page = (g_curve_rec.count > 1U) ? 1U : 0U;
                            } else {
                                g_bat_editing = 1;
                            }
                        }
                    } else {
                        if (dir != 0) {
                            if (g_bat_focus == 0U) {
                                g_sys_params.bat_set_i += dir * 0.05f;
                                if (g_sys_params.bat_set_i < 0.05f) g_sys_params.bat_set_i = 0.05f;
                                if (g_sys_params.bat_set_i > 5.00f) g_sys_params.bat_set_i = 5.00f;
                            } else if (g_bat_focus == 1U) {
                                g_sys_params.bat_cut_v += dir * 0.05f;
                                if (g_sys_params.bat_cut_v < 0.50f) g_sys_params.bat_cut_v = 0.50f;
                                if (g_sys_params.bat_cut_v > 30.00f) g_sys_params.bat_cut_v = 30.00f;
                            }
                            Mark_Params_Dirty();
                        }
                        if (btn) {
                            Buzzer_BeepShort();
                            g_bat_editing = 0;
                        }
                    }
                } else if (g_bat_state == 1) {
                    // BATT 放电运行中：旋转旋钮切换 [仪表页 <-> 实时放电曲线图页]，短按手动停止并保存当前曲线
                    if (dir != 0) {
                        g_bat_run_page = !g_bat_run_page;
                    }
                    if (btn) {
                        Buzzer_BeepShort();
                        PWM_SetCurrent(0.0f);
                        if (g_curve_rec.count >= 2U) {
                            Finalize_Battery_Discharge(meas_v);
                            g_bat_state = 2;
                            g_bat_end_page = 0;
                        } else {
                            g_bat_state = 0;
                        }
                    }
                } else if (g_bat_state == 2) {
                    // BATT 完成/曲线浏览态：旋转旋钮在 4 页间翻页 (汇总 / 曲线图 / SoC表1 / SoC表2)，短按返回设置
                    if (dir > 0) {
                        g_bat_end_page = (uint8_t)((g_bat_end_page + 1U) % 4U);
                    } else if (dir < 0) {
                        g_bat_end_page = (g_bat_end_page == 0U) ? 3U : (uint8_t)(g_bat_end_page - 1U);
                    }
                    if (btn) {
                        Buzzer_BeepShort();
                        g_bat_state = 0;
                    }
                }
            } else if (g_work_mode == 5) {
                // -- DCIR 电池直流内阻脉冲测量模式 --
                if (g_dcir_state == 0 || g_dcir_state == 3) {
                    if (btn) {
                        float v_init = ADS1115_GetVoltage();
                        if (v_init < 0.8f) {
                            Buzzer_BeepAlarm();
                            g_dcir_res_mohm = 9999.0f;
                            g_dcir_state = 3;
                        } else {
                            Buzzer_BeepShort();
                            // 根据被测电池电压与 OPP 设定自适应选择脉冲阶跃电流
                            float max_safe_i = (g_sys_params.opp_limit_w - 2.0f) / v_init;
                            if (max_safe_i >= 2.00f && v_init <= 16.5f) {
                                g_dcir_i_low  = 0.50f;
                                g_dcir_i_high = 2.00f;
                            } else {
                                if (max_safe_i > 2.00f) max_safe_i = 2.00f;
                                if (max_safe_i < 0.40f) max_safe_i = 0.40f;
                                g_dcir_i_low  = 0.20f;
                                g_dcir_i_high = max_safe_i;
                            }
                            g_dcir_state = 1;
                            g_dcir_timer = g_system_tick;
                            PWM_SetCurrent(g_dcir_i_low);
                        }
                    }
                }
            } else if (g_work_mode == 6U) {
                // -- SYS 系统设置页面 --
                if (g_set_editing == 0U) {
                    if (dir > 0) {
                        g_set_reset_confirm = 0U;
                        g_set_focus = (uint8_t)((g_set_focus + 1U) % SET_ITEM_COUNT);
                    } else if (dir < 0) {
                        g_set_reset_confirm = 0U;
                        g_set_focus = (g_set_focus == 0U) ? (SET_ITEM_COUNT - 1U) : (uint8_t)(g_set_focus - 1U);
                    }
                    if (g_set_focus < g_set_top) g_set_top = g_set_focus;
                    if (g_set_focus >= g_set_top + 3U) g_set_top = (uint8_t)(g_set_focus - 2U);

                    if (btn) {
                        if (g_set_focus == 11U) {
                            if (g_set_reset_confirm) {
                                Params_FactoryReset(&g_sys_params);
                                Curve_Clear(&g_curve_rec);
                                Curve_Save(&g_curve_rec);
                                Apply_Runtime_Settings();
                                g_set_reset_confirm = 0U;
                                g_params_dirty = 0U;
                                Buzzer_BeepDone();
                            } else {
                                g_set_reset_confirm = 1U;
                                Buzzer_BeepShort();
                            }
                        } else {
                            g_set_editing = 1U;
                            Buzzer_BeepShort();
                        }
                    }
                } else {
                    if (dir != 0) {
                        switch (g_set_focus) {
                            case 0: {
                                int32_t bm = ((int32_t)g_sys_params.buzzer_mode + dir) % 3;
                                if (bm < 0) bm += 3;
                                g_sys_params.buzzer_mode = (uint8_t)bm;
                                break;
                            }
                            case 1: {
                                int32_t ft = (int32_t)g_sys_params.fan_on_temp + dir;
                                if (ft < 30) ft = 30;
                                if (ft > 65) ft = 65;
                                g_sys_params.fan_on_temp = (uint8_t)ft;
                                break;
                            }
                            case 2: {
                                static const uint8_t opts[4] = {0, 15, 30, 60};
                                uint8_t cur_i = 0;
                                for (uint8_t k = 0; k < 4; k++) {
                                    if (opts[k] == g_sys_params.fan_post_cool_s) cur_i = k;
                                }
                                int32_t ni = (int32_t)cur_i + ((dir > 0) ? 1 : -1);
                                if (ni < 0) ni = 0;
                                if (ni > 3) ni = 3;
                                g_sys_params.fan_post_cool_s = opts[ni];
                                break;
                            }
                            case 3: {
                                int32_t ot = (int32_t)g_sys_params.otp_temp + dir * 5;
                                if (ot < 60) ot = 60;
                                if (ot > 105) ot = 105;
                                g_sys_params.otp_temp = (uint8_t)ot;
                                break;
                            }
                            case 4:
                                g_sys_params.opp_limit_w += (float)dir * 1.0f;
                                if (g_sys_params.opp_limit_w < 5.0f) g_sys_params.opp_limit_w = 5.0f;
                                if (g_sys_params.opp_limit_w > 60.0f) g_sys_params.opp_limit_w = 60.0f;
                                break;
                            case 5:
                                g_sys_params.ovp_limit_v += (float)dir * 1.0f;
                                if (g_sys_params.ovp_limit_v < 10.0f) g_sys_params.ovp_limit_v = 10.0f;
                                if (g_sys_params.ovp_limit_v > 50.0f) g_sys_params.ovp_limit_v = 50.0f;
                                break;
                            case 6:
                                g_sys_params.ocp_limit_a += (float)dir * 0.1f;
                                if (g_sys_params.ocp_limit_a < 0.5f) g_sys_params.ocp_limit_a = 0.5f;
                                if (g_sys_params.ocp_limit_a > 5.2f) g_sys_params.ocp_limit_a = 5.2f;
                                break;
                            case 7:
                                g_sys_params.v_cal += (float)dir * 0.002f;
                                if (g_sys_params.v_cal < 0.85f) g_sys_params.v_cal = 0.85f;
                                if (g_sys_params.v_cal > 1.15f) g_sys_params.v_cal = 1.15f;
                                break;
                            case 8:
                                g_sys_params.i_cal += (float)dir * 0.002f;
                                if (g_sys_params.i_cal < 0.85f) g_sys_params.i_cal = 0.85f;
                                if (g_sys_params.i_cal > 1.15f) g_sys_params.i_cal = 1.15f;
                                break;
                            case 9:
                                g_sys_params.pwm_cal += (float)dir * 0.002f;
                                if (g_sys_params.pwm_cal < 0.85f) g_sys_params.pwm_cal = 0.85f;
                                if (g_sys_params.pwm_cal > 1.15f) g_sys_params.pwm_cal = 1.15f;
                                break;
                            case 10: {
                                int32_t anim = (int32_t)g_sys_params.boot_anim_id + dir;
                                if (anim < 1) anim = BOOT_ANIM_COUNT;
                                if (anim > (int32_t)BOOT_ANIM_COUNT) anim = 1;
                                g_sys_params.boot_anim_id = (uint8_t)anim;
                                break;
                            }
                            default:
                                break;
                        }
                        Apply_Runtime_Settings();
                        Mark_Params_Dirty();
                    }
                    if (btn) {
                        g_set_editing = 0U;
                        Buzzer_BeepShort();
                    }
                }
            }
        }

        // -------------------------------------------------------------
        // 4. DCIR 毫秒级精准脉冲采样状态机 (放在 100ms 慢任务外以保证脉冲宽度精准)
        // -------------------------------------------------------------
        if (g_ui_level == 1U && g_work_mode == 5U && g_error_state == ERR_NONE) {
            if (g_dcir_state == 1 && (g_system_tick - g_dcir_timer >= 800UL)) {
                g_dcir_v1 = ADS1115_GetVoltageFast();
                g_dcir_i1 = ADS1115_GetCurrentFast();
                g_dcir_state = 2;
                g_dcir_timer = g_system_tick;
                PWM_SetCurrent(g_dcir_i_high);
            } else if (g_dcir_state == 2 && (g_system_tick - g_dcir_timer >= 100UL)) {
                g_dcir_v2 = ADS1115_GetVoltageFast();
                g_dcir_i2 = ADS1115_GetCurrentFast();
                PWM_SetCurrent(0.0f);

                float di = g_dcir_i2 - g_dcir_i1;
                if (di > 0.30f) {
                    g_dcir_res_mohm = ((g_dcir_v1 - g_dcir_v2) / di) * 1000.0f;
                    if (g_dcir_res_mohm < 0.0f) g_dcir_res_mohm = 0.0f;
                } else {
                    g_dcir_res_mohm = 9999.0f;
                }
                g_dcir_state = 3;
                Buzzer_BeepDone();
                UI_WakeBrightness(&last_activity_tick, &disp_dimmed);

                char dbuf[96], dr[12], dv1[12], di1[12], dv2[12], di2[12];
                Fmt_Fixed(dr,  sizeof(dr),  g_dcir_res_mohm, 1U, "");
                Fmt_Fixed(dv1, sizeof(dv1), g_dcir_v1, 3U, "");
                Fmt_Fixed(di1, sizeof(di1), g_dcir_i1, 3U, "");
                Fmt_Fixed(dv2, sizeof(dv2), g_dcir_v2, 3U, "");
                Fmt_Fixed(di2, sizeof(di2), g_dcir_i2, 3U, "");
                snprintf(dbuf, sizeof(dbuf), "$DCIR,%s,V1=%s,I1=%s,V2=%s,I2=%s\r\n",
                         dr, dv1, di1, dv2, di2);
                UART_SendString(dbuf);
                g_ui_dirty = 1;
            }
        }

        // -------------------------------------------------------------
        // 5. 100ms 周期采样、温控风冷、安全监控、软闭环与自动待机
        // -------------------------------------------------------------
        if (g_system_tick - last_adc_time >= 100UL) {
            last_adc_time = g_system_tick;

            meas_v = ADS1115_GetVoltage();
            meas_i = ADS1115_GetCurrent();
            meas_p = meas_v * meas_i;
            disp_temp = NTC_GetTemp(&ntc_status);
            fan_rpm = Fan_GetRPM();

            if (meas_v < 0.0f) meas_v = 0.0f;
            if (meas_i < 0.0f) meas_i = 0.0f;
            if (meas_p < 0.0f) meas_p = 0.0f;

            // XT30 插入检测：变暗阶段新接入电源/电池时自动点亮屏幕
            if (meas_v < XT30_PLUG_OFF_V) {
                xt30_armed = 1U;
            } else if (xt30_armed && meas_v >= XT30_PLUG_ON_V) {
                xt30_armed = 0U;
                UI_WakeBrightness(&last_activity_tick, &disp_dimmed);
            }

            // ================ 散热风扇智能控制 ================
            // 规则：未开启任何负载功能 -> 强制关闭(或按 PostCool 设置延时); 温度低于设定开启温度 -> 关闭
            uint8_t is_load_running = Is_Load_Task_Running();
            if (is_load_running) {
                g_last_load_active_tick = g_system_tick;
                g_ever_loaded = 1U;
            }

            float f_on = (float)g_sys_params.fan_on_temp;
            if (is_load_running) {
                if (disp_temp >= f_on || (g_fan_active && disp_temp >= (f_on - 0.5f))) {
                    g_fan_active = 1U;
                    float f_full = f_on + 30.0f;
                    if (f_full > 80.0f) f_full = 80.0f;
                    if (disp_temp >= f_full) {
                        fan_duty = 100U;
                    } else {
                        float t_eff = (disp_temp < f_on) ? f_on : disp_temp;
                        fan_duty = (uint8_t)(35.0f + (t_eff - f_on) * (65.0f / (f_full - f_on)));
                    }
                } else {
                    fan_duty = 0U;
                    g_fan_active = 0U;
                }
            } else if (g_sys_params.fan_post_cool_s > 0U && g_ever_loaded &&
                       (g_system_tick - g_last_load_active_tick < (uint32_t)g_sys_params.fan_post_cool_s * 1000UL) &&
                       (disp_temp >= f_on)) {
                fan_duty = 40U;
                g_fan_active = 1U;
            } else {
                fan_duty = 0U;
                g_fan_active = 0U;
            }
            Fan_SetDuty(fan_duty);

            // ================ 3 秒无操作自动落盘保存 ================
            if (g_params_dirty && (g_system_tick - g_last_param_change_time >= 3000UL)) {
                Params_Save(&g_sys_params);
                g_params_dirty = 0;
            }

            // ================ 五重实时硬件级安全保护监控 (动态参数阈值) ================
            if (g_error_state == ERR_NONE) {
                uint8_t new_err = ERR_NONE;
                if (ADS1115_HasError()) {
                    new_err = ERR_ADC;
                    g_fault_snapshot = 0.0f;
                } else if (meas_v > g_sys_params.ovp_limit_v) {
                    new_err = ERR_OVP;
                    g_fault_snapshot = meas_v;
                } else if (meas_i > g_sys_params.ocp_limit_a) {
                    new_err = ERR_OCP;
                    g_fault_snapshot = meas_i;
                } else if (meas_p > (g_sys_params.opp_limit_w + 0.5f)) {
                    new_err = ERR_OPP;
                    g_fault_snapshot = meas_p;
                } else if ((ntc_status == NTC_STATUS_OK && disp_temp > (float)g_sys_params.otp_temp) ||
                           (ntc_status == NTC_STATUS_SHORT)) {
                    new_err = ERR_OTP;
                    g_fault_snapshot = disp_temp;
                }

                if (new_err != ERR_NONE) {
                    if (g_work_mode == 4 && g_bat_state == 1 && g_curve_rec.count >= 2U) {
                        Finalize_Battery_Discharge(meas_v);
                    }
                    Stop_All_Loads();
                    g_error_state = new_err;
                    Buzzer_BeepAlarm();
                    UI_WakeBrightness(&last_activity_tick, &disp_dimmed);
                    g_ui_dirty = 1;
                }
            }

            // ================ CP / CR 软件闭环控制 (修复空载 0V 满电流冲击隐患) ================
            if (g_error_state == ERR_NONE) {
                if (g_work_mode == 1 && g_load_enable) {
                    if (meas_v < 0.40f) {
                        // 空载未接电源时保持 0A 待机，防止运放积分饱和导致接电瞬间短路炸管
                        PWM_SetCurrent(0.0f);
                    } else {
                        float target_i = g_sys_params.cp_set_p / meas_v;
                        if (target_i > 5.00f) target_i = 5.00f;
                        PWM_SetCurrent(target_i);
                    }
                } else if (g_work_mode == 2 && g_load_enable) {
                    float target_i = (meas_v < 0.05f) ? 0.0f : (meas_v / g_sys_params.cr_set_r);
                    if (target_i > 5.00f) target_i = 5.00f;
                    PWM_SetCurrent(target_i);
                }
            }

            // ================ BATT 真实时间步长微积分与曲线打点 ================
            if (g_ui_level == 1U && g_work_mode == 4U && g_bat_state == 1U && g_error_state == ERR_NONE) {
                uint32_t now = g_system_tick;
                uint32_t dt_ms = now - g_bat_last_int_tick;
                g_bat_last_int_tick = now;

                if (meas_v <= g_sys_params.bat_cut_v) {
                    PWM_SetCurrent(0.0f);
                    Finalize_Battery_Discharge(meas_v);
                    g_bat_state = 2;
                    g_bat_end_page = 1; // 放电完成自动切到直观的放电曲线图页！
                    Buzzer_BeepDone();
                    UI_WakeBrightness(&last_activity_tick, &disp_dimmed);
                } else {
                    uint32_t i_ma = (uint32_t)(meas_i * 1000.0f + 0.5f);
                    uint32_t p_mw = (uint32_t)(meas_p * 1000.0f + 0.5f);
                    g_sys_params.bat_accum_uAs += (uint64_t)i_ma * (uint64_t)dt_ms;
                    g_sys_params.bat_accum_uWs += (uint64_t)p_mw * (uint64_t)dt_ms;

                    // 每满 1.0 秒发送串口遥测帧并按自适应周期记录曲线点
                    if (now - g_bat_last_sec_tick >= 1000UL) {
                        g_bat_last_sec_tick += 1000UL;
                        g_bat_sub_sec_cnt++;

                        uint32_t elapsed_s = (now - g_bat_start_tick) / 1000UL;
                        uint32_t mah_now = (uint32_t)(g_sys_params.bat_accum_uAs / 3600000ULL);
                        uint32_t mwh_now = (uint32_t)(g_sys_params.bat_accum_uWs / 3600000ULL);

                        char tbuf[96], bv[12], bi[12], bp[12], bwh[12], bt[12];
                        Fmt_Fixed(bv,  sizeof(bv),  meas_v, 3U, "");
                        Fmt_Fixed(bi,  sizeof(bi),  meas_i, 3U, "");
                        Fmt_Fixed(bp,  sizeof(bp),  meas_p, 2U, "");
                        Fmt_Milli(bwh, sizeof(bwh), mwh_now, 3U, "");
                        Fmt_Fixed(bt,  sizeof(bt),  disp_temp, 1U, "");
                        snprintf(tbuf, sizeof(tbuf), "$BATT,%lu,%s,%s,%s,%lu,%s,%s\r\n",
                                 (unsigned long)elapsed_s, bv, bi, bp,
                                 (unsigned long)mah_now, bwh, bt);
                        UART_SendString(tbuf);

                        if (g_bat_sub_sec_cnt >= g_curve_rec.sample_interval_s) {
                            g_bat_sub_sec_cnt = 0;
                            BatCurve_AppendSample(&g_curve_rec, (uint16_t)(meas_v * 1000.0f + 0.5f));
                        }
                    }
                }
            }

            // ================ 3 分钟屏幕变暗 / 无任务 5 分钟自动待机检测 ================
            uint8_t active_task_now = Is_Load_Task_Running();
            uint32_t idle_ms = g_system_tick - last_activity_tick;
            if (!active_task_now && fan_duty == 0U && idle_ms >= UI_SLEEP_TIMEOUT_MS) {
                g_req_manual_shutdown = 2U; // 自动 5 分钟低功耗待机
            } else if (!disp_dimmed && idle_ms >= UI_DIM_TIMEOUT_MS) {
                OLED_SetContrast(OLED_CONTRAST_DIM);
                disp_dimmed = 1U;
            }

            g_ui_dirty = 1;
        }

        // ================ 手动关机或自动深度待机与唤醒重同步 ================
        if (g_req_manual_shutdown != 0U) {
            uint8_t mode_req = g_req_manual_shutdown;
            g_req_manual_shutdown = 0U;
            if (mode_req == 1U) {
                Perform_Manual_Shutdown(meas_v);
            } else {
                Enter_And_Run_DeepStandby(meas_v);
            }
            g_ever_loaded = 0U;
            g_fan_active = 0U;
            fan_duty = 0U;
            fan_rpm = 0U;
            meas_v = ADS1115_GetVoltage();
            meas_i = ADS1115_GetCurrent();
            if (meas_v < 0.0f) meas_v = 0.0f;
            if (meas_i < 0.0f) meas_i = 0.0f;
            meas_p = meas_v * meas_i;
            disp_temp = NTC_GetTemp(&ntc_status);
            xt30_armed = (meas_v < XT30_PLUG_OFF_V) ? 1U : 0U;
            last_adc_time = g_system_tick;
            last_activity_tick = g_system_tick;
            disp_dimmed = 0U;
            g_ui_dirty = 1U;
        }

        // -------------------------------------------------------------
        // 6. 即时响应显存渲染与脏页 Burst 刷新 (操作无延迟、屏幕零闪烁)
        // -------------------------------------------------------------
        if (g_ui_dirty) {
            Render_OLED_UI(meas_v, meas_i, meas_p, disp_temp, fan_rpm, ntc_status);
            g_ui_dirty = 0;
        }

        delay_ms(5);
    }
}
