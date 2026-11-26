#include "bsp_flash.h"
#include "cw32f030_flash.h"
#include "cw32f030_gpio.h"
#include "drv_encoder.h"
#include "drv_ssd1306.h"
#include "bsp_buzzer.h"
#include <string.h>

static void Flash_WritePageSafe(uint8_t page, uint32_t addr, const uint32_t *data_words, uint16_t word_count)
{
    __disable_irq();
    FLASH_UnlockPage(page);
    FLASH_ErasePage(page);
    // 注意：官方库 FLASH_WriteWords 第 3 个参数实为 32位字(Word)个数！
    FLASH_WriteWords(addr, (uint32_t *)data_words, word_count);
    FLASH_LockPage(page);
    __enable_irq();
}

void Curve_Clear(BatCurveRecord_t *curve)
{
    memset(curve, 0, sizeof(BatCurveRecord_t));
    curve->magic = CURVE_MAGIC_WORD;
    curve->sample_interval_s = 1;
}

void Curve_Save(BatCurveRecord_t *curve)
{
    curve->magic = CURVE_MAGIC_WORD;
    uint16_t word_cnt = (uint16_t)((sizeof(BatCurveRecord_t) + 3U) / 4U);
    Flash_WritePageSafe(CURVE_FLASH_PAGE, CURVE_FLASH_ADDR, (const uint32_t *)curve, word_cnt);
}

void Curve_Load(BatCurveRecord_t *curve)
{
    const BatCurveRecord_t *flash_curve = (const BatCurveRecord_t *)CURVE_FLASH_ADDR;
    if (flash_curve->magic == CURVE_MAGIC_WORD &&
        flash_curve->count <= BAT_CURVE_MAX_PTS &&
        flash_curve->sample_interval_s >= 1U) {
        memcpy(curve, flash_curve, sizeof(BatCurveRecord_t));
    } else {
        Curve_Clear(curve);
    }
}

void Params_Save(SysParams_t *params)
{
    params->magic = PARAMS_MAGIC_WORD;
    uint16_t word_cnt = (uint16_t)((sizeof(SysParams_t) + 3U) / 4U);
    Flash_WritePageSafe(PARAMS_FLASH_PAGE, PARAMS_FLASH_ADDR, (const uint32_t *)params, word_cnt);
}

void Params_FactoryReset(SysParams_t *params)
{
    memset(params, 0, sizeof(SysParams_t));
    params->magic = PARAMS_MAGIC_WORD;
    params->set_current = 0.50f;
    params->bat_set_i = 0.50f;
    params->bat_cut_v = 3.00f;
    params->bat_accum_uAs = 0ULL;
    params->bat_accum_uWs = 0ULL;
    params->cp_set_p = 5.0f;
    params->cr_set_r = 10.0f;
    params->dyn_i1 = 0.50f;
    params->dyn_i2 = 2.00f;
    params->dyn_freq = 1;
    params->opp_limit_w = 35.0f;
    params->ovp_limit_v = 50.0f;
    params->ocp_limit_a = 5.2f;
    params->v_cal = 1.000f;
    params->i_cal = 1.000f;
    params->pwm_cal = 1.000f;
    params->buzzer_mode = BUZZER_MODE_ON;
    params->fan_on_temp = 45;
    params->fan_post_cool_s = 0;
    params->otp_temp = 85;
    params->boot_anim_id = 1;
    Params_Save(params);
}

void Params_Init(SysParams_t *params, BatCurveRecord_t *curve)
{
    // 检测编码器按键物理引脚 PB15 是否在开机时持续按住 (低电平有效)
    if (GPIO_ReadPin(CW_GPIOB, GPIO_PIN_15) == GPIO_Pin_RESET) {
        delay_ms(60);
        if (GPIO_ReadPin(CW_GPIOB, GPIO_PIN_15) == GPIO_Pin_RESET) {
            OLED_Clear();
            OLED_FB_Clear();
            OLED_FB_DrawText16(0, 2, "正在恢复出厂设置");
            OLED_FB_DrawText16(0, 4, "请松开编码器旋钮");
            OLED_FB_Flush();
            Buzzer_BeepMode();

            Params_FactoryReset(params);
            if (curve) {
                Curve_Clear(curve);
                Curve_Save(curve);
            }

            while (GPIO_ReadPin(CW_GPIOB, GPIO_PIN_15) == GPIO_Pin_RESET) {
                delay_ms(10);
            }
            delay_ms(60);
            Encoder_GetButton();
            Encoder_GetLongButton();
            OLED_Clear();
            return;
        }
    }

    const SysParams_t *flash_ptr = (const SysParams_t *)PARAMS_FLASH_ADDR;

    if (flash_ptr->magic == PARAMS_MAGIC_WORD) {
        memcpy(params, flash_ptr, sizeof(SysParams_t));

        // 严格安全边界校验
        if (params->opp_limit_w < 5.0f || params->opp_limit_w > 60.0f) params->opp_limit_w = 35.0f;
        if (params->ovp_limit_v < 10.0f || params->ovp_limit_v > 50.0f) params->ovp_limit_v = 50.0f;
        if (params->ocp_limit_a < 0.5f || params->ocp_limit_a > 5.2f) params->ocp_limit_a = 5.2f;
        if (params->v_cal < 0.85f || params->v_cal > 1.15f) params->v_cal = 1.000f;
        if (params->i_cal < 0.85f || params->i_cal > 1.15f) params->i_cal = 1.000f;
        if (params->pwm_cal < 0.85f || params->pwm_cal > 1.15f) params->pwm_cal = 1.000f;
        if (params->buzzer_mode > BUZZER_MODE_OFF) params->buzzer_mode = BUZZER_MODE_ON;
        if (params->fan_on_temp < 30U || params->fan_on_temp > 65U) params->fan_on_temp = 45U;
        if (params->fan_post_cool_s != 0U && params->fan_post_cool_s != 15U &&
            params->fan_post_cool_s != 30U && params->fan_post_cool_s != 60U) {
            params->fan_post_cool_s = 0U;
        }
        if (params->otp_temp < 60U || params->otp_temp > 105U) params->otp_temp = 85U;

        if (params->set_current < 0.0f || params->set_current > 5.0f) params->set_current = 0.50f;
        if (params->bat_set_i < 0.05f || params->bat_set_i > 5.0f) params->bat_set_i = 0.50f;
        if (params->bat_cut_v < 0.5f || params->bat_cut_v > 30.0f) params->bat_cut_v = 3.00f;
        if (params->cp_set_p < 0.1f || params->cp_set_p > params->opp_limit_w) params->cp_set_p = 5.0f;
        if (params->cr_set_r < 0.1f || params->cr_set_r > 99.9f) params->cr_set_r = 10.0f;
        if (params->dyn_i1 < 0.0f || params->dyn_i1 > 5.0f) params->dyn_i1 = 0.50f;
        if (params->dyn_i2 < 0.0f || params->dyn_i2 > 5.0f) params->dyn_i2 = 2.00f;
        if (params->dyn_freq < 1U || params->dyn_freq > 25U) params->dyn_freq = 1U;
        if (params->boot_anim_id < 1U || params->boot_anim_id > 10U) params->boot_anim_id = 1U;
    } else {
        Params_FactoryReset(params);
    }

    if (curve) {
        Curve_Load(curve);
    }
}
