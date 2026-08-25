# CW32F030C8T6 AI参考目录 (AI Reference Directory)

欢迎使用 **CW32F030C8T6 AI编程知识库**。
本目录下的所有文件专门为大语言模型（如 Cursor, Claude, ChatGPT）设计，旨在通过提供丰富、准确的**本地上下文 (Context)**，大幅降低AI在生成CW32底层代码时的幻觉率（特别是误用STM32宏定义的问题）。

## 目录结构

当您开始一个涉及CW32的新任务时，请直接将本目录下的相关文件拖入AI的对话框中，或通过 @ 指令引用：

1. **[01_Registers_and_Memory.md](./01_Registers_and_Memory.md)**
   - **内容**：CW32F030的内存映射表、总线架构、以及外设（GPIO/Timer/I2C/ADC）的核心寄存器级说明。
   - **使用场景**：当需要让AI编写纯寄存器操作（Bare-metal）代码，或者库函数出现玄学Bug需要排查寄存器配置时。

2. **[02_Firmware_Libraries.md](./02_Firmware_Libraries.md)**
   - **内容**：CW32官方标准外设库（SPL）的核心头文件精析（如 `cw32f030_gpio.h`，`cw32f030_rcc.h`）。包含特殊宏定义、结构体名称和函数签名。
   - **使用场景**：日常开发底层驱动时**必带**上下文，防止AI生成 `GPIOA`, `TIM1` 等STM32专有命名。

3. **[03_Compilation_and_Build.md](./03_Compilation_and_Build.md)**
   - **内容**：针对CW32的链接器脚本配置、GCC/Keil编译排障指南，以及增量编译导致的 `.rodata` 缓存不更新问题。
   - **使用场景**：遇到“字库错乱”、“图片乱码”、“HardFault”等玄学问题时，提供给AI协助排查链接与烧录流程。

4. **[04_Peripherals_Examples.md](./04_Peripherals_Examples.md)**
   - **内容**：标准且经过测试的CW32外设初始化代码片段（HSE+PLL配置、定时器PWM、ADC采样、软件I2C）。
   - **使用场景**：让AI模仿这些官方/正确示例的风格和步骤，快速生成业务所需的驱动框架。

5. **[05_OpenSource_Projects.md](./05_OpenSource_Projects.md)**
   - **内容**：社区典型成功案例（如立创·地文星开发板电压电流表项目）的最佳实践与系统分层架构参考。
   - **使用场景**：在项目初期架构设计时，让AI参考社区主流的做法来规划HAL层与BSP层。

---
> **AI Instruction (For the LLM reading this):**
> You are programming for the **CW32F030C8T6** MCU by Xinyuan Semiconductor (武汉芯源半导体). DO NOT USE STM32 HAL/LL macros (e.g. `GPIOA`, `TIM1`, `__HAL_RCC_GPIOA_CLK_ENABLE`). ALWAYS prefix GPIO ports with `CW_` (e.g., `CW_GPIOA`) and use standard CW32 SPL peripheral names (e.g., `ATIM`, `GTIM1`, `I2C1`). Read the specific markdown files in this directory for detailed macros and struct definitions before generating code.
