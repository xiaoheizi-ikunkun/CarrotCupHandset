/**
 * @file    board.h
 * @brief   引脚映射：矩阵行列、13 路 LED。
 * @owner   电控B
 *
 * 依据《遥控器固件设计 v1》§2 引脚表 + 面板 v2。
 * 改硬件只需要改这一个文件。
 */

#ifndef HS_BOARD_H
#define HS_BOARD_H

#include "main.h"

/* 面板布局见 docs/手柄PCB_面板布局.jpg；C/D 语义见协议 V1.5 */

/* ===================== 按键矩阵 4x4 =====================
 * 行 R1~R4 = PB12~PB15，列 C1~C4 = PB3~PB6，键号 = 行*4 + 列。
 *
 *          C1 PB3    C2 PB4    C3 PB5     C4 PB6
 *  R1 PB12  MODE      OK        快左       快右
 *  R2 PB13  精左      精右      A 伸臂     B 夹紧
 *  R3 PB14  地形键    高度键    载荷键     方向回正
 *  R4 PB15  放置      收回      （空）     （空）
 *
 * 摇杆按压不在矩阵里：PA15 独立输入（见下方 HS_JOYBTN_*）。
 *
 * PB3/PB4 由 JTAG 复用，靠 CubeMX 里 SYS→Debug=Serial Wire 释放。
 */
#define HS_ROW_PORT         GPIOB
#define HS_ROW_PINS         { GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_14, GPIO_PIN_15 }
#define HS_COL_PORT         GPIOB
#define HS_COL_PINS         { GPIO_PIN_3, GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6 }

#define HS_ROW_MASK         (GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15)
#define HS_COL_MASK         (GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6)

#define HS_MATRIX_ROWS      4U
#define HS_MATRIX_COLS      4U

/* ===================== LED ===================== */

/** 1 = 低电平点亮（视板子而定） */
#define HS_LED_ACTIVE_LOW   0

/* 顺序：模式 R/G/B、地形 1/2/3/4、高度 1/2/3/4、载荷、反馈 */
#define HS_LED_PORTS        { GPIOB, GPIOB, GPIOB, GPIOB, GPIOB, GPIOC, GPIOC, \
                              GPIOA, GPIOA, GPIOA, GPIOB, GPIOA, GPIOC }
#define HS_LED_PINS         { GPIO_PIN_0,  GPIO_PIN_1,  GPIO_PIN_7,  GPIO_PIN_8,  GPIO_PIN_9,  GPIO_PIN_14, GPIO_PIN_15, \
                              GPIO_PIN_6,  GPIO_PIN_5,  GPIO_PIN_4,  GPIO_PIN_11, GPIO_PIN_7,  GPIO_PIN_13 }

/* LED 索引（顺序必须和上面的 PORTS/PINS 数组一致） */
typedef enum
{
    HS_LED_MODE_RED = 0,     /* 模式灯 红 */
    HS_LED_MODE_GREEN,       /* 模式灯 绿 */
    HS_LED_MODE_BLUE,        /* 模式灯 蓝 */
    HS_LED_TERRAIN_1,        /* 地形灯 1（绿） */
    HS_LED_TERRAIN_2,        /* 地形灯 2（绿） */
    HS_LED_TERRAIN_3,        /* 地形灯 3（绿） */
    HS_LED_TERRAIN_4,        /* 地形灯 4（焊盘，未焊） */
    HS_LED_LEVEL_1,          /* 高度灯 1（绿，PA6） */
    HS_LED_LEVEL_2,          /* 高度灯 2（绿，PA5） */
    HS_LED_LEVEL_3,          /* 高度灯 3（绿，PA4） */
    HS_LED_LEVEL_4,          /* 预留 2 / 高度 4 焊盘（PB11） */
    HS_LED_LOAD,             /* 载荷灯（红） */
    HS_LED_FEEDBACK,         /* 反馈灯（红） */
    HS_LED_NUM
} HsLedId_t;

/* ===================== 其他 ===================== */

/* 急停：PA8 接按键一脚、另一脚 GND，上拉输入 + EXTI 下降沿。
 * 独立按键，不进矩阵；按下立刻插一帧，不等 30 Hz 节拍。 */
#define HS_ESTOP_PORT       GPIOA
#define HS_ESTOP_PIN        GPIO_PIN_8

/* 摇杆：两轴模拟量，ADC1 双通道 + DMA 循环，12 bit。
 *   PA0 = 前后（vx，+ 为前）
 *   PA1 = 左右（vy，+ 为左）
 * 方向约定见协议 V1.3 §8 待确认项。 */
#define HS_JOY_VX_CH        ADC_CHANNEL_0   /* PA0：前后 vx */
#define HS_JOY_VY_CH        ADC_CHANNEL_1   /* PA1：左右 vy */

/* 摇杆按压：不在矩阵里，PA15 独立输入，上拉，低 = 按下。
 * PA15 默认是 JTDI，靠 SYS→Debug=Serial Wire 释放。 */
#define HS_JOYBTN_PORT      GPIOA
#define HS_JOYBTN_PIN       GPIO_PIN_15

#endif /* HS_BOARD_H */
