/*
 * 立创开发板软硬件资料与相关扩展板软硬件资料官网全部开源
 * 开发板官网：www.lckfb.com
 * 技术支持常驻论坛，任何技术问题欢迎随时交流学习
 * 立创论坛：https://oshwhub.com/forum
 * 关注bilibili账号：【立创开发板】，掌握我们的最新动态！
 * 不靠卖板赚钱，以培养中国工程师为己任
 * Change Logs:
 * Date           Author       Notes
 * 2024-06-14     LCKFB-LP    first version
 */
#include "board.h"
#include "stdio.h"
#include "bsp_uart.h"


void ADC_Config(void);
uint32_t Get_Adc_Average(uint8_t times);


int32_t main(void)
{
	board_init();		// 开发板初始化
	uart1_init(115200);	// 串口1波特率115200
	
	ADC_Config();		// ADC初始化

	while(1)
	{
		printf("Value = %d\r\n",Get_Adc_Average(10));
		
		delay_ms(1000);
	}
}

/**********************************************************
 * 函 数 名 称：ADC_Config
 * 函 数 功 能：初始化ADC配置
 * 传 入 参 数：无
 * 函 数 返 回：无
 * 作       者：LCKFB
 * 备       注：
**********************************************************/
void ADC_Config(void)
{
	
	/* GPIO配置 */
	
	__RCC_GPIOA_CLK_ENABLE(); // 开启GPIOA时钟
	
	__RCC_ADC_CLK_ENABLE();	  // 开启ADC时钟
	
	PA05_ANALOG_ENABLE();	  // PA05设定为模拟输入
	
	/* ADC配置 */
	
	ADC_InitTypeDef ADC_InitStructure;			// ADC初始化结构体
    ADC_WdtTypeDef ADC_WdtStructure;			// ADC看门狗结构体
    ADC_SingleChTypeDef ADC_SingleChStructure;	// ADC单通道转换结构体
	
	// 配置ADC初始化结构体
	ADC_InitStructure.ADC_OpMode = ADC_SingleChOneMode;  //单通道单次转换模式
    ADC_InitStructure.ADC_ClkDiv = ADC_Clk_Div4; 		 // 时钟频率 = PCLK / 4 = 64MHz / 4 = 16MHz
    ADC_InitStructure.ADC_SampleTime = ADC_SampTime5Clk; //5个ADC时钟周期
    ADC_InitStructure.ADC_VrefSel = ADC_Vref_VDDA; 		 //VDDA参考电压
    ADC_InitStructure.ADC_InBufEn = ADC_BufDisable; 	 //关闭跟随器
    ADC_InitStructure.ADC_TsEn = ADC_TsDisable; 		 //关闭内置温度传感器
    ADC_InitStructure.ADC_DMAEn = ADC_DmaDisable; 		 //不触发DMA
    ADC_InitStructure.ADC_Align = ADC_AlignRight; 		 //ADC转换结果右对齐
    ADC_InitStructure.ADC_AccEn = ADC_AccDisable; 		 //转换结果累加不使能
	
	//ADC模拟看门狗通道初始化
    ADC_WdtInit(&ADC_WdtStructure);
	
	//配置单通道转换模式
    ADC_SingleChStructure.ADC_DiscardEn = ADC_DiscardNull;		// 单通道ADC转换结果溢出保存
    ADC_SingleChStructure.ADC_Chmux = ADC_ExInputCH5;    		// 选择ADC转换通道，AIN5:PA05
    ADC_SingleChStructure.ADC_InitStruct = ADC_InitStructure;	// ADC初始化结构体
    ADC_SingleChStructure.ADC_WdtStruct = ADC_WdtStructure;		// ADC看门狗结构体
	
	ADC_SingleChOneModeCfg(&ADC_SingleChStructure);		// 初始化配置
	
    ADC_Enable(); //ADC使能
}

/**********************************************************
 * 函 数 名 称：ADC_GET
 * 函 数 功 能：读取一次ADC值
 * 传 入 参 数：无
 * 函 数 返 回：测量到的值
 * 作       者：LCKFB
 * 备       注：
**********************************************************/
uint32_t ADC_GET(void)
{
	ADC_SoftwareStartConvCmd(ENABLE);    //启动ADC转换
	
	uint32_t adcValue = ADC_GetConversionValue(); // 获取数据
	
	return adcValue;
}

 /**********************************************************
 * 函 数 名 称：Get_Adc_Average
 * 函 数 功 能：计算得出某个通道给定次数采样的平均值 
 * 传 入 参 数：times：采集次数
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：
**********************************************************/
uint32_t Get_Adc_Average(uint8_t times)
{
    uint32_t value = 0;
    uint8_t t;
    
    for(t=0;t<times;t++)
    {
		uint32_t temp = ADC_GET(); // 读取ADC的值
        if(temp == 0)			   // 如果值是0，则读取失败，times-1。
		{
			times--;
			continue;
		}
		value += temp;			   // 累加数据 
        delay_ms(5);
    }
    return value/times;			   // 平均
}

