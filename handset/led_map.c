/**
 * @file    led_map.c
 * @brief   B 线：状态 → 10 颗灯。
 * @owner   硬件（B 线）
 *
 * 映射依据：
 *   协议 V2.0 §八（三颗单控灯 = M 的镜像，全灭 = 默认模式；不进协议）
 *   协议 V1.7 §7 + 协议 V1.3 §6.1（模式灯闪法：自动=慢闪、手动=常亮、臂调试=常亮、底盘调试=慢闪）
 *   《V2.0 硬件最小改动方案 rev4》§2（PA5/PA4/PB11 = 单控 1/2/3 灯）
 *
 * V2.0 变化（2026-12-01）：
 *   - 删除 5 颗高度灯 + 1 颗载荷灯的映射（灯位已拆 / 改作单控灯 / 改作右杆模拟输入）
 *   - 新增 3 颗单控灯：PA5 / PA4 / PB11，镜像 panel_control 里的 M
 *   - 槽位（level 0~1）本地不点灯，只打调试口（交接包决定：0 改板）
 *   - 13 颗 → 10 颗
 *
 * 不参与：反馈灯（PC13）。协议 V1.7 §7 只定义"快闪 3 次 = 按键被拒"，由 A 线直接写。
 *
 * 关键约束：
 *   led.c 的 Handset_Led_SetMode() 会把该路灯的闪烁计时清零，
 *   所以本文件必须"只有目标模式和当前模式不同时才写"，否则 8 Hz 永远闪不起来。
 */
#include <stdio.h>

#include "led_map.h"

#include "board.h"
#include "config.h"
#include "handset_state.h"
#include "led.h"
#include "panel_control.h"
#include "tick.h"

/** 预留灯上电自检时长（协议 V1.7 §7：亮 200 ms 后灭） */
#define LEDMAP_SELFTEST_MS      200U

static HandsetLedMode_t s_applied[HANDSET_LED_NUM];  /**< 已经写给 led.c 的模式 */
static uint8_t          s_selftest_done;             /**< 预留灯自检是否结束 */
static uint32_t         s_boot_ms;                   /**< 上电时刻 */

/* ================= 临时调试打印（诊断完把 HANDSET_LEDMAP_DEBUG 改回 0）================= */
#ifndef HANDSET_LEDMAP_DEBUG
#define HANDSET_LEDMAP_DEBUG        0
#endif

#if HANDSET_LEDMAP_DEBUG
static uint8_t s_dbg_mode   = 0xFFU;
static uint8_t s_dbg_terr   = 0xFFU;
static uint8_t s_dbg_level  = 0xFFU;
static uint8_t s_dbg_single = 0xFFU;
static uint8_t s_dbg_src    = 0xFFU;
static uint8_t s_dbg_val    = 0xFFU;
static uint8_t s_dbg_cand   = 0xFFU;
static uint8_t s_dbg_estop  = 0xFFU;

static void LedMap_DebugTrace(uint8_t has_cand, uint8_t src, uint8_t val, uint8_t estop, uint8_t single)
{
    if (s_dbg_mode != g_handset_state.mode)
    {
        s_dbg_mode = g_handset_state.mode;
        printf("MODE=%u\r\n", (unsigned)s_dbg_mode);
    }

    if (s_dbg_terr != g_handset_state.terrain)
    {
        s_dbg_terr = g_handset_state.terrain;
        printf("TERRAIN=%u\r\n", (unsigned)s_dbg_terr);
    }

    if (s_dbg_level != g_handset_state.slot)
    {
        s_dbg_level = g_handset_state.slot;
        printf("SLOT=%u\r\n", (unsigned)s_dbg_level);
    }

    if (s_dbg_single != single)
    {
        s_dbg_single = single;
        printf("SINGLE=%u\r\n", (unsigned)s_dbg_single);
    }

    if ((s_dbg_src != src) || (s_dbg_val != val) || (s_dbg_cand != has_cand))
    {
        s_dbg_src  = src;
        s_dbg_val  = val;
        s_dbg_cand = has_cand;
        printf("CAND has=%u src=%u val=%u\r\n", (unsigned)has_cand, (unsigned)src, (unsigned)val);
    }

    if (s_dbg_estop != estop)
    {
        s_dbg_estop = estop;
        printf("ESTOP=%u\r\n", (unsigned)s_dbg_estop);
    }
}
#endif

/**
 * @brief 只在模式变化时写 led.c，避免重置闪烁计时
 */
static void LedMap_Apply(uint8_t idx, HandsetLedMode_t want)
{
    if (idx >= (uint8_t)HANDSET_LED_NUM)
    {
        return;
    }

    if (s_applied[idx] == want)
    {
        return;
    }

    s_applied[idx] = want;
    Handset_Led_SetMode(idx, want);
}

void Handset_LedMap_Init(void)
{
    uint8_t i;

    for (i = 0U; i < (uint8_t)HANDSET_LED_NUM; i++)
    {
        s_applied[i] = HANDSET_LED_OFF;
        Handset_Led_SetMode(i, HANDSET_LED_OFF);
    }

    s_selftest_done = 0U;
    s_boot_ms       = Handset_GetTickMs();

    /* 预留灯上电点亮，200 ms 后由 Update() 熄灭 */
    s_applied[HANDSET_LED_RESERVED] = HANDSET_LED_ON;
    Handset_Led_SetMode(HANDSET_LED_RESERVED, HANDSET_LED_ON);
}

void Handset_LedMap_Update(void)
{
    uint8_t has_cand;
    uint8_t cand_src = (uint8_t)CANDIDATE_SOURCE_NONE;
    uint8_t cand_val = 0U;
    uint8_t cand_mode;
    uint8_t cand_terrain;
    uint8_t single;

    has_cand = Handset_Panel_GetCandidate(&cand_src, &cand_val);
    if (has_cand == 0U)
    {
        cand_src = (uint8_t)CANDIDATE_SOURCE_NONE;
        cand_val = 0U;
    }

    single = Handset_Panel_GetSingleControl();

#if HANDSET_LEDMAP_DEBUG
    LedMap_DebugTrace(has_cand, cand_src, cand_val, Handset_State_IsEstop(), single);
#endif

    cand_mode    = (uint8_t)((has_cand != 0U) && (cand_src == (uint8_t)CANDIDATE_SOURCE_MODE))    ? 1U : 0U;
    cand_terrain = (uint8_t)((has_cand != 0U) && (cand_src == (uint8_t)CANDIDATE_SOURCE_TERRAIN)) ? 1U : 0U;

    /* ---------- 模式灯（3 颗） ---------- */
    if ((cand_mode != 0U) && (cand_val == 0U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_STANDBY, HANDSET_LED_BLINK_8HZ);
    }
    else
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_STANDBY,
                     (g_handset_state.mode == 0U) ? HANDSET_LED_ON : HANDSET_LED_OFF);
    }

    /* 比赛组一颗灯要表示两个子模式（1 自动 / 2 手动），候选时用闪法区分：
     *   候选 = 自动(1) -> 连续 8 Hz
     *   候选 = 手动(2) -> 断续 8 Hz（闪 350 ms / 停 150 ms）
     * 提交后仍按原规则：1 = 1 Hz 慢闪，2 = 常亮。 */
    if ((cand_mode != 0U) && (cand_val == 1U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_RACE, HANDSET_LED_BLINK_8HZ);
    }
    else if ((cand_mode != 0U) && (cand_val == 2U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_RACE, HANDSET_LED_BLINK_8HZ_BURST);
    }
    else if (g_handset_state.mode == 1U)
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_RACE, HANDSET_LED_BLINK_1HZ);
    }
    else if (g_handset_state.mode == 2U)
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_RACE, HANDSET_LED_ON);
    }
    else
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_RACE, HANDSET_LED_OFF);
    }

    /* 调试组同理：候选 = 臂调试(3) -> 连续；候选 = 底盘调试(4) -> 断续 */
    if ((cand_mode != 0U) && (cand_val == 3U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_DEBUG, HANDSET_LED_BLINK_8HZ);
    }
    else if ((cand_mode != 0U) && (cand_val == 4U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_DEBUG, HANDSET_LED_BLINK_8HZ_BURST);
    }
    else if (g_handset_state.mode == 3U)
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_DEBUG, HANDSET_LED_ON);
    }
    else if (g_handset_state.mode == 4U)
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_DEBUG, HANDSET_LED_BLINK_1HZ);
    }
    else
    {
        LedMap_Apply((uint8_t)HANDSET_LED_MODE_DEBUG, HANDSET_LED_OFF);
    }

    /* ---------- 地形灯（2 颗） ---------- */
    if ((cand_terrain != 0U) && (cand_val == 0U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_TERRAIN_FLAT, HANDSET_LED_BLINK_8HZ);
    }
    else
    {
        LedMap_Apply((uint8_t)HANDSET_LED_TERRAIN_FLAT,
                     (g_handset_state.terrain == 0U) ? HANDSET_LED_ON : HANDSET_LED_OFF);
    }

    if ((cand_terrain != 0U) && (cand_val == 1U))
    {
        LedMap_Apply((uint8_t)HANDSET_LED_TERRAIN_BUMP, HANDSET_LED_BLINK_8HZ);
    }
    else
    {
        LedMap_Apply((uint8_t)HANDSET_LED_TERRAIN_BUMP,
                     (g_handset_state.terrain == 1U) ? HANDSET_LED_ON : HANDSET_LED_OFF);
    }

    /* ---------- 单控灯（3 颗，PA5 / PA4 / PB11）----------
     * 协议 V2.0 §八：三颗灯 = 单控 1/2/3 的选择结果，全灭 = 默认模式。
     * 直接镜像 panel_control 的 M，不做延时、不做闪法。 */
    LedMap_Apply((uint8_t)HANDSET_LED_SINGLE_1,
                 (single == HANDSET_SINGLE_CTRL_1) ? HANDSET_LED_ON : HANDSET_LED_OFF);
    LedMap_Apply((uint8_t)HANDSET_LED_SINGLE_2,
                 (single == HANDSET_SINGLE_CTRL_2) ? HANDSET_LED_ON : HANDSET_LED_OFF);
    LedMap_Apply((uint8_t)HANDSET_LED_SINGLE_3,
                 (single == HANDSET_SINGLE_CTRL_3) ? HANDSET_LED_ON : HANDSET_LED_OFF);

    /* ---------- 槽位灯（2 颗，PA2 / PA3）—— 纯 LED 版专用 ----------
     * V2.1 §五：槽位由「选下一个槽位」键直接切换，不进候选，
     * 所以这里只做镜像，不闪、不延时：
     *   slot == 0 -> 槽位 1 灯常亮
     *   slot == 1 -> 槽位 2 灯常亮
     *   越界（>= HANDSET_SLOT_NUM）两颗全灭。
     * 注意：这两颗灯占用了原 USART2 的 PA2/PA3，OLED 版没有这一段。 */
    LedMap_Apply((uint8_t)HANDSET_LED_SLOT_1,
                 (g_handset_state.slot == 0U) ? HANDSET_LED_ON : HANDSET_LED_OFF);
    LedMap_Apply((uint8_t)HANDSET_LED_SLOT_2,
                 (g_handset_state.slot == 1U) ? HANDSET_LED_ON : HANDSET_LED_OFF);

    /* ---------- 反馈灯（PC13）----------
     * 协议 V1.7 §7 只定义"快闪 3 次 = 按键被拒"，由 panel_control.c 在拒发时
     * 直接 Handset_Led_SetMode(FEEDBACK, FLASH3)。
     * B 线不参与反馈灯：不点亮、不复位，避免把 A 线的三闪打断。
     */

    /* ---------- 预留灯（PC14）----------
     * 【2026-11-27 变更】上电自检亮 200 ms；同时兼任"急停锁存指示灯"：
     *     急停锁存中 -> 常亮
     *     正常       -> 上电自检亮 200 ms，之后灭
     */
    if (Handset_State_IsEstop() != 0U)
    {
        LedMap_Apply((uint8_t)HANDSET_LED_RESERVED, HANDSET_LED_ON);
    }
    else if (s_selftest_done == 0U)
    {
        if ((Handset_GetTickMs() - s_boot_ms) >= LEDMAP_SELFTEST_MS)
        {
            s_selftest_done = 1U;
            LedMap_Apply((uint8_t)HANDSET_LED_RESERVED, HANDSET_LED_OFF);
        }
    }
    else
    {
        LedMap_Apply((uint8_t)HANDSET_LED_RESERVED, HANDSET_LED_OFF);
    }
}
