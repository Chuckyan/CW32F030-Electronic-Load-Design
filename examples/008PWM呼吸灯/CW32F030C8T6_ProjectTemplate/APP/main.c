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

void GTIM1_PWM_Init(void);
void LED_PWM(void);

int32_t main(void)
{
	board_init();	// 开发板初始化
	
	uart1_init(115200);	// 串口1波特率115200
	
	GTIM1_PWM_Init();

	while(1)
	{
		LED_PWM();
	}
}


/******************************************************************
 * 函 数 名 称：GTIM1_PWM_Init
 * 函 数 说 明：GTIM1定时器通道3PWM初始化
 * 函 数 形 参：无
 * 函 数 返 回：无
 * 作       者：LC
 * 备       注：无
******************************************************************/
void GTIM1_PWM_Init(void)
{
	/*********** GPIO配置 ***********/
	
	__RCC_GPIOB_CLK_ENABLE(); 					// 使能GPIO时钟
	
	GPIO_InitTypeDef	GPIO_InitStruct; 		// GPIO初始化结构体
	
    GPIO_InitStruct.Pins = GPIO_PIN_0;			// GPIO引脚
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;	// 推挽输出
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;	// 输出速度高
	
	PB00_AFx_GTIM1CH3();						// 使用复用功能，复用为通用定时器1通道3
	
    GPIO_Init(CW_GPIOB, &GPIO_InitStruct);		// 初始化
	
	
	/*********** GTIM1配置 ***********/
	
	GTIM_InitTypeDef GTIM_InitStruct;  // 通用定时器初始化结构体
	
    __RCC_GTIM1_CLK_ENABLE();		   // 使能通用定时器1时钟
	
    GTIM_InitStruct.Mode = GTIM_MODE_TIME;				 // 定时器模式
    GTIM_InitStruct.OneShotMode = GTIM_COUNT_CONTINUE;	 // 连续计数模式
    GTIM_InitStruct.Prescaler = GTIM_PRESCALER_DIV64;    // DCLK = PCLK / 64 = 64MHz/64 = 1MHz
    GTIM_InitStruct.ReloadValue = 5000;	 			 	 // 重装载值设置
    GTIM_InitStruct.ToggleOutState = DISABLE;			 // 输出翻转功能
    GTIM_TimeBaseInit(CW_GTIM1, &GTIM_InitStruct);		 // 初始化
	
    GTIM_OCInit(CW_GTIM1, GTIM_CHANNEL3, GTIM_OC_OUTPUT_PWM_HIGH); // 配置输出比较通道3为PWM模式

    GTIM_Cmd(CW_GTIM1, ENABLE);     // 使能定时器
	
}

void LED_PWM(void)
{
	static uint8_t Dir = 1;    		// 计数方向 1增加，0 减少
	static uint32_t PosWidth = 0;      // 正脉宽，单位us
	
	static uint16_t TimeCnt = 0;		// 周期
	
	if (TimeCnt++ >= 100)
	{
		TimeCnt = 0;
		if (Dir)
		{
			PosWidth += 5;
		}
		else
		{
			PosWidth -= 5;
		}
		
		if (PosWidth >= 5000)
		{
			Dir = 0;
		}
		if (0 == PosWidth)
		{
			Dir = 1;
		}
		GTIM_SetCompare3(CW_GTIM1, PosWidth);
		
		delay_ms(1);
	}	
}

