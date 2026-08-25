# CW32F030 电子负载固件烧录与刷机全流程指南

本指南详细介绍了如何为 **CW32F030C8T6 多功能电子负载** 烧录编译生成的固件（`.hex` 文件），包含三种常用的刷机方法以及常见报错排查。

---

## 📦 固件文件路径

编译成功后，生成的固件位于工程中的如下路径：
```
firmware/Project/MDK/Objects/Project.hex
```

---

## 🛠️ 刷机方法一：使用 DAP-Link / ST-Link / J-Link (SWD 调试器烧录，最推荐)

SWD（Serial Wire Debug）是 ARM 芯片最常用、速度最快且支持断点调试的烧录方式。

### 1. 硬件引脚连接

| 调试器引脚 | CW32 目标板引脚 | 说明 |
| :--- | :--- | :--- |
| **3V3 / VCC** | 3.3V (VCC) | 供电引脚 (若目标板已由 Type-C 独立供电可不接 3V3) |
| **GND** | GND | 必须共地 |
| **SWDIO** | PA13 (SWDIO) | 数据线 |
| **SWCLK** | PA14 (SWCLK) | 时钟线 |
| **RST / NRST** | RST (可选) | 复位线 (通常可不接) |

> ⚠️ **注意**：烧录时请确保电子负载的外部大功率输入端处于断开状态，仅保留 MCU 系统供电。

### 2. 使用 Keil MDK 一键烧录

1. 用 Keil MDK 5 打开工程文件：`firmware/Project/MDK/Project.uvprojx`。
2. 点击菜单栏工具图标 `Options for Target (Alt + F7)` ➔ 切换到 **Debug** 选项卡。
3. 在下拉列表中选择你的调试器（如 `CMSIS-DAP Debugger`、`ST-Link Debugger` 或 `J-LINK / J-TRACE Cortex`）。
4. 点击旁边的 **Settings** 按钮：
   - 在 **SW Device** 列表中应当能扫描到一串芯片 ID（如 `0x0BB11477` ARM CoreSight SW-DP）。
   - 切换到 **Flash Download** 选项卡，确保勾选了 `Reset and Run`（烧录完成后自动复位运行）。
   - 确保 Programming Algorithm 列表中包含 `CW32F030 64kB Flash` 算法。
5. 点击快捷工具栏的 **Download 按钮 (快捷键 F8)** 开始烧录。
6. 观察底部 Build 窗口输出：
   ```
   Erase Done.
   Programming Done.
   Verify OK.
   Application running ...
   ```
   屏幕立即点亮显示 `ELECTRONIC LOAD`，刷机成功！

### 3. 使用 PyOCD 命令行烧录（无 Keil 环境）

如果您的电脑安装了 Python 环境，可以直接使用通用的开源 PyOCD 工具：

```bash
# 1. 安装 PyOCD
pip install pyocd

# 2. 一键擦除并烧录固件
pyocd flash -t cortex_m firmware/Project/MDK/Objects/Project.hex
```

---

## 🔌 刷机方法二：使用官方 CW32 串口 ISP 工具 (免专用调试器)

如果您手头只有普通的 USB 转串口模块（如 CH340、CP2102、FT232 等），可以使用 CW32 芯片内置的 ROM Bootloader 进行串口下载。

### 1. 硬件引脚连接

| USB 串口模块 | CW32 目标板引脚 | 说明 |
| :--- | :--- | :--- |
| **TXD** | PA10 (UART1_RX) | 串口接收 |
| **RXD** | PA09 (UART1_TX) | 串口发送 |
| **GND** | GND | 共地 |
| **3V3 / 5V** | 3.3V / 5V | 供电 |
| **BOOT0 开关** | **拉高接 3.3V** | **关键：进入 Bootloader 模式** |

### 2. 操作步骤

1. 将开发板的 **BOOT0 引脚跳线接到 3.3V**。
2. 将 USB 串口插入电脑，按一下目标板的复位键 (Reset) 或重新插拔供电，使芯片进入 Bootloader 状态。
3. 打开武汉芯源官方提供的 **《CW32 ISP Programmer》** 上位机软件。
4. 选择对应的 COM 端口号，波特率通常选择 `115200`。
5. 点击 **连接 (Connect)**，软件若提示连接成功并识别到芯片型号 `CW32F030C8`。
6. 在“固件路径”中载入 `firmware/Project/MDK/Objects/Project.hex`。
7. 勾选“下载后校验”与“编程Flash”，点击 **开始编程 (Download)**。
8. 烧录完成后，**将 BOOT0 引脚跳线重新拨回 GND**，按一次 Reset 复位键，电子负载即可正常启动运行！

---

## ⚡ 刷机方法三：使用 J-Flash / J-Flash Lite

对于拥有 J-Link 仿真器的开发者：

1. 打开 **J-Flash Lite**。
2. Device 选择 `CW32F030C8`（若 J-Link 设备库未包含 CW32，可直接选择通用内核 `Cortex-M0+`）。
3. Target Interface 选择 `SWD`，Speed 选择 `4000 kHz`。
4. Data File 浏览载入 `Project.hex`。
5. 点击 **Program Device**，约 1~2 秒即可完成烧录。

---

## ❓ 常见刷机故障与排错指南

### Q1：Keil 提示 `Cannot access target` 或 `No target connected`
- **检查接线**：确认 SWDIO 和 SWCLK 没有反接，GND 是否可靠连接。
- **检查供电**：用万用表量取目标板 3.3V 引脚，电压应在 3.1V~3.5V 之间。
- **SWD 锁死恢复**：如果在上一版代码中误将 PA13/PA14 配置为通用 GPIO 输出，SWD 调试接口将被关闭。
  - **解决方法**：在 Keil 点击 Download 的前 0.1 秒，手动按住目标板的 Reset 按键，点击 Download 后立即松开 Reset（即 Connect Under Reset 技巧）。

### Q2：烧录后屏幕无显示 / 屏幕全黑
1. **检查 I2C 地址**：我们的 OLED 默认 I2C 地址为 `0x78`（从机地址 `0x3C`），请确认屏幕背面跳阻是否为 0x78。
2. **执行恢复出厂设置**：按住旋转编码器按键不松开，给电子负载断电并重新上电，屏幕若弹出 `Factory Reset` 说明 MCU 正常工作，底层 Flash 参数已自动初始化。

### Q3：编译报 `_close`, `_fstat`, `_getpid` 等警告
- **说明**：这是 GCC 链接标准 C 库（`nano.specs`）时的通用虚函数弱符号提示，并不影响固件生成。只要编译末尾输出 `Build Successful` 且生成了 `Project.hex`，固件完全有效可用。
