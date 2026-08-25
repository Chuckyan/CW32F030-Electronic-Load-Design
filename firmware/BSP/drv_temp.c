#include "drv_temp.h"
#include "cw32f030_adc.h"
#include "cw32f030_rcc.h"

void MCU_Temp_Init(void)
{
    // 1. 开启 ADC 外设时钟
    __RCC_ADC_CLK_ENABLE();
    
    // 2. 必须先开启内部温度传感器使能
    ADC_SetTs(ADC_TsEnable);
    
    // 3. 配置 ADC 基础参数
    ADC_InitTypeDef ADC_InitStruct;
    ADC_StructInit(&ADC_InitStruct);
    ADC_InitStruct.ADC_VrefSel = ADC_Vref_BGR2p5; // 温度传感器必须使用 1.5V 或 2.5V 内部基准
    ADC_InitStruct.ADC_ClkDiv = ADC_Clk_Div4;     // ADC 时钟 = 64MHz / 4 = 16MHz
    ADC_InitStruct.ADC_SampleTime = ADC_SampTime10Clk; // 给定足够的采样时间
    ADC_InitStruct.ADC_InBufEn = ADC_BufEnable;   // 使用 BGR 必须开启缓冲
    ADC_InitStruct.ADC_TsEn = ADC_TsEnable;       // 开启 Ts
    
    // 4. 配置为单通道单次转换模式 (连接到通道14)
    ADC_SingleChTypeDef ADC_SingleChStruct;
    ADC_SingleChStruct.ADC_Chmux = ADC_TsInput; // 也就是 0x0E (通道14)
    ADC_SingleChStruct.ADC_DiscardEn = ADC_DiscardNull;
    ADC_SingleChStruct.ADC_InitStruct = ADC_InitStruct;
    ADC_SingleChStruct.ADC_WdtStruct.ADC_WdtAll = ADC_WdtDisable;
    
    ADC_SingleChOneModeCfg(&ADC_SingleChStruct);
    
    // 5. 使能 ADC
    ADC_Enable();
}

float MCU_GetTemp(void)
{
    float temp = 0.0f;
    
    // 启动 ADC 转换
    ADC_SoftwareStartConvCmd(ENABLE);
    
    // 轮询等待转换完成
    while (ADC_GetITStatus(ADC_IT_EOC) == RESET);
    ADC_ClearITPendingBit(ADC_IT_EOC);
    
    // 使用官方库函数读取转换结果，并根据出厂校准值计算出实际温度
    ADC_GetTsVref2V5(&temp);
    
    return temp;
}
