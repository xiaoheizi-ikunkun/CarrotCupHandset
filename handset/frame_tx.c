/**
 * @file    frame_tx.c
 * @brief   B 线：30 Hz 组帧、最短 3 帧展宽、急停插帧、UART1 发送。
 * @owner   硬件（B 线）
 *
 * 依据：协议 V1.7
 *   §2  帧长 15 / 30 Hz / 115200 8N1
 *   §4.2 btn_low：A/B/C/D = bit0~bit3，旋转 = bit4~bit7
 *   §4.3 btn_high：bit0 精细、bit1 急停
 *   §5  最短脉冲：A/B/C/D 按下后至少连续 3 帧为 1
 */
#include "frame_tx.h"

#include "main.h"
#include "usart.h"      /* huart1 的 extern 声明在这（CubeMX 生成在 usart.h，不在 main.h） */

#include "config.h"
#include "handset_state.h"
#include "protocol.h"

/** A/B/C/D 四个动作位（bit0~bit3，协议 V1.7 §4.2；宏来自 handset_state.h） */
#define FRAMETX_ARM_MASK          ((uint8_t)(HANDSET_BUTTON_LOW_ARM_READY | \
                                             HANDSET_BUTTON_LOW_ARM_PICK  | \
                                             HANDSET_BUTTON_LOW_ARM_HOME  | \
                                             HANDSET_BUTTON_LOW_ARM_PLACE))

/** 最短保持帧数（协议 V1.7 §5：3 帧 = 100 ms @30 Hz） */
#define FRAMETX_ARM_MIN_FRAMES    3U

/** btn_high.bit1 = 急停（协议 V1.7 §4.3；宏来自 handset_state.h） */
#ifndef HANDSET_BUTTON_HIGH_EMERGENCY
#define HANDSET_BUTTON_HIGH_EMERGENCY   0x02U
#endif

/** 发送超时（ms）：15 字节 @115200 约 1.3 ms，给 2 ms 足够 */
#define FRAMETX_UART_TIMEOUT_MS   2U

static uint8_t  s_seq;          /**< 帧序号，每帧 +1，0~255 回绕 */
static uint32_t s_budget_us;    /**< 发帧预算累加器 */
static uint8_t  s_hold[4];      /**< A/B/C/D 的剩余保持帧数 */
static uint8_t  s_prev_estop;   /**< 上一拍的急停电平，用于取上升沿 */
static volatile uint8_t s_urgent; /**< 请求立即插帧 */

/**
 * @brief A/B/C/D 最短 3 帧展宽
 * @param live 本帧的实际按键位
 * @return 展宽后的按键位
 *
 * 逻辑：s_hold[b] 记录"该位已经连续输出了几帧为 1"（上限 = 3）。
 *       按下时计数 +1 并输出 1；
 *       松开后若计数还没到 3，就继续补 1 直到满 3 帧；
 *       已经满 3 帧的（长按），松开当帧就跟随实际电平变 0，不再多补。
 */
static uint8_t FrameTx_StretchArms(uint8_t live)
{
    uint8_t out = (uint8_t)(live & (uint8_t)(~FRAMETX_ARM_MASK));
    uint8_t b;

    for (b = 0U; b < 4U; b++)
    {
        uint8_t mask = (uint8_t)(1U << b);

        if ((live & mask) != 0U)
        {
            if (s_hold[b] < (uint8_t)FRAMETX_ARM_MIN_FRAMES)
            {
                s_hold[b]++;
            }

            out |= mask;
        }
        else if ((s_hold[b] > 0U) && (s_hold[b] < (uint8_t)FRAMETX_ARM_MIN_FRAMES))
        {
            s_hold[b]++;
            out |= mask;
        }
        else
        {
            s_hold[b] = 0U;
        }
    }

    return out;
}

/**
 * @brief 组一帧并通过 UART1 发出
 */
static void FrameTx_Send(void)
{
    HsFrame_t frame;
    uint8_t   buf[HANDSET_FRAME_LEN];

    frame.vx       = g_handset_state.vx;
    frame.vy       = g_handset_state.vy;
    frame.btn_low  = FrameTx_StretchArms(g_handset_state.btn_low);
    frame.btn_high = g_handset_state.btn_high;
    frame.mode     = g_handset_state.mode;
    frame.terrain  = g_handset_state.terrain;
    frame.level    = g_handset_state.level;
    frame.load     = g_handset_state.load;
    frame.seq      = s_seq++;

    (void)Handset_BuildFrame(&frame, buf);

    (void)HAL_UART_Transmit(&huart1, buf, (uint16_t)HANDSET_FRAME_LEN, FRAMETX_UART_TIMEOUT_MS);
}

void Handset_FrameTx_Init(void)
{
    uint8_t b;

    s_seq        = 0U;
    s_budget_us  = 0U;
    s_prev_estop = 0U;
    s_urgent     = 0U;

    for (b = 0U; b < 4U; b++)
    {
        s_hold[b] = 0U;
    }
}

void Handset_FrameTx_RequestNow(void)
{
    s_urgent = 1U;
}

void Handset_FrameTx_Update(void)
{
    const uint32_t period_us = (uint32_t)(1000000UL / (uint32_t)HANDSET_FRAME_HZ);
    const uint32_t tick_us   = (uint32_t)(1000000UL / (uint32_t)HANDSET_TICK_HZ);
    uint8_t  due = 0U;
    uint8_t  estop_now;

    /* 1. 急停上升沿：立刻插一帧（不等节拍） */
    estop_now = (uint8_t)(((g_handset_state.btn_high & HANDSET_BUTTON_HIGH_EMERGENCY) != 0U) ? 1U : 0U);
    if ((estop_now != 0U) && (s_prev_estop == 0U))
    {
        s_urgent = 1U;
    }
    s_prev_estop = estop_now;

    /* 2. 30 Hz 预算：每 1 ms 攒 tick_us，攒满一帧周期就发 */
    s_budget_us += tick_us;

    /* 主循环被卡住时预算可能暴涨：只允许超出一帧，避免同一圈补发一串 */
    if (s_budget_us > (period_us + tick_us))
    {
        s_budget_us = period_us;
    }

    if (s_budget_us >= period_us)
    {
        s_budget_us -= period_us;
        due = 1U;
    }

    /* 3. 插帧优先于节拍 */
    if ((due != 0U) || (s_urgent != 0U))
    {
        s_urgent = 0U;
        FrameTx_Send();
    }
}

