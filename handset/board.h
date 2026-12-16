/**
 * @file    board.h
 * @brief   引脚映射：矩阵行列、12 颗 LED、双摇杆 ADC 通道。
 * @owner   电控B
 *
 * 依据：协议 V2.1（2026-12-02）+《V2.0 硬件最小改动方案 rev4》§2 引脚账
 *       + 遥控器引脚总表 v1.2（原理图 V1.0，11-18）
 * 改硬件只需要改这一个文件。
 *
 * ================ 固件版本区分（务必看清）================
 * 本文件属于 **纯 LED 版**（分支 led-slot，基于 master 的 V2.1）。
 * OLED 版在另一个分支（oled）上开发，两版**不合并、不互相覆盖**：
 *
 *   纯 LED 版（本分支）   ：12 颗状态灯全驱动 + 2 颗槽位灯（PA2 / PA3）
 *   纯 LED 版占用调试串口 ：PA2/PA3 原本是 USART2（printf），现已改灯，
 *                           本版**不要**再初始化 USART2，见 main.c；
 *                           调试改用 SWD / OpenOCD。
 *   OLED 版（oled 分支）  ：PB0/PB4/PB7/PB8/PB9/PB11 被屏占用，不初始化 LED，
 *                           也**没有**槽位灯（槽位画在屏上）。
 *
 * 在 oled 分支上看到 PA2/PA3 被当灯用 → 说明拿错分支了。
 *
 * ================ V1.7 → V2.0 引脚变化（rev4 §2）================
 *   PA6   高度1 灯  -> 右杆 X（ADC1_IN6）
 *   PA7   载荷灯    -> 右杆 Y（ADC1_IN7）
 *   PA5   高度2 灯  -> 单控 1 灯
 *   PA4   高度3 灯  -> 单控 2 灯
 *   PB11  高度4 灯  -> 单控 3 灯
 *   PC15  高度5 灯  -> 拆，改「快速松爪」独立键
 *   PA15  摇杆按压  -> 取消，改「选下一个槽位」独立键
 *   模式灯 PB0/PB1/PB7、地形灯 PB8/PB9、反馈 PC13、预留 PC14：不动
 * 灯数 13 -> 10。
 *
 * ================ V2.1 追加：2 颗槽位灯（仅纯 LED 版）================
 *   槽位 1 灯 -> PA2（原 USART2_TX）
 *   槽位 2 灯 -> PA3（原 USART2_RX）
 * 来源：交接包 §7 待定项，方案 A —— 牺牲手持调试串口，保住全部现有灯语义。
 * 代价：PA2/PA3 不能再接 USB-TTL（会和灯输出对顶）。
 * 灯数 10 -> 12。
 */

#ifndef HANDSET_BOARD_H
#define HANDSET_BOARD_H

#include "main.h"

/* 面板布局见 docs/手柄PCB_面板布局.jpg；V2.0 面板标注见交接包目录下 V2.0改版_面板标注.png */

/* ===================== 按键矩阵 4x4 =====================
 * 行 R1~R4 = PB12~PB15，列 C1~C4 = PB3~PB6，键号 = 行*4 + 列。
 * （键位语义见 config.h 的 KeyId_e）
 *
 * 无二极管、无外部上拉。PB3/PB4 由 JTAG 复用，靠 SYS→Debug=Serial Wire 释放。
 */
#define HANDSET_ROW_PORT         GPIOB
#define HANDSET_ROW_PINS         { GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_14, GPIO_PIN_15 }
#define HANDSET_COL_PORT         GPIOB
#define HANDSET_COL_PINS         { GPIO_PIN_3, GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6 }

#define HANDSET_ROW_MASK         (GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15)
#define HANDSET_COL_MASK         (GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6)

#define HANDSET_MATRIX_ROWS      4U
#define HANDSET_MATRIX_COLS      4U

/* ===================== LED（12 颗，高电平点亮） =====================
 * GPIO → LED 阳极 → 1k → GND（1k 为改板后取值，见交接包 2.5）
 *
 * 模式：PB0 红(初始/待命) / PB1 绿(比赛) / PB7 蓝(调试)
 * 地形：PB8 平地 / PB9 颠簸
 * 单控：PA5 单控1 / PA4 单控2 / PB11 单控3
 * 槽位：PA2 槽位1 / PA3 槽位2   ← 纯 LED 版新增，占用原调试串口
 * 反馈：PC13    预留：PC14（急停锁存常亮 + 上电自检）
 */
typedef enum
{
    HANDSET_LED_MODE_STANDBY = 0, /* PB0  红：初始/待命 */
    HANDSET_LED_MODE_RACE,        /* PB1  绿：比赛 */
    HANDSET_LED_MODE_DEBUG,       /* PB7  蓝：调试 */
    HANDSET_LED_TERRAIN_FLAT,     /* PB8  平地 */
    HANDSET_LED_TERRAIN_BUMP,     /* PB9  颠簸 */
    HANDSET_LED_SINGLE_1,         /* PA5  单控 1（底座 J1） */
    HANDSET_LED_SINGLE_2,         /* PA4  单控 2（下臂 J2） */
    HANDSET_LED_SINGLE_3,         /* PB11 单控 3（上臂 J3） */
    HANDSET_LED_FEEDBACK,         /* PC13 反馈 */
    HANDSET_LED_RESERVED,         /* PC14 预留（急停锁存常亮 + 上电自检） */
    HANDSET_LED_SLOT_1,           /* PA2  槽位 1（纯 LED 版，原 USART2_TX） */
    HANDSET_LED_SLOT_2,           /* PA3  槽位 2（纯 LED 版，原 USART2_RX） */
    HANDSET_LED_NUM
} HandsetLedId_t;

/** 1 = 低电平点亮（本板为高有效，保持 0） */
#define HANDSET_LED_ACTIVE_LOW   0

/* 亮/灭对应的电平，把极性收在这一处，led.c 里不再出现 #if */
#if (HANDSET_LED_ACTIVE_LOW != 0)
#define HANDSET_LED_ON_LEVEL     GPIO_PIN_RESET
#define HANDSET_LED_OFF_LEVEL    GPIO_PIN_SET
#else
#define HANDSET_LED_ON_LEVEL     GPIO_PIN_SET
#define HANDSET_LED_OFF_LEVEL    GPIO_PIN_RESET
#endif

#define HANDSET_LED_PORTS        { GPIOB, GPIOB, GPIOB, GPIOB, GPIOB, \
                                   GPIOA, GPIOA, GPIOB, GPIOC, GPIOC, \
                                   GPIOA, GPIOA }
#define HANDSET_LED_PINS         { GPIO_PIN_0,  GPIO_PIN_1,  GPIO_PIN_7,  GPIO_PIN_8,  GPIO_PIN_9, \
                                   GPIO_PIN_5,  GPIO_PIN_4,  GPIO_PIN_11, GPIO_PIN_13, GPIO_PIN_14, \
                                   GPIO_PIN_2,  GPIO_PIN_3 }

/* ===================== 其他 ===================== */

/* 急停：PA8 接按键一脚、另一脚 GND，上拉输入 + EXTI 双边沿。
 * 独立按键，不进矩阵；按下立刻插一帧，不等 30 Hz 节拍。 */
#define HANDSET_ESTOP_PORT       GPIOA
#define HANDSET_ESTOP_PIN        GPIO_PIN_8

/* 摇杆：双摇杆共 4 轴模拟量，ADC1 四通道 + DMA 循环，12 bit。
 *   左杆（VR1）：PA0 = vx 前后（+ 为前）、PA1 = vy 左右（+ 为左）
 *   右杆（VR2）：PA6 = vx2 上下（+ 为高度上升 / 单控时 + 为脉宽增大）
 *                PA7 = vy2 左右（+ 为夹爪闭合，仅默认模式有效）
 * 方向约定见协议 V2.0 §二；实机方向待标定（交接包 7.6）。 */
#define HANDSET_JOY_VX_CH        ADC_CHANNEL_0   /* PA0：左杆前后 vx  */
#define HANDSET_JOY_VY_CH        ADC_CHANNEL_1   /* PA1：左杆左右 vy  */
#define HANDSET_JOY_VX2_CH       ADC_CHANNEL_6   /* PA6：右杆上下 vx2 */
#define HANDSET_JOY_VY2_CH       ADC_CHANNEL_7   /* PA7：右杆左右 vy2 */

/* 右杆方向取反开关：默认 0。
 * 装配后实测若「上推显示 -100」，把对应项改成 1 即可，不用动 joy.c。
 * 【待核】交接包 7.6：摇杆左右正负方向等机械定稿后标定。 */
#define HANDSET_JOY_VX2_INVERT   0U
#define HANDSET_JOY_VY2_INVERT   0U

/* 左杆方向取反开关：
 * 2026-12-15 实测（OLED 板）：PA0 往前推（往 3.3 方向）读数变大 -> 应发 vx+，
 * 但车往后退，故 vx 取反。
 * 左杆左右（vy）暂不取反，等电控把底盘左右调好再定。 */
#define HANDSET_JOY_VX_INVERT    0U
#define HANDSET_JOY_VY_INVERT    1U   /* 2026-12-16: b-branch-v2(50ebdbb) 去掉底盘 vy 取反，手柄再取反一次 */

/* ===================== V2.1 独立键（矩阵 16 格已满，走独立脚） =====================
 * 矩阵已经占满 4x4，协议 V2.1 新增的两个功能只能挂在空脚上：
 *   选下一个槽位 -> PA15（U2 第 38 脚）-> btn_high bit6
 *   快速松爪     -> PC15（U2 第 4 脚） -> btn_high bit7
 * 接法：键一端接引脚、一端接 GND，内部上拉，低 = 按下（与急停 PA8 同款，不加外部电阻）。
 * PA15 默认是 JTDI，靠 SYS→Debug=Serial Wire 释放。
 */
#define HANDSET_KEY_SLOT_NEXT_PORT      GPIOA
#define HANDSET_KEY_SLOT_NEXT_PIN       GPIO_PIN_15
#define HANDSET_KEY_GRIP_RELEASE_PORT   GPIOC
#define HANDSET_KEY_GRIP_RELEASE_PIN    GPIO_PIN_15

#endif /* HANDSET_BOARD_H */
