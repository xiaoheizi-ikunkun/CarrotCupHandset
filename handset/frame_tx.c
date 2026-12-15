/**
 * @file    frame_tx.c
 * @brief   B 线：30 Hz 组帧、最短 3 帧展宽、急停插帧、单控退出一帧脉冲、UART1 发送。
 * @owner   硬件（B 线）
 *
 * 依据：协议 V2.1（2026-12-02，帧格式与 V2.0 相同，只改按键分配）
 *   §一 帧长 16 / 30 Hz / CRC 覆盖 2~14 写 15 / 偏移 13 字段名 slot
 *   §三 btn_low：夹取预备/收纳/安全位/移动到槽位 = bit0~bit3，旋转 = bit4~bit7
 *   §四 btn_high：bit0 精细、bit1 急停、bit2~4 单控、bit5 退出一帧脉冲、
 *                 bit6 选下一个槽位、bit7 快速松爪
 *   §九 动作键不重发；手柄侧最短脉冲沿用 3 帧展宽
 */
#include "frame_tx.h"

#include "main.h"

#include "config.h"
#include "handset_state.h"
#include "lora.h"
#include "panel_control.h"
#include "protocol.h"

/** btn_low 的低 4 位（夹取预备 / 收纳 / 安全位 / 移动到槽位），协议 V2.1 §三 */
#define FRAMETX_ARM_MASK          ((uint8_t)(HANDSET_BUTTON_LOW_ARM_PICKUP | \
                                             HANDSET_BUTTON_LOW_ARM_STOW   | \
                                             HANDSET_BUTTON_LOW_ARM_SAFE   | \
                                             HANDSET_BUTTON_LOW_SLOT_MOVE))

/** btn_high 里需要 3 帧展宽的两位（bit6 选下一个槽位、bit7 快速松爪），协议 V2.1 §四 */
#define FRAMETX_HIGH_MASK         ((uint8_t)(HANDSET_BUTTON_HIGH_SLOT_NEXT | \
                                             HANDSET_BUTTON_HIGH_GRIP_RELEASE))

/** 最短保持帧数（3 帧 = 100 ms @30 Hz） */
#define FRAMETX_ARM_MIN_FRAMES    3U

/** btn_high.bit1 = 急停（协议 V2.1 §四；宏来自 handset_state.h） */
#ifndef HANDSET_BUTTON_HIGH_EMERGENCY
#define HANDSET_BUTTON_HIGH_EMERGENCY   0x02U
#endif

static uint8_t  s_seq;          /**< 帧序号，每帧 +1，0~255 回绕 */
static uint32_t s_budget_us;    /**< 发帧预算累加器 */
/** 上次模块忙、推迟发帧的时刻（ms） */
static uint32_t s_retry_tick;

static uint8_t  s_hold[4];      /**< btn_low 低 4 位的保持帧计数 */
static uint8_t  s_hold_high[2]; /**< btn_high bit6 / bit7 的保持帧计数 */
static uint8_t  s_prev_estop;   /**< 上一拍的急停电平，用于取上升沿 */
static volatile uint8_t s_urgent; /**< 请求立即插帧 */

/**
 * @brief 低 4 位（夹取预备/收纳/安全位/移动到槽位）最短 3 帧展宽
 * @param live 本帧的实际按键位
 * @return 展宽后的按键位
 *
 * 逻辑：s_hold[b] 记录"该位已经连续输出了几帧为 1"（上限 = 3）。
 *       按下时计数 +1 并输出 1；
 *       松开后若计数还没到 3，就继续补 1 直到满 3 帧；
 *       已经满 3 帧的（长按），松开当帧就跟随实际电平变 0，不再多补。
 *
 * 「移动到槽位」（bit3）虽然是"按下沿生效"，也走这套展宽：
 * 主控取上升沿，只有一次 0->1，多带 2 帧不会重复触发，但能抗一次丢帧。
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
 * @brief 单一位的 3 帧保持判定
 * @param live 本帧实际电平
 * @param mask 该位的掩码
 * @param hold 该位的保持计数
 * @return 1 = 本帧要发这一位，0 = 不发
 */
static uint8_t FrameTx_HoldBit(uint8_t live, uint8_t mask, uint8_t *hold)
{
    if ((live & mask) != 0U)
    {
        if (*hold < (uint8_t)FRAMETX_ARM_MIN_FRAMES)
        {
            (*hold)++;
        }

        return 1U;
    }

    if ((*hold > 0U) && (*hold < (uint8_t)FRAMETX_ARM_MIN_FRAMES))
    {
        (*hold)++;
        return 1U;
    }

    *hold = 0U;

    return 0U;
}

/**
 * @brief btn_high 的 bit6 / bit7 也做 3 帧展宽
 * @param live 本帧实际的功能键位
 * @return 展宽后的功能键位
 */
static uint8_t FrameTx_StretchHigh(uint8_t live)
{
    uint8_t out = (uint8_t)(live & (uint8_t)(~FRAMETX_HIGH_MASK));

    if (FrameTx_HoldBit(live, HANDSET_BUTTON_HIGH_SLOT_NEXT, &s_hold_high[0]) != 0U)
    {
        out |= HANDSET_BUTTON_HIGH_SLOT_NEXT;
    }

    if (FrameTx_HoldBit(live, HANDSET_BUTTON_HIGH_GRIP_RELEASE, &s_hold_high[1]) != 0U)
    {
        out |= HANDSET_BUTTON_HIGH_GRIP_RELEASE;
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
    uint8_t   exit_pulse;

    /* 退出单控是一次性事件：只带在"退出键按下后的第一帧"上（协议 §四 bit5） */
    exit_pulse = Handset_State_TakeExitPulse();

    frame.vx       = g_handset_state.vx;
    frame.vy       = g_handset_state.vy;
    frame.vx2      = g_handset_state.vx2;
    if (Handset_Panel_GetSingleControl() != 0U)
    {
        /* 单控点动太灵敏：按 HANDSET_SINGLE_JOG_SCALE_PCT 缩满量程 */
        frame.vx2 = (int8_t)(((int16_t)frame.vx2 *
                              (int16_t)HANDSET_SINGLE_JOG_SCALE_PCT) / 100);
    }
    frame.vy2      = g_handset_state.vy2;
    frame.btn_low  = FrameTx_StretchArms(g_handset_state.btn_low);

    /* btn_high 的唯一合成点（2026-12-03 重构）：
     *   面板位 | 急停锁存 | 退出脉冲
     * 以前这几部分各自读-改-写同一个字节，中断插进来就会互相覆盖。 */
    frame.btn_high = FrameTx_StretchHigh(Handset_Panel_GetHighMask());

    if (Handset_State_IsEstop() != 0U)
    {
        frame.btn_high |= HANDSET_BUTTON_HIGH_EMERGENCY;
    }

    frame.mode     = g_handset_state.mode;
    frame.terrain  = g_handset_state.terrain;
    frame.slot     = g_handset_state.slot;
    frame.seq      = s_seq++;

    if (exit_pulse != 0U)
    {
        frame.btn_high |= HANDSET_BUTTON_HIGH_SINGLE_EXIT;
    }

    (void)Handset_BuildFrame(&frame, buf);

    /* 交给 LoRa 层。
     * - 模块 AUX 忙时本帧会被丢弃（不阻塞主循环），seq 已经 +1，
     *   所以接收端会看到序号跳变 —— 这是有意设计的丢包指示。
     * - 急停帧若被丢也不丢事件：急停是锁存的，下一帧(33 ms)仍带 bit1。 */
    (void)Handset_Lora_Send(buf, (uint16_t)HANDSET_FRAME_LEN);
}

uint32_t Handset_FrameTx_GetRetryTick(void)
{
    return s_retry_tick;
}

void Handset_FrameTx_Init(void)
{
    uint8_t b;

    s_seq        = 0U;
    s_budget_us  = 0U;
    s_prev_estop = 0U;
    s_urgent     = 0U;
    s_retry_tick = 0U;

    for (b = 0U; b < 4U; b++)
    {
        s_hold[b] = 0U;
    }

    s_hold_high[0] = 0U;
    s_hold_high[1] = 0U;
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

    /* 1. 急停上升沿：立刻插一帧（不等节拍）。急停是独立标志，不再从共享位图里取。 */
    estop_now = Handset_State_IsEstop();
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

    /* 3. 插帧优先于节拍；只有模块空闲才组帧。
     *    这样 s_hold / s_hold_high 的展宽计数只统计"真正发出去的帧"，
     *    AUX 忙的时候动作位不会被白数掉（2026-12-03 修）。 */
    if ((due != 0U) || (s_urgent != 0U))
    {
        if (Handset_Lora_IsReady() != 0U)
        {
            s_urgent = 0U;
            FrameTx_Send();
        }
        else if (due != 0U)
        {
            /* 模块忙：记录一下（给状态页显示），并把这一帧的预算还回去 */
            s_retry_tick = HAL_GetTick();
            s_budget_us += period_us;
            if (s_budget_us > period_us)
            {
                s_budget_us = period_us;
            }
        }
        /* 模块忙：这一拍不组帧，s_urgent 保持为 1，下一拍再来 */
    }
}

