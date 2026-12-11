# 固件版本：纯 LED 版 / OLED 版

> 2026-12-11 ｜ B 线
> 遥控器固件现在**两条线并行**，各自独立，别拿错。

---

## 1 两个分支

| | 纯 LED 版 | OLED 版 |
|---|---|---|
| 分支 | **`led-slot`**（基于 master V2.1） | `oled` |
| 工作目录 | `E:\Creations\STM32\CarrotCupHandset_led` | `E:\Creations\STM32\CarrotCupHandset_git` |
| 状态显示 | 12 颗 LED | 0.96" OLED 状态页 |
| 调试串口 | **没有**（PA2/PA3 改作槽位灯） | 保留 USART2 |
| 调试方式 | SWD / OpenOCD | 串口 printf |

> 两个工作目录是同一个 git 仓库的两个 worktree，共用 `.git`，但检出不同分支。
> **在错误的分支上烧录 = 一片灯全不亮，或者屏点不亮。**

---

## 2 引脚差异（只列不同的）

| 引脚 | 纯 LED 版 | OLED 版 |
|---|---|---|
| PA2 | **槽位 1 灯** | USART2_TX（调试口） |
| PA3 | **槽位 2 灯** | USART2_RX（调试口） |
| PB0 | 模式灯：待命 | OLED CS2 |
| PB4 | 矩阵列 C2 | 矩阵列 C2（不变） |
| PB7 | 模式灯：调试 | OLED CLK |
| PB8 | 地形灯：平地 | OLED MOS |
| PB9 | 地形灯：颠簸 | OLED DC |
| PB11 | 单控 3 灯 | OLED CS1 |
| PA4 | 单控 2 灯 | 单控 2 灯 + OLED FSO（输入） |

其余（摇杆 PA0/PA1/PA6/PA7、LoRa PA9~PA12/PB10、急停 PA8、矩阵、PC13/PC14/PC15、PA15）两版一致。

---

## 3 槽位灯（纯 LED 版新增）

| 灯 | 引脚 | 点亮条件 |
|---|---|---|
| 槽位 1 | PA2 | `g_handset_state.slot == 0` |
| 槽位 2 | PA3 | `g_handset_state.slot == 1` |

- 电路：`GPIO → 1k → LED 阳极 → 阴极 → GND`，高电平点亮（与其它灯一致）。
- 槽位是**直接切换、不进候选**（V2.1 §五），所以灯只做镜像，不闪。
- 槽位总数 `HANDSET_SLOT_NUM`（config.h，暂定 2）；超过 2 个槽要加灯，得先腾引脚。

**代价（必须记住）：**

- PA2/PA3 原是调试串口，改灯后**不能再接 USB-TTL**——会和灯输出对顶。
- 纯 LED 版 `HANDSET_DEBUG_KEY_PRINT = 0`，所有按键日志 `printf` 不参与编译。
- 调试改用 SWD（`stlink` / OpenOCD）；要看日志就烧 `oled` 分支的固件。

---

## 4 代码里怎么认出这一版

| 位置 | 标记 |
|---|---|
| `handset/config.h` | `#define HANDSET_BOARD_LED_ONLY 1U` |
| `handset/board.h` | 文件头「固件版本区分」段；枚举末尾 `HANDSET_LED_SLOT_1/2` |
| `handset/led_map.c` | 「槽位灯（2 颗，PA2 / PA3）—— 纯 LED 版专用」段 |
| `Core/Src/gpio.c` | PA2/PA3 推挽输出注释 |
| `Core/Src/main.c` | `MX_USART2_UART_Init()` 被注释、启动横幅 printf 去掉 |

---

## 5 编译 / 烧录

一键（编译 + 烧录）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File E:\Creations\STM32\CarrotCupHandset_led\build_flash.ps1
```

只编译不烧：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File E:\Creations\STM32\CarrotCupHandset_led\build_flash.ps1 -NoFlash
```

当前产物：FLASH 22328 B（34.07%），RAM 3312 B（16.17%）。

**烧录前**：先插 USB-C 5V 或电池；**不要**再用 ST-Link 的 3V3/5V 供电（会与板载电源对顶）。
