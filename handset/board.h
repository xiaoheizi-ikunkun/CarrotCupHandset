/**
 * @file    board.h
 * @brief   引脚映射：矩阵行列、13 路 LED。
 * @owner   电控B
 *
 * 依据《遥控器固件设计 v1》§2 引脚表 + 面板 v2。
 * 改硬件只需要改这一个文件。
 */

#ifndef HANDSET_BOARD_H
#define HANDSET_BOARD_H

#include "main.h"

/* 面板布局见 docs/手柄PCB_面板布局.jpg；C/D 语义见协议 V1.5 */

/* ===================== 按键矩阵 4x4 =====================
 * 依据《遥控器引脚总表 v1.2》（2026-11-23 原理图）。
 * 行 R1~R4 = PB12~PB15，列 C1~C4 = PB3~PB6，键号 = 行*4 + 列。
 *
 *          C1 PB3    C2 PB4    C3 PB5     C4 PB6
 *  R1 PB12  MODE      OK        快左       快右
 *  R2 PB13  精左      精右      A 伸臂     B 夹紧
 *  R3 PB14  地形键    高度键    载荷键     精细修正
 *  R4 PB15  D 放置    C 收回    （空）     （空）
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

/* ===================== LED（13 颗，高电平点亮） =====================
 * GPIO → LED 阳极 → 1k → GND
 *
 * 模式：PB0 红(初始/待命) / PB1 绿(比赛) / PB7 蓝(调试)
 * 地形：PB8 平地 / PB9 颠簸
 * 高度：PA6 档1 / PA5 档2 / PA4 档3 / PB11 档4 / PC15 档5
 * 载荷：PA7    反馈：PC13    预留：PC14
 */
typedef enum
{
    HANDSET_LED_MODE_STANDBY = 0, /* PB0  红：初始/待命 */
    HANDSET_LED_MODE_RACE,        /* PB1  绿：比赛 */
    HANDSET_LED_MODE_DEBUG,       /* PB7  蓝：调试 */
    HANDSET_LED_TERRAIN_FLAT,     /* PB8  平地 */
    HANDSET_LED_TERRAIN_BUMP,     /* PB9  颠簸 */
    HANDSET_LED_LEVEL_1,          /* PA6  高度档 1 */
    HANDSET_LED_LEVEL_2,          /* PA5  高度档 2 */
    HANDSET_LED_LEVEL_3,          /* PA4  高度档 3 */
    HANDSET_LED_LEVEL_4,          /* PB11 高度档 4 */
    HANDSET_LED_LEVEL_5,          /* PC15 高度档 5 */
    HANDSET_LED_LOAD,             /* PA7  载荷 */
    HANDSET_LED_FEEDBACK,         /* PC13 反馈 */
    HANDSET_LED_RESERVED,         /* PC14 预留 */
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
                              GPIOA, GPIOA, GPIOA, GPIOB, GPIOC, \
                              GPIOA, GPIOC, GPIOC }
#define HANDSET_LED_PINS         { GPIO_PIN_0,  GPIO_PIN_1,  GPIO_PIN_7,  GPIO_PIN_8,  GPIO_PIN_9, \
                              GPIO_PIN_6,  GPIO_PIN_5,  GPIO_PIN_4,  GPIO_PIN_11, GPIO_PIN_15, \
                              GPIO_PIN_7,  GPIO_PIN_13, GPIO_PIN_14 }

/* ===================== 其他 ===================== */

/* 急停：PA8 接按键一脚、另一脚 GND，上拉输入 + EXTI 下降沿。
 * 独立按键，不进矩阵；按下立刻插一帧，不等 30 Hz 节拍。 */
#define HANDSET_ESTOP_PORT       GPIOA
#define HANDSET_ESTOP_PIN        GPIO_PIN_8

/* 摇杆：两轴模拟量，ADC1 双通道 + DMA 循环，12 bit。
 *   PA0 = 前后（vx，+ 为前）
 *   PA1 = 左右（vy，+ 为左）
 * 方向约定见协议 V1.3 §8 待确认项。 */
#define HANDSET_JOY_VX_CH        ADC_CHANNEL_0   /* PA0：前后 vx */
#define HANDSET_JOY_VY_CH        ADC_CHANNEL_1   /* PA1：左右 vy */

/* 摇杆按压：不在矩阵里，PA15 独立输入，上拉，低 = 按下。
 * PA15 默认是 JTDI，靠 SYS→Debug=Serial Wire 释放。 */
#define HANDSET_JOYBTN_PORT      GPIOA
#define HANDSET_JOYBTN_PIN       GPIO_PIN_15

#endif /* HANDSET_BOARD_H */
