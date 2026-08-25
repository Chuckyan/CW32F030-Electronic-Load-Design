#include "board.h"
#include "bsp_gpio.h"
#include "drv_ssd1306.h"
#include "drv_encoder.h"
#include "drv_ads1115.h"
#include "bsp_pwm.h"
#include "drv_temp.h"
#include "bsp_flash.h"
#include <stdio.h>

// ====================================================================
// 智能局部刷新 (String Diffing) 模块
// ====================================================================
static char g_last_disp[8][17] = {0};

static void Smart_OLED_Clear(void)
{
    OLED_Clear();
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 17; j++) {
            g_last_disp[i][j] = '\0';
        }
    }
}

static void Smart_OLED_ShowString(uint8_t x, uint8_t y, const char *str)
{
    for (int i = 0; str[i] != '\0'; i++) {
        uint8_t col = (x / 6) + i;
        if (col < 16 && y < 8) {
            if (str[i] != g_last_disp[y][col]) {
                OLED_ShowChar(x + i * 6, y, str[i]);
                g_last_disp[y][col] = str[i];
            }
        }
    }
}

// ====================================================================
// 全局工作模式
// 0: CC, 1: CP, 2: CR, 3: DYN, 4: BATT, 5: DCIR
static uint8_t g_work_mode = 0;     

// 系统参数与掉电记忆
static SysParams_t g_sys_params;
static uint8_t g_params_dirty = 0;
static uint32_t g_last_param_change_time = 0;

static void Mark_Params_Dirty(void)
{
    g_params_dirty = 1;
    g_last_param_change_time = g_system_tick;
}

// CC, CP, CR 模式共用状态
static uint8_t g_load_enable = 0;   // 0: OFF, 1: ON
static uint8_t g_error_state = 0;   // 0: Normal, 1: Error

// BATT 模式状态
static uint8_t g_bat_state = 0;     // 0: 设置中, 1: 测试中, 2: 结束(END)
static uint8_t g_bat_focus = 0;     // 0: B-I, 1: B-V, 2: START
static uint8_t g_bat_editing = 0;   // 0: 导航, 1: 编辑

// DCIR 模式状态
static uint8_t g_dcir_state = 0;    // 0: Idle, 1: 测I1/V1, 2: 测I2/V2, 3: 完成
static uint32_t g_dcir_timer = 0;
static float g_dcir_v1 = 0, g_dcir_i1 = 0;
static float g_dcir_v2 = 0, g_dcir_i2 = 0;
static float g_dcir_res_mohm = 0;

// DYN 模式状态
static uint8_t g_dyn_state = 0;     // 0: 设置, 1: 运行
static uint8_t g_dyn_focus = 0;     // 0: I1, 1: I2, 2: Freq, 3: START
static uint8_t g_dyn_editing = 0;   // 0: 导航, 1: 编辑
static uint32_t g_dyn_timer = 0;
static uint8_t g_dyn_phase = 0;     // 0: I1, 1: I2

int main(void)
{
    char buf[32];
    uint32_t last_adc_time = 0;
    
    board_init();
    GPIO_Init_All();
    
    OLED_Init();
    Params_Init(&g_sys_params);
    Smart_OLED_Clear();
    
    PWM_Init();
    PWM_SetDuty(0);
    Fan_PWM_Init();
    Fan_SetDuty(0);
    
    ADS1115_Init();
    MCU_Temp_Init();
    
    Smart_OLED_ShowString(0, 0, "ELECTRONIC LOAD ");
    
    while (1)
    {
        // -------------------------------------------------------------
        // 0. 长按模式切换
        // -------------------------------------------------------------
        if (Encoder_GetLongButton()) {
            g_work_mode++;
            if (g_work_mode > 5) g_work_mode = 0;
            
            // 安全复位
            g_load_enable = 0;
            g_error_state = 0;
            PWM_SetDuty(0);
            
            g_bat_state = 0;
            g_bat_focus = 0;
            g_bat_editing = 0;
            
            g_dcir_state = 0;
            
            g_dyn_state = 0;
            g_dyn_focus = 0;
            g_dyn_editing = 0;
            
            Smart_OLED_Clear();
        }
        
        int8_t dir = Encoder_GetDirection();
        uint8_t btn = Encoder_GetButton();
        
        // -------------------------------------------------------------
        // A. 模式独立交互逻辑
        // -------------------------------------------------------------
        if (g_work_mode == 0) {
            // -- CC 模式 --
            if (dir != 0 && g_error_state == 0) {
                g_sys_params.set_current += dir * 0.01f;
                if (g_sys_params.set_current < 0.00f) g_sys_params.set_current = 0.00f;
                if (g_sys_params.set_current > 5.00f) g_sys_params.set_current = 5.00f;
                Mark_Params_Dirty();
                if (g_load_enable) PWM_SetDuty((uint16_t)(g_sys_params.set_current * (757.0f / 5.00f)));
            }
            if (btn) {
                if (g_error_state != 0) { g_error_state = 0; Smart_OLED_Clear(); }
                else {
                    g_load_enable = !g_load_enable;
                    if (g_load_enable) PWM_SetDuty((uint16_t)(g_sys_params.set_current * (757.0f / 5.00f)));
                    else PWM_SetDuty(0);
                }
            }
        } else if (g_work_mode == 1) {
            // -- CP 模式 --
            if (dir != 0 && g_error_state == 0) {
                g_sys_params.cp_set_p += dir * 0.1f;
                if (g_sys_params.cp_set_p < 0.1f) g_sys_params.cp_set_p = 0.1f;
                if (g_sys_params.cp_set_p > 60.0f) g_sys_params.cp_set_p = 60.0f;
                Mark_Params_Dirty();
            }
            if (btn) {
                if (g_error_state != 0) { g_error_state = 0; Smart_OLED_Clear(); }
                else {
                    g_load_enable = !g_load_enable;
                    if (!g_load_enable) PWM_SetDuty(0);
                }
            }
        } else if (g_work_mode == 2) {
            // -- CR 模式 --
            if (dir != 0 && g_error_state == 0) {
                g_sys_params.cr_set_r += dir * 0.1f;
                if (g_sys_params.cr_set_r < 0.1f) g_sys_params.cr_set_r = 0.1f;
                if (g_sys_params.cr_set_r > 99.9f) g_sys_params.cr_set_r = 99.9f;
                Mark_Params_Dirty();
            }
            if (btn) {
                if (g_error_state != 0) { g_error_state = 0; Smart_OLED_Clear(); }
                else {
                    g_load_enable = !g_load_enable;
                    if (!g_load_enable) PWM_SetDuty(0);
                }
            }
        } else if (g_work_mode == 3) {
            // -- DYN 模式 --
            if (g_dyn_state == 0) {
                if (g_dyn_editing == 0) {
                    if (dir > 0) { g_dyn_focus++; if (g_dyn_focus > 3) g_dyn_focus = 0; }
                    if (dir < 0) { if (g_dyn_focus == 0) g_dyn_focus = 3; else g_dyn_focus--; }
                    
                    if (btn) {
                        if (g_dyn_focus == 3) {
                            g_dyn_state = 1;
                            g_dyn_timer = g_system_tick;
                            g_dyn_phase = 0;
                            PWM_SetDuty((uint16_t)(g_sys_params.dyn_i1 * (757.0f / 5.00f)));
                            Smart_OLED_Clear();
                        } else {
                            g_dyn_editing = 1;
                        }
                    }
                } else {
                    if (dir != 0) {
                        if (g_dyn_focus == 0) {
                            g_sys_params.dyn_i1 += dir * 0.1f;
                            if (g_sys_params.dyn_i1 < 0.0f) g_sys_params.dyn_i1 = 0.0f;
                            if (g_sys_params.dyn_i1 > 5.0f) g_sys_params.dyn_i1 = 5.0f;
                        } else if (g_dyn_focus == 1) {
                            g_sys_params.dyn_i2 += dir * 0.1f;
                            if (g_sys_params.dyn_i2 < 0.0f) g_sys_params.dyn_i2 = 0.0f;
                            if (g_sys_params.dyn_i2 > 5.0f) g_sys_params.dyn_i2 = 5.0f;
                        } else if (g_dyn_focus == 2) {
                            int32_t f = g_sys_params.dyn_freq + dir;
                            if (f < 1) f = 1;
                            if (f > 10) f = 10;
                            g_sys_params.dyn_freq = (uint32_t)f;
                        }
                        Mark_Params_Dirty();
                    }
                    if (btn) g_dyn_editing = 0;
                }
            } else if (g_dyn_state == 1) {
                if (btn) {
                    g_dyn_state = 0;
                    PWM_SetDuty(0);
                    Smart_OLED_Clear();
                }
            }
        } else if (g_work_mode == 4) {
            // -- BATT 模式 --
            if (g_bat_state == 0) { 
                if (g_bat_editing == 0) {
                    if (dir > 0) { g_bat_focus++; if (g_bat_focus > 2) g_bat_focus = 0; }
                    if (dir < 0) { if (g_bat_focus == 0) g_bat_focus = 2; else g_bat_focus--; }
                    
                    if (btn) {
                        if (g_bat_focus == 2) {
                            g_bat_state = 1; 
                            g_sys_params.bat_accum_As = 0.0f;
                            g_sys_params.bat_accum_Ws = 0.0f;
                            Mark_Params_Dirty();
                            PWM_SetDuty((uint16_t)(g_sys_params.bat_set_i * (757.0f / 5.00f)));
                            Smart_OLED_Clear(); 
                        } else {
                            g_bat_editing = 1; 
                        }
                    }
                } else {
                    if (dir != 0) {
                        if (g_bat_focus == 0) {
                            g_sys_params.bat_set_i += dir * 0.1f;
                            if (g_sys_params.bat_set_i < 0.1f) g_sys_params.bat_set_i = 0.1f;
                            if (g_sys_params.bat_set_i > 5.0f) g_sys_params.bat_set_i = 5.0f;
                        } else if (g_bat_focus == 1) {
                            g_sys_params.bat_cut_v += dir * 0.1f;
                            if (g_sys_params.bat_cut_v < 0.5f) g_sys_params.bat_cut_v = 0.5f;
                            if (g_sys_params.bat_cut_v > 30.0f) g_sys_params.bat_cut_v = 30.0f;
                        }
                        Mark_Params_Dirty();
                    }
                    if (btn) g_bat_editing = 0; 
                }
            } else if (g_bat_state == 1) {
                if (btn) {
                    g_bat_state = 0;
                    PWM_SetDuty(0);
                    Mark_Params_Dirty();
                    Smart_OLED_Clear();
                }
            } else if (g_bat_state == 2) {
                if (btn) {
                    g_bat_state = 0;
                    g_sys_params.bat_accum_As = 0.0f;
                    g_sys_params.bat_accum_Ws = 0.0f;
                    Mark_Params_Dirty();
                    Smart_OLED_Clear();
                }
            }
        } else if (g_work_mode == 5) {
            // -- DCIR 模式 --
            if (g_dcir_state == 0 || g_dcir_state == 3) {
                if (btn) {
                    g_dcir_state = 1;
                    g_dcir_timer = g_system_tick;
                    PWM_SetDuty((uint16_t)(0.5f * (757.0f / 5.00f))); // 0.5A 脉冲
                    Smart_OLED_Clear();
                }
            }
        }
        
        // -------------------------------------------------------------
        // B. 高频任务 (DYN 翻转)
        // -------------------------------------------------------------
        if (g_work_mode == 3 && g_dyn_state == 1 && g_error_state == 0) {
            uint32_t period_ms = 1000 / g_sys_params.dyn_freq;
            uint32_t half_period = period_ms / 2;
            if (g_system_tick - g_dyn_timer >= half_period) {
                g_dyn_timer = g_system_tick;
                g_dyn_phase = !g_dyn_phase;
                if (g_dyn_phase == 0) {
                    PWM_SetDuty((uint16_t)(g_sys_params.dyn_i1 * (757.0f / 5.00f)));
                } else {
                    PWM_SetDuty((uint16_t)(g_sys_params.dyn_i2 * (757.0f / 5.00f)));
                }
            }
        }
        
        // -------------------------------------------------------------
        // C. 定时任务 (100ms)
        // -------------------------------------------------------------
        if (g_system_tick - last_adc_time >= 100) {
            last_adc_time = g_system_tick;
            
            float meas_v = ADS1115_GetVoltage();
            float meas_i = ADS1115_GetCurrent();
            float meas_p = meas_v * meas_i;
            float mcu_temp = MCU_GetTemp();
            if (meas_v < 0.0f) meas_v = 0.0f;
            if (meas_i < 0.0f) meas_i = 0.0f;
            if (meas_p < 0.0f) meas_p = 0.0f;
            
            // ================ 智能风扇调速 ================
            uint8_t fan_duty = 0;
            if (meas_p >= 20.0f) fan_duty = 100;
            else if (meas_p > 2.0f) fan_duty = 30 + (uint8_t)((meas_p - 2.0f) * (70.0f / 18.0f));
            Fan_SetDuty(fan_duty);
            
            // ================ 掉电记忆自动保存 ================
            if (g_params_dirty && (g_system_tick - g_last_param_change_time >= 3000)) {
                Params_Save(&g_sys_params);
                g_params_dirty = 0;
            }
            
            // ================ 安全保护监控 ================
            if (meas_v > 50.0f || meas_i > 5.2f || meas_p > 60.0f) {
                PWM_SetDuty(0);
                g_error_state = 1;
                g_load_enable = 0;
                g_bat_state = 0;
                g_dcir_state = 0;
                g_dyn_state = 0;
            }
            
            // ================ CP/CR 软闭环控制 ================
            if (g_error_state == 0) {
                if (g_work_mode == 1 && g_load_enable) {
                    float target_i = 0.0f;
                    if (meas_v > 0.5f) target_i = g_sys_params.cp_set_p / meas_v;
                    else target_i = g_sys_params.cp_set_p / 0.5f; // 防止短路时算出巨大电流
                    if (target_i > 5.0f) target_i = 5.0f;
                    PWM_SetDuty((uint16_t)(target_i * (757.0f / 5.00f)));
                } else if (g_work_mode == 2 && g_load_enable) {
                    float target_i = meas_v / g_sys_params.cr_set_r;
                    if (target_i > 5.0f) target_i = 5.0f;
                    PWM_SetDuty((uint16_t)(target_i * (757.0f / 5.00f)));
                }
            }
            
            // ================ DCIR 状态机 ================
            if (g_work_mode == 5) {
                if (g_dcir_state == 1) {
                    if (g_system_tick - g_dcir_timer >= 1000) {
                        g_dcir_v1 = meas_v;
                        g_dcir_i1 = meas_i;
                        g_dcir_state = 2;
                        g_dcir_timer = g_system_tick;
                        PWM_SetDuty((uint16_t)(2.0f * (757.0f / 5.00f))); 
                    }
                } else if (g_dcir_state == 2) {
                    if (g_system_tick - g_dcir_timer >= 100) {
                        g_dcir_v2 = meas_v;
                        g_dcir_i2 = meas_i;
                        PWM_SetDuty(0); 
                        
                        if (g_dcir_i2 > g_dcir_i1 + 0.5f) { 
                            g_dcir_res_mohm = (g_dcir_v1 - g_dcir_v2) / (g_dcir_i2 - g_dcir_i1) * 1000.0f;
                            if (g_dcir_res_mohm < 0) g_dcir_res_mohm = 0;
                        } else {
                            g_dcir_res_mohm = 9999.0f; 
                        }
                        g_dcir_state = 3;
                        Smart_OLED_Clear();
                    }
                }
            }
            
            // ================ BATT 积分计算 ================
            if (g_work_mode == 4 && g_bat_state == 1) {
                if (meas_v < g_sys_params.bat_cut_v) {
                    g_bat_state = 2; 
                    PWM_SetDuty(0);
                    Mark_Params_Dirty();
                    Smart_OLED_Clear();
                } else {
                    g_sys_params.bat_accum_As += meas_i * 0.1f;
                    g_sys_params.bat_accum_Ws += meas_p * 0.1f;
                }
            }
            
            // ================ 屏幕刷新 UI ================
            if (g_error_state != 0) {
                Smart_OLED_ShowString(0, 2, "   [ERR: PROTECT] ");
                Smart_OLED_ShowString(0, 4, " Press to Reset ");
            } else if (g_work_mode == 0) {
                // -- CC UI --
                if (g_load_enable) snprintf(buf, sizeof(buf), "CC[ON] %3d%% %2dC", fan_duty, (int)mcu_temp);
                else snprintf(buf, sizeof(buf), "CC[OFF]%3d%% %2dC", fan_duty, (int)mcu_temp);
                Smart_OLED_ShowString(0, 0, buf);
                snprintf(buf, sizeof(buf), "Set I: %4.2f A    ", g_sys_params.set_current);
                Smart_OLED_ShowString(0, 2, buf);
                snprintf(buf, sizeof(buf), "Vol:   %5.2f V   ", meas_v);
                Smart_OLED_ShowString(0, 4, buf);
                snprintf(buf, sizeof(buf), "Cur: %4.2fA %4.1fW ", meas_i, meas_p);
                Smart_OLED_ShowString(0, 6, buf);
            } else if (g_work_mode == 1) {
                // -- CP UI --
                if (g_load_enable) snprintf(buf, sizeof(buf), "CP[ON] %3d%% %2dC", fan_duty, (int)mcu_temp);
                else snprintf(buf, sizeof(buf), "CP[OFF]%3d%% %2dC", fan_duty, (int)mcu_temp);
                Smart_OLED_ShowString(0, 0, buf);
                snprintf(buf, sizeof(buf), "Set P: %4.1f W    ", g_sys_params.cp_set_p);
                Smart_OLED_ShowString(0, 2, buf);
                snprintf(buf, sizeof(buf), "Vol:   %5.2f V   ", meas_v);
                Smart_OLED_ShowString(0, 4, buf);
                snprintf(buf, sizeof(buf), "Cur: %4.2fA %4.1fW ", meas_i, meas_p);
                Smart_OLED_ShowString(0, 6, buf);
            } else if (g_work_mode == 2) {
                // -- CR UI --
                if (g_load_enable) snprintf(buf, sizeof(buf), "CR[ON] %3d%% %2dC", fan_duty, (int)mcu_temp);
                else snprintf(buf, sizeof(buf), "CR[OFF]%3d%% %2dC", fan_duty, (int)mcu_temp);
                Smart_OLED_ShowString(0, 0, buf);
                snprintf(buf, sizeof(buf), "Set R: %4.1f Ohm  ", g_sys_params.cr_set_r);
                Smart_OLED_ShowString(0, 2, buf);
                snprintf(buf, sizeof(buf), "Vol:   %5.2f V   ", meas_v);
                Smart_OLED_ShowString(0, 4, buf);
                snprintf(buf, sizeof(buf), "Cur: %4.2fA %4.1fW ", meas_i, meas_p);
                Smart_OLED_ShowString(0, 6, buf);
            } else if (g_work_mode == 3) {
                // -- DYN UI --
                if (g_dyn_state == 0) snprintf(buf, sizeof(buf), "DYN[SET]    %2dC ", (int)mcu_temp);
                else snprintf(buf, sizeof(buf), "DYN[RUN]    %2dC ", (int)mcu_temp);
                Smart_OLED_ShowString(0, 0, buf);
                
                char c_i1 = (g_dyn_focus == 0 && g_dyn_editing == 0) ? '>' : (g_dyn_focus == 0 && g_dyn_editing == 1 ? '*' : ' ');
                snprintf(buf, sizeof(buf), "%cI1: %4.1fA       ", c_i1, g_sys_params.dyn_i1);
                Smart_OLED_ShowString(0, 2, buf);
                
                char c_i2 = (g_dyn_focus == 1 && g_dyn_editing == 0) ? '>' : (g_dyn_focus == 1 && g_dyn_editing == 1 ? '*' : ' ');
                snprintf(buf, sizeof(buf), "%cI2: %4.1fA       ", c_i2, g_sys_params.dyn_i2);
                Smart_OLED_ShowString(0, 4, buf);
                
                if (g_dyn_focus == 2) {
                    char c_f = g_dyn_editing ? '*' : '>';
                    snprintf(buf, sizeof(buf), "%cFreq:%2luHz      ", c_f, g_sys_params.dyn_freq);
                    Smart_OLED_ShowString(0, 6, buf);
                } else if (g_dyn_focus == 3) {
                    if (g_dyn_state == 0) Smart_OLED_ShowString(0, 6, ">[ START ]       ");
                    else Smart_OLED_ShowString(0, 6, ">[ STOP ]        ");
                } else {
                    snprintf(buf, sizeof(buf), " Freq:%2luHz      ", g_sys_params.dyn_freq);
                    Smart_OLED_ShowString(0, 6, buf);
                }
            } else if (g_work_mode == 4) {
                // -- BATT UI --
                if (g_bat_state == 0) snprintf(buf, sizeof(buf), "BATT[SET]   %2dC ", (int)mcu_temp);
                else if (g_bat_state == 1) snprintf(buf, sizeof(buf), "BATT[RUN]   %2dC ", (int)mcu_temp);
                else snprintf(buf, sizeof(buf), "BATT[END]   %2dC ", (int)mcu_temp);
                Smart_OLED_ShowString(0, 0, buf);
                
                char cursor_I = (g_bat_focus == 0 && g_bat_editing == 0) ? '>' : (g_bat_focus == 0 && g_bat_editing == 1 ? '*' : ' ');
                snprintf(buf, sizeof(buf), "%cI-SET: %4.1f A   ", cursor_I, g_sys_params.bat_set_i);
                Smart_OLED_ShowString(0, 2, buf);
                
                char cursor_V = (g_bat_focus == 1 && g_bat_editing == 0) ? '>' : (g_bat_focus == 1 && g_bat_editing == 1 ? '*' : ' ');
                snprintf(buf, sizeof(buf), "%cV-CUT: %4.2f V   ", cursor_V, g_sys_params.bat_cut_v);
                Smart_OLED_ShowString(0, 4, buf);
                
                if (g_bat_state == 0 && g_bat_focus == 2) {
                    Smart_OLED_ShowString(0, 6, ">[ START ]       ");
                } else if (g_bat_state == 1 && g_bat_focus == 2) {
                    Smart_OLED_ShowString(0, 6, ">[ STOP ]        ");
                } else {
                    uint32_t mah = (uint32_t)(g_sys_params.bat_accum_As / 3.6f);
                    float wh = g_sys_params.bat_accum_Ws / 3600.0f;
                    snprintf(buf, sizeof(buf), "m:%-5lu W:%-5.1f", mah, wh);
                    Smart_OLED_ShowString(0, 6, buf);
                }
            } else if (g_work_mode == 5) {
                // -- DCIR UI --
                snprintf(buf, sizeof(buf), "MODE:DCIR   %2dC ", (int)mcu_temp);
                Smart_OLED_ShowString(0, 0, buf);
                
                if (g_dcir_state == 0) {
                    Smart_OLED_ShowString(0, 2, "Press to start  ");
                    Smart_OLED_ShowString(0, 4, "Bat Test(2A PLS)");
                    Smart_OLED_ShowString(0, 6, "                ");
                } else if (g_dcir_state == 1 || g_dcir_state == 2) {
                    Smart_OLED_ShowString(0, 2, "Testing...      ");
                    snprintf(buf, sizeof(buf), "V:%5.2f I:%4.2f", meas_v, meas_i);
                    Smart_OLED_ShowString(0, 4, buf);
                    Smart_OLED_ShowString(0, 6, "                ");
                } else if (g_dcir_state == 3) {
                    Smart_OLED_ShowString(0, 2, "Test Complete:  ");
                    if (g_dcir_res_mohm >= 9999.0f) {
                        Smart_OLED_ShowString(0, 4, "No Load/Battery!");
                    } else {
                        snprintf(buf, sizeof(buf), "Res: %4d mOhm ", (int)g_dcir_res_mohm);
                        Smart_OLED_ShowString(0, 4, buf);
                    }
                    Smart_OLED_ShowString(0, 6, "Press to Restart");
                }
            }
        }
        
        delay_ms(10);
    }
}
