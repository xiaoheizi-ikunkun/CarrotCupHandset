/**
 * @file    panel_control.c
 * @brief   面板操作：候选槽（模式/地形）、OK 长按提交、槽位选择/移动、动作键、单控状态机。
 * @owner   电控B（A 侧）
 *
 * 依据：
 *   协议 V2.1 §三 btn_low（0x01 夹取预备 / 0x02 收纳 / 0x04 安全位 / 0x08 移动到槽位）
 *   协议 V2.1 §四 btn_high（bit2~4 单控 1/2/3、bit5 退出、bit6 选下一个槽位、bit7 快速松爪）
 *   协议 V2.1 §五 槽位操作流程：先按若干次"选下一个槽位"，再按一次"移动到槽位"
 *   《V2.0 硬件最小改动方案 rev4》§3 + 2026-12-02 增补（两颗独立键）
 *
 * ===================== 槽位（V2.1 的关键变化）=====================
 *   「选下一个槽位」（PA15 / btn_high bit6）：按下沿 slot = (slot+1) % 槽位总数，只切索引不动
 *   「移动到槽位」（R4C1 / btn_low bit3）：按住为 1，主控移到当前 slot
 *   两者分开，避免 V2.0 "想选下一个却先动了一下"的问题。
 *
 * ===================== 单控状态机（rev4 §4）=====================
 *   M ∈ {0 默认, 1 单控1, 2 单控2, 3 单控3}   本地锁存
 *   bit2 = (M==1)  bit3 = (M==2)  bit4 = (M==3)   每帧持续发
 *   bit5 = 退出键按下后那一帧为 1，同帧 M 清 0
 *   三颗单控灯 = M 的镜像，M=0 全灭（led_map.c 画）
 */
#include <stdio.h>

#include "panel_control.h"
#include "config.h"
#include "handset_state.h"
#include "board.h"
#include "key.h"
#include "led.h"
#include "tick.h"

static CandidateSource_t s_candidate_source;
static uint8_t           s_candidate_value;

/** OK 长按计时 */
static uint32_t s_ok_pressed_at;
static uint8_t  s_ok_holding;
static uint8_t  s_ok_committed;

/** 单控模式 M：0 默认 / 1..3 单控 1..3 */
static uint8_t  s_single_ctrl;

/**
 * @brief 当前要不要往调试口打日志
 *
 * 为什么不是"编译期一刀切"：这一个固件要同时当比赛固件和调试固件用。
 *   - 待命（0）、机械臂调试（3）、底盘调试（4）→ 打印，方便看键号/槽位/单控
 *   - 比赛自动（1）、比赛手动（2）→ 静默：每次 printf 阻塞约 1.7 ms，会拖慢扫键和 30 Hz 组帧
 *
 * 想彻底去掉调试代码（发布版省 FLASH）再把 config.h 的 HANDSET_DEBUG_KEY_PRINT 置 0，
 * 那时本函数恒返回 0、printf 整段不参与编译。
 *
 * @return 1 = 允许打印，0 = 静默
 */
#if (HANDSET_DEBUG_KEY_PRINT != 0)
/* 【纯 LED 版】HANDSET_DEBUG_KEY_PRINT = 0 时整个函数连同调用点一起被编译掉，
 * 避免 "defined but not used" 告警（调用点本身也在同一个 #if 里）。 */
static uint8_t Handset_Panel_LogOn(void)
{
    uint8_t m = g_handset_state.mode;

    return ((m == 0U) || (m >= 3U)) ? 1U : 0U;
}
#endif /* HANDSET_DEBUG_KEY_PRINT */

void Handset_Panel_Control_Init(void)
{
    s_candidate_source = CANDIDATE_SOURCE_NONE;
    s_candidate_value  = 0U;

    s_ok_pressed_at = 0U;
    s_ok_holding    = 0U;
    s_ok_committed  = 0U;

    s_single_ctrl   = HANDSET_SINGLE_CTRL_NONE;

    g_handset_state.mode     = 0U;
    g_handset_state.terrain  = 0U;
    g_handset_state.slot     = 0U;
    g_handset_state.btn_low  = 0U;
}

/**
 * @brief 把候选槽的值写进已生效值
 */
static void Handset_Panel_Commit(void)
{
    if (s_candidate_source == CANDIDATE_SOURCE_MODE)
    {
        g_handset_state.mode = s_candidate_value;
    }
    else if (s_candidate_source == CANDIDATE_SOURCE_TERRAIN)
    {
        g_handset_state.terrain = s_candidate_value;
    }

    s_candidate_source = CANDIDATE_SOURCE_NONE;
    s_candidate_value  = 0U;
}

/**
 * @brief 选档键：把候选改成"下一个值"
 * @param source  这一键管哪个字段
 * @param current 该字段当前已生效的值
 * @param count   档位总数
 */
static void Handset_Panel_Cycle(CandidateSource_t source, uint8_t current, uint8_t count)
{
    uint8_t base = current;

    /* 已经在这个字段上有候选了，就接着候选往下翻，而不是从已生效值重来 */
    if (s_candidate_source == source)
    {
        base = s_candidate_value;
    }

    s_candidate_source = source;
    s_candidate_value  = (uint8_t)((base + 1U) % count);
}

/**
 * @brief 动作键 → btn_low 的位（只含"按住=1"的三位；移动到槽位 bit3 单独处理）
 */
static uint8_t Handset_Panel_GetArmBit(uint8_t key_id)
{
    switch (key_id)
    {
        case KEY_ID_ARM_PICKUP: return HANDSET_BUTTON_LOW_ARM_PICKUP;
        case KEY_ID_ARM_STOW:   return HANDSET_BUTTON_LOW_ARM_STOW;
        case KEY_ID_ARM_SAFE:   return HANDSET_BUTTON_LOW_ARM_SAFE;
        default:                return 0x00U;
    }
}

/**
 * @brief 选下一个槽位：按下沿只切索引，不移动（协议 V2.1 §五）
 */
static void Handset_Panel_NextSlot(void)
{
    g_handset_state.slot = (uint8_t)((g_handset_state.slot + 1U) % (uint8_t)HANDSET_SLOT_NUM);

#if (HANDSET_DEBUG_KEY_PRINT != 0)
    if (Handset_Panel_LogOn() != 0U)
    {
        printf("slot %u\r\n", (unsigned)g_handset_state.slot);
    }
#endif
}

/**
 * @brief 单控键：本地锁存 M
 * @param m 目标 M（1/2/3）
 */
static void Handset_Panel_SetSingleCtrl(uint8_t m)
{
    s_single_ctrl = m;

#if (HANDSET_DEBUG_KEY_PRINT != 0)
    if (Handset_Panel_LogOn() != 0U)
    {
        printf("single M=%u\r\n", (unsigned)s_single_ctrl);
    }
#endif
}

/**
 * @brief 处理一个按键事件
 */
static void Handset_Panel_HandleEvent(uint8_t key_id, uint8_t down)
{
    uint8_t bit;

#if (HANDSET_DEBUG_KEY_PRINT != 0)
    if (Handset_Panel_LogOn() != 0U)
    {
        printf("key %2u %s\r\n", (unsigned)key_id, (down != 0U) ? "DOWN" : "up");
    }
#endif

    if (down != 0U)
    {
        switch (key_id)
        {
            case KEY_ID_MODE:
                Handset_Panel_Cycle(CANDIDATE_SOURCE_MODE,
                                    g_handset_state.mode, HANDSET_MODE_NUM);
                break;

            case KEY_ID_TERRAIN:
                Handset_Panel_Cycle(CANDIDATE_SOURCE_TERRAIN,
                                    g_handset_state.terrain, HANDSET_TERRAIN_NUM);
                break;

            case KEY_ID_SLOT_MOVE:
                /* 移动到槽位：按住期间 bit3 = 1，由 frame_tx 展宽到最少 3 帧 */
                g_handset_state.btn_low |= HANDSET_BUTTON_LOW_SLOT_MOVE;
                break;

            case KEY_ID_SLOT_NEXT:
                /* 选下一个槽位：按下沿切索引；bit6 由 Update 按电平维护 */
                Handset_Panel_NextSlot();
                break;

            case KEY_ID_GRIP_RELEASE:
                /* 快速松爪：bit7 由 Update 按电平维护，这里不需要额外动作 */
                break;

            case KEY_ID_ARM_PICKUP:
            case KEY_ID_ARM_STOW:
            case KEY_ID_ARM_SAFE:
                /* 三个动作位：按住期间为 1，由 frame_tx 展宽到最少 3 帧 */
                g_handset_state.btn_low |= Handset_Panel_GetArmBit(key_id);
                break;

            case KEY_ID_SINGLE_1:
                Handset_Panel_SetSingleCtrl(HANDSET_SINGLE_CTRL_1);
                break;

            case KEY_ID_SINGLE_2:
                Handset_Panel_SetSingleCtrl(HANDSET_SINGLE_CTRL_2);
                break;

            case KEY_ID_SINGLE_3:
                Handset_Panel_SetSingleCtrl(HANDSET_SINGLE_CTRL_3);
                break;

            case KEY_ID_SINGLE_EXIT:
                /* 退出单控：M 清 0，并请求"下一帧带一次 bit5"（只发一帧，协议 §四） */
                Handset_Panel_SetSingleCtrl(HANDSET_SINGLE_CTRL_NONE);
                Handset_State_RequestExitPulse();
                break;

            case KEY_ID_OK:
                s_ok_pressed_at = Handset_GetTickMs();
                s_ok_holding    = 1U;
                s_ok_committed  = 0U;
                break;

            default:
                /* 旋转键、精细键走电平 */
                break;
        }
    }
    else if (key_id == KEY_ID_OK)
    {
        /* 松开 OK：取消长按计时 */
        s_ok_holding   = 0U;
        s_ok_committed = 0U;
    }
    else if (key_id == KEY_ID_SLOT_MOVE)
    {
        g_handset_state.btn_low &= (uint8_t)(~HANDSET_BUTTON_LOW_SLOT_MOVE);
    }
    else
    {
        /* 松开动作键：清掉对应位 */
        bit = Handset_Panel_GetArmBit(key_id);
        if (bit != 0U)
        {
            g_handset_state.btn_low &= (uint8_t)(~bit);
        }
    }
}

/**
 * @brief 旋转键：按住持续，直接跟电平走
 */
static void Handset_Panel_UpdateRotationKeys(void)
{
    if (Handset_Key_IsDown(KEY_ID_ROT_FAST_LEFT) != 0U)
    {
        g_handset_state.btn_low |= HANDSET_BUTTON_LOW_ROTATE_FAST_LEFT;
    }
    else
    {
        g_handset_state.btn_low &= (uint8_t)(~HANDSET_BUTTON_LOW_ROTATE_FAST_LEFT);
    }

    if (Handset_Key_IsDown(KEY_ID_ROT_FAST_RIGHT) != 0U)
    {
        g_handset_state.btn_low |= HANDSET_BUTTON_LOW_ROTATE_FAST_RIGHT;
    }
    else
    {
        g_handset_state.btn_low &= (uint8_t)(~HANDSET_BUTTON_LOW_ROTATE_FAST_RIGHT);
    }

    if (Handset_Key_IsDown(KEY_ID_ROT_SLOW_LEFT) != 0U)
    {
        g_handset_state.btn_low |= HANDSET_BUTTON_LOW_ROTATE_SLOW_LEFT;
    }
    else
    {
        g_handset_state.btn_low &= (uint8_t)(~HANDSET_BUTTON_LOW_ROTATE_SLOW_LEFT);
    }

    if (Handset_Key_IsDown(KEY_ID_ROT_SLOW_RIGHT) != 0U)
    {
        g_handset_state.btn_low |= HANDSET_BUTTON_LOW_ROTATE_SLOW_RIGHT;
    }
    else
    {
        g_handset_state.btn_low &= (uint8_t)(~HANDSET_BUTTON_LOW_ROTATE_SLOW_RIGHT);
    }
}

/**
 * @brief 取"面板位"（btn_high 的 bit0 精细 / bit2~4 单控 / bit6 选槽位 / bit7 松爪）
 *
 * 【2026-12-03 重构】以前这些位是每 1 ms 直接读-改-写进 g_handset_state.btn_high，
 * 和 emergency_stop.c 在中断里写同一个字节，存在竞态。
 * 现在 btn_high 整个字节只在 frame_tx.c 组帧时合成一次：
 *   面板位（本函数） | 急停位（Handset_State_IsEstop） | 退出脉冲（TakeExitPulse）
 * 这样每个字节只有一个写者，竞态在结构上消失。
 */
uint8_t Handset_Panel_GetHighMask(void)
{
    uint8_t v = 0U;

    if (s_single_ctrl == HANDSET_SINGLE_CTRL_1)
    {
        v |= HANDSET_BUTTON_HIGH_SINGLE_1;
    }
    else if (s_single_ctrl == HANDSET_SINGLE_CTRL_2)
    {
        v |= HANDSET_BUTTON_HIGH_SINGLE_2;
    }
    else if (s_single_ctrl == HANDSET_SINGLE_CTRL_3)
    {
        v |= HANDSET_BUTTON_HIGH_SINGLE_3;
    }
    else
    {
        /* M = 0：三个单控位全 0 */
    }

    if (Handset_Key_IsDown(KEY_ID_FINE) != 0U)
    {
        v |= HANDSET_BUTTON_HIGH_FINE;
    }

    if (Handset_Key_IsDown(KEY_ID_SLOT_NEXT) != 0U)
    {
        v |= HANDSET_BUTTON_HIGH_SLOT_NEXT;
    }

    if (Handset_Key_IsDown(KEY_ID_GRIP_RELEASE) != 0U)
    {
        v |= HANDSET_BUTTON_HIGH_GRIP_RELEASE;
    }

    return v;
}

void Handset_Panel_Control_Update(void)
{
    uint8_t key_id;
    uint8_t down;

    /* 1. 把事件队列里的事件全部处理掉 */
    while (Handset_Key_PopEvent(&key_id, &down) != 0U)
    {
        Handset_Panel_HandleEvent(key_id, down);
    }

    /* 2. OK 长按提交：按住满 HANDSET_OK_LONG_MS 提交一次 */
    if ((s_ok_holding != 0U) && (s_ok_committed == 0U))
    {
        if ((Handset_GetTickMs() - s_ok_pressed_at) >= HANDSET_OK_LONG_MS)
        {
            s_ok_committed = 1U;
            Handset_Panel_Commit();
        }
    }

    /* 3. 旋转键（电平，直接写 btn_low —— 它是 A 侧独占的位图） */
    Handset_Panel_UpdateRotationKeys();

    /* 4. btn_high 不在这里拼了（2026-12-03 重构）：
     *    组帧时由 frame_tx 调 Handset_Panel_GetHighMask()
     *    + Handset_State_IsEstop() + TakeExitPulse() 一次性合成。 */
}

/**
 * @brief 候选槽里是否有未提交的改动（B 侧据此决定灯快闪还是常亮）
 */
uint8_t Handset_State_IsCandidate(void)
{
    return (s_candidate_source != CANDIDATE_SOURCE_NONE) ? 1U : 0U;
}

/**
 * @brief 取候选槽的"来源 + 值"（B 侧 led_map 用来决定哪颗灯快闪）
 */
uint8_t Handset_Panel_GetCandidate(uint8_t *source, uint8_t *value)
{
    if (s_candidate_source == CANDIDATE_SOURCE_NONE)
    {
        return 0U;
    }

    if (source != 0)
    {
        *source = (uint8_t)s_candidate_source;
    }

    if (value != 0)
    {
        *value = s_candidate_value;
    }

    return 1U;
}

uint8_t Handset_Panel_GetSingleControl(void)
{
    return s_single_ctrl;
}
