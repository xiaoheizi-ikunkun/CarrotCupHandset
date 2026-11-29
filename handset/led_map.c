/**
 * @file    led_map.c
 * @brief   B 线：状态 → 13 颗灯。
 * @owner   硬件（B 线）
 *
 * 映射依据：
 *   协议 V1.7 §7（指示灯表：谁亮、候选快闪 / 已确认常亮）
 *   协议 V1.3 §6.1（模式灯的具体闪法：自动=慢闪、手动=常亮、臂调试=常亮、底盘调试=慢闪）
 *
 * 不参与：反馈灯（PC13）。V1.7 §7 只定义"快闪 3 次 = 按键被拒"，由 A 线直接写。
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
static uint8_t s_dbg_load   = 0xFFU;
static uint8_t s_dbg_src    = 0xFFU;
static uint8_t s_dbg_val    = 0xFFU;
static uint8_t s_dbg_cand   = 0xFFU;
static uint8_t s_dbg_estop  = 0xFFU;

static void LedMap_DebugTrace(uint8_t has_cand, uint8_t src, uint8_t val, uint8_t estop)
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

    if (s_dbg_level != g_handset_state.level)
    {
        s_dbg_level = g_handset_state.level;
        printf("LEVEL=%u\r\n", (unsigned)s_dbg_level);
    }

    if (s_dbg_load != g_handset_state.load)
    {
        s_dbg_load = g_handset_state.load;
        printf("LOAD=%u\r\n", (unsigned)s_dbg_load);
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
        printf("ESTOP=%u\r\n", (unsigned)estop);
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

/**
 * @brief 【弱符号默认实现】A 侧未提供候选接口时，视为"无候选"。
 *        A 侧在 panel_control.c 里实现同名强符号即可自动覆盖（补法见 led_map.h）。
 */
#if defined(__GNUC__)
__attribute__((weak))
#endif
uint8_t Handset_Panel_GetCandidate(uint8_t *source, uint8_t *value)
{
    if (source != 0)
    {
        *source = (uint8_t)CANDIDATE_SOURCE_NONE;
    }

    if (value != 0)
    {
        *value = 0U;
    }

    return 0U;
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
    uint8_t cand_level;
    uint8_t i;

    has_cand = Handset_Panel_GetCandidate(&cand_src, &cand_val);
    if (has_cand == 0U)
    {
        cand_src = (uint8_t)CANDIDATE_SOURCE_NONE;
        cand_val = 0U;
    }

#if HANDSET_LEDMAP_DEBUG
    LedMap_DebugTrace(has_cand, cand_src, cand_val,
                      (uint8_t)(((g_handset_state.btn_high & HANDSET_BUTTON_HIGH_EMERGENCY) != 0U) ? 1U : 0U));
#endif

    cand_mode    = (uint8_t)((has_cand != 0U) && (cand_src == (uint8_t)CANDIDATE_SOURCE_MODE))    ? 1U : 0U;
    cand_terrain = (uint8_t)((has_cand != 0U) && (cand_src == (uint8_t)CANDIDATE_SOURCE_TERRAIN)) ? 1U : 0U;
    cand_level   = (uint8_t)((has_cand != 0U) && (cand_src == (uint8_t)CANDIDATE_SOURCE_LEVEL))   ? 1U : 0U;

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

    /* ---------- 高度灯（5 颗，第 N 颗亮 = 第 N 档） ---------- */
    for (i = 0U; i < (uint8_t)HANDSET_LEVEL_NUM; i++)
    {
        if ((cand_level != 0U) && (cand_val == i))
        {
            LedMap_Apply((uint8_t)((uint8_t)HANDSET_LED_LEVEL_1 + i), HANDSET_LED_BLINK_8HZ);
        }
        else
        {
            LedMap_Apply((uint8_t)((uint8_t)HANDSET_LED_LEVEL_1 + i),
                         (g_handset_state.level == i) ? HANDSET_LED_ON : HANDSET_LED_OFF);
        }
    }

    /* ---------- 载荷灯（直通，无候选） ---------- */
    LedMap_Apply((uint8_t)HANDSET_LED_LOAD,
                 (g_handset_state.load != 0U) ? HANDSET_LED_ON : HANDSET_LED_OFF);

    /* ---------- 反馈灯（PC13）----------
     * 协议 V1.7 §7 只定义"快闪 3 次 = 按键被拒"，由 panel_control.c 在拒发时
     * 直接 Handset_Led_SetMode(FEEDBACK, FLASH3)。
     * B 线不参与反馈灯：不点亮、不复位，避免把 A 线的三闪打断。
     * 另外 "急停常亮 / 链路异常慢闪" 是 V1.3 的旧规或设计稿里的想法，
     * V1.7 终版已不包含，故此处不实现。
     */

    /* ---------- 预留灯（PC14）----------
     * 【2026-11-27 变更】原来只做"上电自检亮 200 ms"，现在同时兼任
     * "急停锁存指示灯"：
     *     急停锁存中 -> 常亮
     *     正常       -> 上电自检亮 200 ms，之后灭
     *
     * 注：协议 V1.7 §7 的灯表原文只有"上电自检亮 200 ms 后灭"，
     *     这一行需要电控同步补上"急停锁存时常亮"。
     *     改灯效就改这一段。
     */
    if ((g_handset_state.btn_high & HANDSET_BUTTON_HIGH_EMERGENCY) != 0U)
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

