/**
 * @file    panel_control.c
 * @brief   面板操作：候选槽、OK 长按提交、载荷直通、动作键守卫。
 * @owner   电控B（A 侧）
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

void Handset_Panel_Control_Init(void)
{
    s_candidate_source = CANDIDATE_SOURCE_NONE;
    s_candidate_value  = 0U;

    s_ok_pressed_at = 0U;
    s_ok_holding    = 0U;
    s_ok_committed  = 0U;

    g_handset_state.mode     = 0U;
    g_handset_state.terrain  = 0U;
    g_handset_state.level    = 0U;
    g_handset_state.load     = 0U;
    g_handset_state.btn_low  = 0U;
    g_handset_state.btn_high = 0U;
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
    else if (s_candidate_source == CANDIDATE_SOURCE_LEVEL)
    {
        g_handset_state.level = s_candidate_value;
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
 * @brief 动作键的载荷守卫
 * @return 1 = 允许发这一位，0 = 拒发
 */
static uint8_t Handset_Panel_ArmAllowed(uint8_t key_id)
{
    if ((key_id == (uint8_t)KEY_ID_ARM_READY) || (key_id == (uint8_t)KEY_ID_ARM_PICK))
    {
        return (g_handset_state.load == 0U) ? 1U : 0U;   /* 伸臂/夹紧 需空载 */
    }

    if (key_id == (uint8_t)KEY_ID_ARM_PLACE)
    {
        return (g_handset_state.load != 0U) ? 1U : 0U;   /* 放置 需携块 */
    }

    return 1U;                                            /* C 收回不限载荷 */
}

/**
 * @brief 动作键 → btn_low 的位
 */
static uint8_t Handset_Panel_Get_ArmBit(uint8_t key_id)
{
    switch (key_id)
    {
        case KEY_ID_ARM_READY: return HANDSET_BUTTON_LOW_ARM_READY;
        case KEY_ID_ARM_PICK:  return HANDSET_BUTTON_LOW_ARM_PICK;
        case KEY_ID_ARM_HOME:  return HANDSET_BUTTON_LOW_ARM_HOME;
        case KEY_ID_ARM_PLACE: return HANDSET_BUTTON_LOW_ARM_PLACE;
        default:               return 0x00U;
    }
}

/**
 * @brief 处理一个按键事件
 */
static void Handset_Panel_HandleEvent(uint8_t key_id, uint8_t down)
{
    uint8_t bit;

#if (HANDSET_DEBUG_KEY_PRINT != 0)
    printf("key %2u %s\r\n", (unsigned)key_id, (down != 0U) ? "DOWN" : "up");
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

            case KEY_ID_LEVEL:
                Handset_Panel_Cycle(CANDIDATE_SOURCE_LEVEL,
                                    g_handset_state.level, HANDSET_LEVEL_NUM);
                break;

            case KEY_ID_LOAD:
                /* 载荷键直通：按下即翻转，不进候选槽 */
                g_handset_state.load = (g_handset_state.load == 0U) ? 1U : 0U;
                break;

            case KEY_ID_OK:
                s_ok_pressed_at = Handset_GetTickMs();
                s_ok_holding    = 1U;
                s_ok_committed  = 0U;
                break;

            case KEY_ID_ARM_READY:
            case KEY_ID_ARM_PICK:
            case KEY_ID_ARM_HOME:
            case KEY_ID_ARM_PLACE:
                if (Handset_Panel_ArmAllowed(key_id) == 0U)
                {
                    /* 载荷不符：不发这一位，反馈灯闪三下 */
                    Handset_Led_SetMode(HANDSET_LED_FEEDBACK, HANDSET_LED_FLASH3);
                }
                else
                {
                    g_handset_state.btn_low |= Handset_Panel_Get_ArmBit(key_id);
                }
                break;

            default:
                /* 旋转键、精细键走电平；摇杆按压不上报 */
                break;
        }
    }
    else if (key_id == KEY_ID_OK)
    {
        /* 松开 OK：取消长按计时 */
        s_ok_holding   = 0U;
        s_ok_committed = 0U;
    }
    else
    {
        /* 松开动作键：清掉对应位 */
        bit = Handset_Panel_Get_ArmBit(key_id);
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

    /* 3. 旋转键（电平） */
    Handset_Panel_UpdateRotationKeys();

    /* 4. 精细/修正（电平，主控自己判上升沿） */
    if (Handset_Key_IsDown(KEY_ID_FINE) != 0U)
    {
        g_handset_state.btn_high |= HANDSET_BUTTON_HIGH_FINE;
    }
    else
    {
        g_handset_state.btn_high &= (uint8_t)(~HANDSET_BUTTON_HIGH_FINE);
    }

    /* 急停位由 emergency_stop.c 维护，这里不动 */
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
 * @note  IsCandidate() 只回答"有没有"，回答不了"哪一组、哪个值"；
 *        候选灯要亮对，必须把 s_candidate_source / s_candidate_value 露出来。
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
