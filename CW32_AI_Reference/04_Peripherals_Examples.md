# CW32 常用外设初始化模板 (Peripherals Examples)

本文件提供 CW32F030 在标准外设库（SPL）下的典型代码框架。AI 在生成代码时，请**严格模仿**以下模板的函数调用顺序和宏定义风格。

## 1. 核心系统时钟初始化 (HSE 8MHz -> 64MHz)
这是基于外部 8MHz 晶振，通过 PLL 倍频到 64MHz 的标准代码：

```c
void SystemClock_Config(void)
{
    // 1. 开启外部高速时钟 HSE
    RCC_HSE_Enable(RCC_HSE_MODE_OSC, 8000000, RCC_HSE_DRIVER_NORMAL, RCC_HSE_FLT_CLOSE);
    
    // 2. 配置 AHB/APB 分频
    RCC_HCLKPRS_Config(RCC_HCLK_DIV1);
    
    // 3. 开启 PLL，源为HSE，倍频8倍 (8M * 8 = 64MHz)
    RCC_PLL_Enable(RCC_PLLSOURCE_HSEOSC, 8000000, RCC_PLL_MUL_8);
    
    // 4. 配置 Flash 访问延迟（64MHz 必须为 Latency_3）
    RCC_AHBPeriphClk_Enable(RCC_AHB_PERIPH_FLASH, ENABLE);
    FLASH_SetLatency(FLASH_Latency_3);
    
    // 5. 切换系统时钟源到 PLL
    RCC_SysClk_Switch(RCC_SYSCLKSRC_PLL);
    
    // 6. 更新核心时钟频率全局变量 (重要！)
    RCC_SystemCoreClockUpdate(64000000);
}
```

## 2. GPIO 输出与输入配置
注意，开启GPIO时钟必须使用 `__RCC_GPIOx_CLK_ENABLE()` 宏。

```c
void GPIO_Configuration(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    // 打开 GPIOA 和 GPIOB 时钟
    __RCC_GPIOA_CLK_ENABLE();
    __RCC_GPIOB_CLK_ENABLE();

    // 配置 PA08 为推挽输出 (例如点亮LED)
    GPIO_InitStruct.Pins = GPIO_PIN_8;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOA, &GPIO_InitStruct);
    
    // 配置 PB15 为上拉输入 (例如按键检测)
    GPIO_InitStruct.Pins = GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT_PULLUP;
    GPIO_Init(CW_GPIOB, &GPIO_InitStruct);
}
```

## 3. 软件 I2C 引脚配置 (开漏输出)
模拟 I2C 时，SCL和SDA应配置为开漏输出。

```c
void SoftI2C_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    __RCC_GPIOB_CLK_ENABLE();

    // PB08(SCL), PB09(SDA)
    GPIO_InitStruct.Pins = GPIO_PIN_8 | GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD; // 开漏输出！
    GPIO_InitStruct.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(CW_GPIOB, &GPIO_InitStruct);
    
    // 初始状态拉高
    GPIO_WritePin(CW_GPIOB, GPIO_PIN_8 | GPIO_PIN_9, GPIO_Pin_SET);
}
```

## 4. GTIM 通用定时器产生 PWM
以 GTIM3 产生 PWM 为例，输出引脚使用复用功能。

```c
void PWM_Init(void)
{
    GTIM_InitTypeDef GTIM_InitStruct;
    
    // 1. 开启时钟
    __RCC_GTIM3_CLK_ENABLE();
    __RCC_GPIOA_CLK_ENABLE();
    
    // 2. 配置引脚复用 (PA11 映射到 GTIM3_CH3)
    // 注意：具体映射宏请查阅数据手册或头文件
    GPIO_AfBind(CW_GPIOA, GPIO_PIN_11, PA11_AFx_GTIM3_CH3);
    
    // 3. 定时器基础配置
    GTIM_InitStruct.Mode = GTIM_MODE_TIME;
    GTIM_InitStruct.Prescaler = GTIM_PRESCALER_DIV64; 
    GTIM_InitStruct.ReloadValue = 999; // 周期 1000
    GTIM_InitStruct.ToggleOutState = DISABLE;
    GTIM_TimeBaseInit(CW_GTIM3, &GTIM_InitStruct);
    
    // 4. 配置 PWM 比较通道 (此处代码仅为示意，实际需调用 GTIM_OCInit 等)
    // ...
    
    // 5. 启动定时器
    GTIM_Cmd(CW_GTIM3, ENABLE);
}
```
