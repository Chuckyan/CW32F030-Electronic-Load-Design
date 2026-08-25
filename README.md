# CW32F030 多功能智能可编程电子负载 (CW32F030 Electronic Load Design)

<div align="center">

[![Build Status](https://img.shields.io/badge/Build-Passing-brightgreen.svg)]()
[![Platform](https://img.shields.io/badge/MCU-CW32F030C8T6%20(64MHz%20Cortex--M0%2B)-blue.svg)]()
[![Display](https://img.shields.io/badge/Display-0.96''%20OLED%20SSD1306-orange.svg)]()
[![ADC](https://img.shields.io/badge/ADC-ADS1115%2016--bit-blueviolet.svg)]()
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

**基于国产武汉芯源半导体 CW32F030C8T6 微控制器的高精度、多模式、准商业级可编程直流电子负载开源项目。**

[功能特性](#-功能特性) • [技术规格](#-技术规格) • [6大工作模式](#-6大工作模式说明) • [硬件架构与引脚定义](#-硬件架构与引脚定义) • [快速构建与编译](#-快速构建与编译) • [固件烧录指南](#-固件烧录指南) • [知识库体系](#-cw32-开发知识库)

</div>

---

## 📖 项目简介

本项目是一款面向电子工程师、电源开发者、电池测试爱好者的高性价比多功能直流电子负载。硬件主控采用国产 **CW32F030C8T6**（ARM Cortex-M0+ 内核，主频高达 64MHz），搭配高精度外部 **ADS1115 16位 ADC** 与精密运放恒流反馈环路，集成了 **CC（恒流）、CP（恒功率）、CR（恒阻）、DYN（动态瞬态测试）、BATT（电池容量/能量放电分容）、DCIR（电池直流内阻脉冲测量）** 六大专业测试模式。

同时具备 **OVP（过压）、OCP（过流）、OPP（过功率）三重硬件级软件实时守护**、智能无级调速 PWM 散热风扇、单片机核心温度监控、掉电参数 Flash 自动记忆以及智能局部刷新（String Diffing）高流畅度 OLED UI。

---

## ✨ 核心特性

- **🚀 64MHz 高性能运算**：充分发挥 CW32F030C8T6 64MHz 高主频优势，实现 100ms 高频 ADC 采样滤波与软闭环调节。
- **🎯 6 大专业工作模式**：
  1. **CC (恒流模式)**：0.00A ~ 5.00A 宽范围设定，步进 0.01A。
  2. **CP (恒功率模式)**：0.1W ~ 60.0W 闭环自动恒功率，步进 0.1W。
  3. **CR (恒阻模式)**：0.1Ω ~ 99.9Ω 模拟真实纯阻负载，步进 0.1Ω。
  4. **DYN (动态瞬态测试)**：0~5A 双电流台阶极速跳变，支持 1~10Hz 方波频率调节，专用于测试电源动态响应与环路稳定性。
  5. **BATT (电池测容分容)**：可设截止电压 (0.50V~30.00V) 与放电电流，实时毫安时 (mAh) 与瓦时 (Wh) 精密微积分，跌破截止电压毫秒级切断。
  6. **DCIR (电池内阻测量)**：0.5A ➔ 2.0A 瞬态电流脉冲测试，自动依据 $\Delta V/\Delta I$ 计算毫欧级电池直流内阻。
- **🛡️ 严密的三重保护机制**：
  - **OVP (过压保护)**：> 50.0V 紧急切断。
  - **OCP (过流保护)**：> 5.2A 紧急切断。
  - **OPP (过功率保护)**：> 60.0W 紧急切断。
  - 触发保护后硬件输出归零，屏幕锁定报警界面，需短按编码器确认复位。
- **💨 智能温控无级静音风扇**：
  - 基于负载实时功耗无级调速（PA11 产生标准 25kHz PC 风扇 PWM）：
    - 功耗 < 2W：风扇停转（0% 静音）。
    - 2W ~ 20W：转速线性由 30% 平滑加速至 100%。
    - 功耗 > 20W：全速 100% 运行，保证 MOSFET 绝不超温。
- **🌡️ MCU 核心温度监控**：
  - 启用 CW32 内部 ADC 通道 14 与出厂内置 2.5V 标定基准，实时在 OLED 状态栏显示芯片内核温度。
- **💾 Flash 掉电记忆 (EEPROM 模拟)**：
  - 采用 Flash 最后一页（Page 127，地址 `0x0000FE00`）。
  - **3秒静默延迟保存**：调节参数后停止动作 3 秒才执行写入，极大保护 Flash 擦写寿命。
  - **上电一键恢复出厂设置**：开机时按住旋转编码器不放，自动擦除 Flash 并重置所有参数。
- **⚡ 软件局部差异刷新 (String Diffing)**：
  - 自主研发的字符差异比对算法，将每帧 I2C 通信量从 1024 字节降至几十字节，CPU 刷新耗时从 15ms 降低至 0.5ms 以下，交互极速跟手。
- **📈 8倍过采样抗抖动滤波**：
  - 针对市售部分 12 位 ADS1015 假冒 16 位 ADS1115 导致的 0.04V 阶梯跳动问题，底层加入连续 8 重采样求均值，强行平滑电压电流读数。

---

## 📊 技术规格

| 参数指标 | 规格范围 | 分辨率 / 精度 | 备注说明 |
| :--- | :--- | :--- | :--- |
| **主控芯片** | CW32F030C8T6 | 64 MHz, 64KB Flash, 8KB RAM | ARM Cortex-M0+ |
| **输入测量电压** | 0.00V ~ 50.00V | 0.01V / 0.1% | 分压比 4.7k / 104.7k |
| **设定放电电流** | 0.00A ~ 5.00A | 0.01A / 0.5% | 50mΩ 低温漂采样电阻 |
| **最大负载功率** | 0.1W ~ 60.0W | 0.1W | 建议加装导热硅脂与大散热片 |
| **恒阻设定范围** | 0.1Ω ~ 99.9Ω | 0.1Ω | 软件闭环 |
| **动态频率范围** | 1 Hz ~ 10 Hz | 1 Hz | 方波瞬态脉冲测试 |
| **电池测容容量** | 0 ~ 99999 mAh | 1 mAh | 时间步长 0.1s 积分 |
| **电池测容能量** | 0.0 ~ 999.9 Wh | 0.1 Wh | 功率时间微分积分 |
| **内阻测试范围** | 0 ~ 9999 mΩ | 1 mΩ | 0.5A ➔ 2.0A 瞬态脉冲 |
| **显示屏幕** | 0.96寸 I2C OLED | 128 x 64 像素 | SSD1306 驱动 |
| **风扇控制接口** | 12V 4-Pin PWM | 25 kHz 频率 | 30%~100% 线性无级调速 |

---

## 🎛️ 6大工作模式说明

所有工作模式下，**长按旋转编码器 1 秒以上** 即可在 6 大模式之间循环切换：
$$\text{CC} \longrightarrow \text{CP} \longrightarrow \text{CR} \longrightarrow \text{DYN} \longrightarrow \text{BATT} \longrightarrow \text{DCIR}$$

```
+-------------------------------------------------------------------------+
|                               模式切换流程                               |
|                                                                         |
|  [CC 恒流] ---> [CP 恒功率] ---> [CR 恒阻] ---> [DYN 动态] ---> [BATT 分容] |
|     ^                                                                |  |
|     +----------------------- [DCIR 内阻] <---------------------------+  |
+-------------------------------------------------------------------------+
```

### 1. CC 恒流模式 (Constant Current)
- **第一行**：`CC[ON]  100% 32C`（工作状态、风扇占空比、MCU 温度）
- **第二行**：`Set I: 1.50 A`（设定电流）
- **第三行**：`Vol:   12.50 V`（实时电压）
- **第四行**：`Cur: 1.50A 18.8W`（实时电流与实时功率）
- **操作**：旋转旋钮直接以 0.01A 步进调节；短按旋钮直接开启 / 关闭输出。

### 2. CP 恒功率模式 (Constant Power)
- **第一行**：`CP[ON]   50% 30C`
- **第二行**：`Set P: 15.0 W`（设定功率，0.1W 步进）
- **操作**：旋转调节目标功率，短按开关输出。系统每 100ms 自动根据测得电压计算 $I = P/U$ 动态调整 PWM。

### 3. CR 恒阻模式 (Constant Resistance)
- **第一行**：`CR[ON]   30% 28C`
- **第二行**：`Set R: 10.0 Ohm`（设定模拟等效电阻）
- **操作**：旋转调节目标阻值，短按开关输出。系统每 100ms 自动计算 $I = U/R$ 模拟纯阻特性。

### 4. DYN 动态瞬态测试模式 (Dynamic Load)
- **第一行**：`DYN[RUN]    33C`
- **第二行**：`>I1: 0.5A`（低阶电流）
- **第三行**：` I2: 2.0A`（高阶电流）
- **第四行**：` Freq: 5Hz` 或 `>[ START ]`
- **操作**：短按在 `I1`、`I2`、`Freq`、`[START]` 之间切换光标；在数值项旋转修改；光标移至 `[START]` 短按启动方波脉冲拉载。

### 5. BATT 电池测容分容模式 (Battery Test)
- **第一行**：`BATT[RUN]   34C`（测试中）或 `BATT[END]   29C`（测试截止）
- **第二行**：`>I-SET: 1.0 A`（放电电流）
- **第三行**：` V-CUT: 3.00 V`（截止保护电压）
- **第四行**：`m: 2450 W: 8.9`（累计放电容量 mAh，累计放电能量 Wh）
- **操作**：设置好放电电流与截止电压后，移至 `[START]` 开始放电。一旦电压低于 `V-CUT`，瞬间切断并显示 `[END]`，锁定记录容量。

### 6. DCIR 电池直流内阻测试模式 (DC Internal Resistance)
- **界面**：显示 `Press to start`
- **操作**：接上待测电池，短按旋钮，系统自动施加 0.5A 预载（1秒）测量 $V_1$，随后施加 2.0A 瞬态脉冲（100毫秒）测量 $V_2$，立即关断输出并精准计算显示：
  $$\text{Res: } 45 \text{ mOhm}$$

---

## 🔌 硬件架构与引脚定义

### 系统硬件连接拓扑图

```
                +-------------------+
                |    CW32F030C8T6   |
                |   64MHz 主控 MCU   |
                +---+---+---+---+---+
                    |   |   |   |
     +--------------+   |   |   +--------------------+
     | PWM (PA08)       |   |      Fan PWM (PA11)    |
     v                  |   v                        v
+------------+          | +---------------+    +------------+
| RC低通滤波  |          | | I2C2 (PB10/11)|    | 12V 4-Pin  |
+-----+------+          | +-------+-------+    | PWM 散热风扇|
      |                 |         v            +------------+
      v (V_ref)         |   +-----------+
+------------+          |   | 0.96 OLED |
| LM358 运放 |          |   |  SSD1306  |
| 恒流控制环路|          |   +-----------+
+-----+------+          |
      |                 | I2C1 (PB08/09)
      v                 v
+------------+    +-----------+
| MOSFET 功率 |<---|  ADS1115  | (通道0: 50mΩ 电流采样)
| 功率管 H40N25|--->| 16位 ADC  | (通道2: 4.7k/100k 电压采样)
+------------+    +-----------+
```

### MCU 关键引脚分配表

| 引脚编号 | 引脚名称 | 硬件外设 / 复用功能 | 外部连接电路与作用 |
| :--- | :--- | :--- | :--- |
| **PA08** | ATIM_CH1A | 高级定时器 ATIM PWM 输出 | 输出高频 PWM 经 RC 滤波产生 $V_{ref}$ 基准电压送入运放 |
| **PA11** | GTIM3_CH3 | 通用定时器 GTIM3 25kHz PWM | 驱动 12V 4针风扇 PWM 调速脚 |
| **PB08** | GPIO / I2C1_SCL | 软件/硬件 I2C1 SCL | 连接 ADS1115 16位 ADC 时钟线 |
| **PB09** | GPIO / I2C1_SDA | 软件/硬件 I2C1 SDA | 连接 ADS1115 16位 ADC 数据线 |
| **PB10** | GPIO / I2C2_SCL | 软件/硬件 I2C2 SCL | 连接 0.96寸 OLED 显示屏 SCL |
| **PB11** | GPIO / I2C2_SDA | 软件/硬件 I2C2 SDA | 连接 0.96寸 OLED 显示屏 SDA |
| **PB13** | GPIO_Input | 外部输入（上拉） | EC11 旋转编码器 A 相 |
| **PB14** | GPIO_Input | 外部输入（上拉） | EC11 旋转编码器 B 相 |
| **PB15** | GPIO_Input | 外部输入（上拉） | EC11 旋转编码器 按键 (SW) |

---

## 🛠️ 快速构建与编译

本项目提供 **PowerShell 自动化极速构建脚本**（基于 ARM GNU Toolchain）和 **Keil MDK 5 工程** 两种编译方式。

### 方式 1：PowerShell 命令行一键编译（推荐）

1. **环境准备**：
   - 安装 [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)（`arm-none-eabi-gcc`）并添加到系统环境变量 `PATH`。
2. **执行编译**：
   在项目根目录下打开 PowerShell 执行：
   ```powershell
   .\build.ps1
   ```
3. **编译输出**：
   脚本会自动编译所有源码并链接生成：
   - ELF 目标文件：`firmware\Project\Project.elf`
   - MAP 映射文件：`firmware\Project\Project.map`
   - HEX 烧录固件：`firmware\Project\MDK\Objects\Project.hex`

### 方式 2：Keil MDK 5 编译

1. 安装 Keil MDK 5 (uVision5)。
2. 安装武汉芯源官方提供的 **CW32F030 DFP Device Family Pack** 支持包。
3. 双击打开 `firmware\Project\MDK\Project.uvprojx`。
4. 点击 `Rebuild All (F7)` 即可完成全量构建。

---

## 🚀 固件烧录指南

编译生成的最终固件位于：
👉 **`firmware\Project\MDK\Objects\Project.hex`**

### 1. 使用 DAP-Link / ST-Link / J-Link (SWD 模式)
- **接线说明**：
  - `SWDIO` ➔ 目标板 SWDIO
  - `SWCLK` ➔ 目标板 SWCLK
  - `GND`   ➔ 目标板 GND
  - `3V3`   ➔ 目标板 3.3V
- **烧录工具**：
  - 可直接在 Keil MDK 中点击 `Download (F8)`。
  - 或使用 OpenOCD / PyOCD 命令行：
    ```bash
    pyocd flash -t cw32f030c8 firmware/Project/MDK/Objects/Project.hex
    ```

### 2. 使用官方 CW32 串口 ISP 工具 (UART Bootloader)
- **接线说明**：
  - USB 转串口模块 TX ➔ MCU PA10 (RX)
  - USB 转串口模块 RX ➔ MCU PA09 (TX)
  - 目标板 BOOT0 引脚拉高接 3.3V，复位 MCU 进入 Bootloader。
- **烧录**：
  - 打开官方《CW32 ISP Programmer》软件，选择对应的 COM 口与 `Project.hex`，点击下载。下载完成后将 BOOT0 拉回 GND 重新上电即可。

详细的刷机踩坑排错说明请参阅 [FLASHING_GUIDE.md](FLASHING_GUIDE.md)。

---

## 📚 CW32 开发知识库

为了便于后期开发者与 AI 助手无障碍协作更新本项目，我们在 `CW32_AI_Reference/` 目录下建立了完整的知识库体系：

- [00_Index.md](CW32_AI_Reference/00_Index.md) - 知识库索引与速查导引
- [01_Registers_and_Memory.md](CW32_AI_Reference/01_Registers_and_Memory.md) - CW32 内存映射与核心寄存器解析
- [02_Firmware_Libraries.md](CW32_AI_Reference/02_Firmware_Libraries.md) - CW32 标准固件库与 STM32 异同避坑指南
- [03_Compilation_and_Build.md](CW32_AI_Reference/03_Compilation_and_Build.md) - 编译构建、`.rodata` 段刷新陷阱与屏幕性能极限分析
- [04_Peripherals_Examples.md](CW32_AI_Reference/04_Peripherals_Examples.md) - GPIO/PWM/ADC/I2C/Flash 外设驱动模板代码
- [05_OpenSource_Projects.md](CW32_AI_Reference/05_OpenSource_Projects.md) - 社区优秀开源案例与工程借鉴

---

## 📁 目录结构

```
CW32F030-Electronic-Load-Design/
├── CW32_AI_Reference/          # CW32 专属开发知识库 (AI与开发者指南)
│   ├── 00_Index.md
│   ├── 01_Registers_and_Memory.md
│   ├── 02_Firmware_Libraries.md
│   ├── 03_Compilation_and_Build.md
│   ├── 04_Peripherals_Examples.md
│   └── 05_OpenSource_Projects.md
├── firmware/                   # 嵌入式底层与应用源码
│   ├── APP/                    # 主应用层逻辑
│   │   └── main.c              # 6大模式状态机与UI渲染核心
│   ├── Board/                  # 板级初始化 (时钟64MHz与SysTick微秒延时)
│   ├── BSP/                    # 硬件板级外设驱动
│   │   ├── bsp_flash.c/.h      # Flash Page 127 模拟 EEPROM 掉电记忆
│   │   ├── bsp_gpio.c/.h       # GPIO 快速配置
│   │   ├── bsp_i2c.c/.h        # 软件 I2C 通信总线
│   │   ├── bsp_pwm.c/.h        # ATIM/GTIM 定时器恒流与风扇调速 PWM
│   │   ├── drv_ads1115.c/.h    # ADS1115 16位高精度 ADC 采集与8重过采样
│   │   ├── drv_encoder.c/.h    # EC11 编码器非阻塞消抖与长按/短按识别
│   │   ├── drv_ssd1306.c/.h    # 0.96寸 OLED 驱动与字模
│   │   └── drv_temp.c/.h       # MCU 内置 ADC 核心温度传感器驱动
│   ├── Libraries/              # CW32F030 官方标准外设库
│   └── Project/                # Keil MDK 与 GCC 链接工程配置
│       ├── cw32f030.ld         # GCC 链接脚本
│       └── MDK/
│           ├── Project.uvprojx # Keil 工程文件
│           └── Objects/
│               └── Project.hex # 编译生成的最终烧录固件
├── build.ps1                   # 极速一键编译 PowerShell 脚本
├── FLASHING_GUIDE.md           # 详细刷机与固件烧录手册
├── LICENSE                     # MIT 开源许可证
└── README.md                   # 项目全景说明文档
```

---

## 🤝 参与贡献与后期改进建议

欢迎提交 Issue 和 Pull Request！后期计划扩展的方向包括：
- [ ] 增加上位机串口通信控制协议（SCPI 兼容指令集）。
- [ ] 引入 USB PD / QC 诱骗协议触发联动测试。
- [ ] 升级 240x240 SPI 彩屏与波形曲线实时绘制。

---

## 📄 开源许可证

本项目基于 [MIT License](LICENSE) 协议开源，欢迎自由用于学习、改造和商业衍生开发。
如果本项目对您的研发或 DIY 有所帮助，请为本项目点一个 ⭐️ **Star**！
