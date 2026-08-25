# CW32 标准固件库 (SPL) 核心参考

CW32 官方提供了类似早期 STM32 标准外设库（Standard Peripheral Library）风格的底层库，但**宏定义与结构体名称有明显差异**。这是AI在生成代码时最容易出现幻觉的地方。

以下是开发中最常用的结构体与库函数摘要，供生成代码时参考。

## 1. 寄存器映射指针 (Peripheral Pointers)
所有CW32的外设寄存器结构体指针，均以 `CW_` 开头：
- GPIO: `CW_GPIOA`, `CW_GPIOB`, `CW_GPIOC`, `CW_GPIOF`
- 定时器: `CW_ATIM`, `CW_GTIM1`, `CW_GTIM2`, `CW_GTIM3`, `CW_GTIM4`, `CW_BTIM1`...
- ADC: `CW_ADC`
- I2C: `CW_I2C1`, `CW_I2C2`
- UART: `CW_UART1`, `CW_UART2`, `CW_UART3`

*反面教材 (STM32风格，必须避免)*: `GPIOA`, `TIM1`, `ADC1`, `I2C1`

## 2. GPIO 库 (cw32f030_gpio.h)

### 初始化结构体 `GPIO_InitTypeDef`
```c
typedef struct
{
    uint32_t Pins;      /*!< GPIO引脚掩码，如 GPIO_PIN_8 */
    uint32_t Mode;      /*!< 模式设置：GPIO_MODE_INPUT, GPIO_MODE_OUTPUT_PP, GPIO_MODE_OUTPUT_OD 等 */
    uint32_t IT;        /*!< 中断配置：GPIO_IT_NONE, GPIO_IT_RISING 等 */
} GPIO_InitTypeDef;
```

**关键常量**：
- **引脚**：`GPIO_PIN_0` 到 `GPIO_PIN_15`, `GPIO_PIN_ALL`
- **模式**：
  - `GPIO_MODE_INPUT` (输入, 无上下拉需结合PUPDR设置)
  - `GPIO_MODE_INPUT_PULLUP` (输入上拉)
  - `GPIO_MODE_INPUT_PULLDOWN` (输入下拉)
  - `GPIO_MODE_OUTPUT_PP` (推挽输出)
  - `GPIO_MODE_OUTPUT_OD` (开漏输出)
  - `GPIO_MODE_ANALOG` (模拟输入)

### 常用函数
```c
// 初始化
void GPIO_Init(GPIO_TypeDef *GPIOx, GPIO_InitTypeDef *GPIO_Init);
// 电平操作
void GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pins, GPIO_PinState PinState);
void GPIO_TogglePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pins);
// 复用功能 (AF) 配置
void GPIO_AfBind(uint32_t GPIOx, uint16_t GPIO_Pins, uint32_t GPIO_AFx);
```
*(注意：AF配置通常使用专门的宏，如 `PA08_AFx_ATIM_CH1A`，而非 `GPIO_AF_1` 这种通用数字)*

## 3. 时钟与复位系统 (cw32f030_rcc.h)

### 外设时钟使能宏
**必须**使用以下宏来开启外设时钟（位于 `system_cw32f030.h` 或直接使用RCC函数）：
- GPIO时钟：`__RCC_GPIOA_CLK_ENABLE()`, `__RCC_GPIOB_CLK_ENABLE()`
- 定时器时钟：`__RCC_ATIM_CLK_ENABLE()`, `__RCC_GTIM3_CLK_ENABLE()`
- ADC时钟：`__RCC_ADC_CLK_ENABLE()`

### 核心时钟配置函数
```c
void RCC_HSE_Enable(uint32_t Mode, uint32_t Freq, uint32_t Driver, uint32_t Flt);
void RCC_PLL_Enable(uint32_t PLLSource, uint32_t Freq, uint32_t Multiplier);
void RCC_SysClk_Switch(uint32_t SysClkSrc);
void RCC_SystemCoreClockUpdate(uint32_t SystemCoreClock); // 切换时钟后必须调用
```

## 4. 定时器 (ATIM / GTIM / BTIM)
CW32的定时器按功能分级，不采用TIM1/TIM2命名：
- **ATIM** (Advanced Timer)：功能最强大，带死区控制，适用于电机控制。
- **GTIM** (General Timer)：通用定时器，带PWM捕获/比较。
- **BTIM** (Basic Timer)：基本定时器，常用于提供Tick或简单延时。

### 结构体与初始化 (以GTIM为例)
```c
typedef struct {
    uint32_t Mode;         // GTIM_MODE_TIME, GTIM_MODE_COUNTER 等
    uint32_t Prescaler;    // 预分频器值 GTIM_PRESCALER_DIV1 ~ DIV32768
    uint32_t ReloadValue;  // 重装载值
    uint32_t ToggleOut;    // 翻转输出使能
} GTIM_InitTypeDef;

void GTIM_TimeBaseInit(GTIM_TypeDef *GTIMx, GTIM_InitTypeDef *GTIM_InitStruct);
void GTIM_Cmd(GTIM_TypeDef *GTIMx, FunctionalState NewState);
```

## 给AI的提示 (Prompt Strategy)
当你被要求为一个新的外设编写初始化代码时：
1. 检查对应的外设指针是否正确使用了 `CW_` 前缀。
2. 检查引脚模式是否使用了 `GPIO_MODE_OUTPUT_PP` 而非 `GPIO_Mode_Out_PP` (STM32旧版库风格)。
3. 对于引脚复用，务必去查询 `01_Registers_and_Memory.md` 或直接调用 `GPIO_AfBind` 配合数据手册中的枚举，切勿虚构复用编号。
