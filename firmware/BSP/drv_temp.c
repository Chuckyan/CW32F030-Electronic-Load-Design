#include "drv_temp.h"
#include "cw32f030_adc.h"
#include "cw32f030_rcc.h"
#include "cw32f030_gpio.h"
#include <math.h>

static uint8_t ADC_ConvertOnce(uint16_t *out_val)
{
    uint32_t timeout = 10000UL;
    ADC_ClearITPendingBit(ADC_IT_EOC);
    ADC_SoftwareStartConvCmd(ENABLE);
    while (ADC_GetITStatus(ADC_IT_EOC) == RESET) {
        if (--timeout == 0UL) {
            return 0; // 超时保护，避免死锁
        }
    }
    ADC_ClearITPendingBit(ADC_IT_EOC);
    *out_val = ADC_GetConversionValue();
    return 1;
}

void MCU_Temp_Init(void)
{
    __RCC_GPIOA_CLK_ENABLE();
    __RCC_ADC_CLK_ENABLE();

    PA00_ANALOG_ENABLE();
    ADC_SetTs(ADC_TsEnable);

    ADC_InitTypeDef ADC_InitStruct;
    ADC_StructInit(&ADC_InitStruct);
    ADC_InitStruct.ADC_VrefSel = ADC_Vref_VDDA;
    ADC_InitStruct.ADC_ClkDiv = ADC_Clk_Div8; // 64MHz / 8 = 8MHz，提高高阻分压采样精度
    ADC_InitStruct.ADC_SampleTime = ADC_SampTime10Clk;
    ADC_InitStruct.ADC_InBufEn = ADC_BufDisable;
    ADC_InitStruct.ADC_TsEn = ADC_TsEnable;

    ADC_SingleChTypeDef ADC_SingleChStruct;
    ADC_SingleChStruct.ADC_Chmux = ADC_ExInputCH0;
    ADC_SingleChStruct.ADC_DiscardEn = ADC_DiscardNull;
    ADC_SingleChStruct.ADC_InitStruct = ADC_InitStruct;
    ADC_SingleChStruct.ADC_WdtStruct.ADC_WdtAll = ADC_WdtDisable;

    ADC_SingleChOneModeCfg(&ADC_SingleChStruct);
    ADC_Enable();
}

void MCU_Temp_DeInit(void)
{
    ADC_Disable();
    ADC_SetTs(ADC_TsDisable);
    REGBITS_CLR(CW_ADC->CR0, ADC_CR0_BGREN_Msk);
    __RCC_ADC_CLK_DISABLE();
}

float MCU_GetTemp(void)
{
    float temp = 25.0f;
    uint16_t dummy = 0;

    // 切换至内部 2.5V BGR 基准 + 缓冲开启 + 通道 14 (内部温度传感器)
    ADC_InitTypeDef ADC_InitStruct;
    ADC_StructInit(&ADC_InitStruct);
    ADC_InitStruct.ADC_VrefSel = ADC_Vref_BGR2p5;
    ADC_InitStruct.ADC_ClkDiv = ADC_Clk_Div8;
    ADC_InitStruct.ADC_SampleTime = ADC_SampTime10Clk;
    ADC_InitStruct.ADC_InBufEn = ADC_BufEnable;
    ADC_InitStruct.ADC_TsEn = ADC_TsEnable;

    ADC_SingleChTypeDef ADC_SingleChStruct;
    ADC_SingleChStruct.ADC_Chmux = ADC_TsInput;
    ADC_SingleChStruct.ADC_DiscardEn = ADC_DiscardNull;
    ADC_SingleChStruct.ADC_InitStruct = ADC_InitStruct;
    ADC_SingleChStruct.ADC_WdtStruct.ADC_WdtAll = ADC_WdtDisable;
    ADC_SingleChOneModeCfg(&ADC_SingleChStruct);

    // 丢弃切换基准后的首帧，取第二帧稳定值
    ADC_ConvertOnce(&dummy);
    if (ADC_ConvertOnce(&dummy)) {
        ADC_GetTsVref2V5(&temp);
    }
    return temp;
}

float NTC_GetTemp(NTC_Status_t *status)
{
    // 切换至 VDDA 比例基准 + 通道 0 (PA00 NTC)
    ADC_InitTypeDef ADC_InitStruct;
    ADC_StructInit(&ADC_InitStruct);
    ADC_InitStruct.ADC_VrefSel = ADC_Vref_VDDA;
    ADC_InitStruct.ADC_ClkDiv = ADC_Clk_Div8;
    ADC_InitStruct.ADC_SampleTime = ADC_SampTime10Clk;
    ADC_InitStruct.ADC_InBufEn = ADC_BufDisable;
    ADC_InitStruct.ADC_TsEn = ADC_TsEnable;

    ADC_SingleChTypeDef ADC_SingleChStruct;
    ADC_SingleChStruct.ADC_Chmux = ADC_ExInputCH0;
    ADC_SingleChStruct.ADC_DiscardEn = ADC_DiscardNull;
    ADC_SingleChStruct.ADC_InitStruct = ADC_InitStruct;
    ADC_SingleChStruct.ADC_WdtStruct.ADC_WdtAll = ADC_WdtDisable;
    ADC_SingleChOneModeCfg(&ADC_SingleChStruct);

    uint16_t raw = 0;
    ADC_ConvertOnce(&raw); // 丢弃切换通道后的首帧

    uint32_t sum = 0;
    uint8_t valid_cnt = 0;
    for (uint8_t i = 0; i < 4; i++) {
        if (ADC_ConvertOnce(&raw)) {
            sum += raw;
            valid_cnt++;
        }
    }

    if (valid_cnt == 0) {
        if (status) *status = NTC_STATUS_OPEN;
        return MCU_GetTemp();
    }

    float adc_avg = (float)sum / (float)valid_cnt;

    // 断路检测 (> 3980 对应阻值 > 140kΩ，即未接 NTC 探头或温度低于 -28℃)
    if (adc_avg > 3980.0f) {
        if (status) *status = NTC_STATUS_OPEN;
        return MCU_GetTemp();
    }

    // 短路或极端高温 (> 180℃)
    if (adc_avg < 45.0f) {
        if (status) *status = NTC_STATUS_SHORT;
        return 150.0f;
    }

    // 下分压公式: V_pa0 = VDDA * R_ntc / (R_pullup + R_ntc) -> R_ntc = R_pullup * adc / (4095 - adc)
    float r_ntc = NTC_PULLUP_RES_OHM * adc_avg / (4095.0f - adc_avg);

    // B 值公式: 1/T = 1/298.15 + ln(R/R0)/B
    float inv_t = (1.0f / 298.15f) + (logf(r_ntc / NTC_NOMINAL_RES_OHM) / NTC_B_VALUE);
    float temp_c = (1.0f / inv_t) - 273.15f;

    if (status) *status = NTC_STATUS_OK;
    return temp_c;
}
