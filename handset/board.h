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
 * 行序照原理图（V1.6 §6.1）：R1=PB12, R2=PB13, R3=PB15, R4=PB14
 * —— 不是按引脚号升序！行数组必须按这个顺序写。
 * 列 C1~C4 = PB3~PB6，键号 = 行*4 + 列。
 *
 *          C1 PB3    C2 PB4    C3 PB5     C4 PB6
 *  R1 PB12  MODE      OK        快左       快右
 *  R2 PB13  精左      精右      A 伸臂     B 夹紧
 *  R3 PB15  D 放置    C 收回    （未用）   （未用）
 *  R4 PB14  地形键    高度键    载荷键     方向回正
 *
 * PB3/PB4 由 JTAG 复用，靠 CubeMX 里 SYS→Debug=Serial Wire 释放。
 */
#define HS_ROW_PORT         GPIOB
#define HS_ROW_PINS         { GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_15, GPIO_PIN_14 }
#define HS_COL_PORT         GPIOB
#define HS_COL_PINS         { GPIO_PIN_3, GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6 }

#define HS_ROW_MASK         (GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15)
#define HS_COL_MASK         (GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6)

#define HS_MATRIX_ROWS      4U
#define HS_MATRIX_COLS      4U

/* ===================== LED（13 颗，高有效） =====================
 * 模式 R/G/B：PB0/PB1/PB7
 * 地形 1/2 ：PB8/PB9（两颗编码 3 档：01=平路, 10=颠簸, 11=隧道）
 * 高度 1/2/3：PA6/PA5/PA4（按图上方红字，档 1 在最左）
 * 载荷：PA7    反馈：PC13
 * 预留 1/2/3：PC15/PB11/PC14（上电自检各亮 200 ms 后灭）
 *
 * PC13/PC14/PC15 属 VBAT 域，驱动弱（≤3 mA），板上串 1 k，亮度会偏低。
 */
typedef enum
{
    HS_LED_MODE_RED = 0,     /* PB0  */
    HS_LED_MODE_GREEN,       /* PB1  */
    HS_LED_MODE_BLUE,        /* PB7  */
    HS_LED_TERRAIN_1,        /* PB8  */
    HS_LED_TERRAIN_2,        /* PB9  */
    HS_LED_LEVEL_1,          /* PA6  */
    HS_LED_LEVEL_2,          /* PA5  */
    HS_LED_LEVEL_3,          /* PA4  */
    HS_LED_LOAD,             /* PA7  */
    HS_LED_FEEDBACK,         /* PC13 */
    HS_LED_RESERVED_1,       /* PC15 */
    HS_LED_RESERVED_2,       /* PB11 */
    HS_LED_RESERVED_3,       /* PC14 */
    HS_LED_NUM
} HsLedId_t;

/** 1 = 低电平点亮（本板为高有效，保持 0） */
#define HS_LED_ACTIVE_LOW   0

/* 亮/灭对应的电平，把极性收在这一处，led.c 里不再出现 #if */
#if (HS_LED_ACTIVE_LOW != 0)
#define HS_LED_ON_LEVEL     GPIO_PIN_RESET
#define HS_LED_OFF_LEVEL    GPIO_PIN_SET
#else
#define HS_LED_ON_LEVEL     GPIO_PIN_SET
#define HS_LED_OFF_LEVEL    GPIO_PIN_RESET
#endif

#define HS_LED_PORTS        { GPIOB, GPIOB, GPIOB, GPIOB, GPIOB, \
                              GPIOA, GPIOA, GPIOA, GPIOA, GPIOC, \
                              GPIOC, GPIOB, GPIOC }
#define HS_LED_PINS         { GPIO_PIN_0,  GPIO_PIN_1,  GPIO_PIN_7,  GPIO_PIN_8,  GPIO_PIN_9, \
                              GPIO_PIN_6,  GPIO_PIN_5,  GPIO_PIN_4,  GPIO_PIN_7,  GPIO_PIN_13, \
                              GPIO_PIN_15, GPIO_PIN_11, GPIO_PIN_14 }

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
