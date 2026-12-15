/**
 * @file    handset_state.c
 * @brief   遥控状态的唯一定义处（A 侧写、B 侧读），含急停锁存与单控退出脉冲。
 * @owner   电控B
 *
 * 2026-12-03 重构：btn_high 不再作为共享位图存在。
 *   急停位改为独立标志（中断写、主循环读），单字节写原子，不再和面板位抢同一个字节。
 */

#include "handset_state.h"
#include "tick.h"

/** 全局状态，上电清零 */
HandsetState_t g_handset_state;

/** 急停锁存：1 = 锁存中（中断里写、主循环读） */
static volatile uint8_t s_estop;

/** 单控退出脉冲：1 = 下一次组帧要带 btn_high.bit5 */
static uint8_t s_exit_pulse;

/** 上次按退出的时刻（ms，给状态页显示退出用） */
static uint32_t s_exit_tick;

void Handset_State_SetEstop(uint8_t on)
{
    /* 单字节写，Cortex-M3 上原子；只允许 emergency_stop.c 调用 */
    s_estop = (on != 0U) ? 1U : 0U;
}

uint8_t Handset_State_IsEstop(void)
{
    return s_estop;
}

void Handset_State_RequestExitPulse(void)
{
    s_exit_pulse = 1U;
    s_exit_tick  = Handset_GetTickMs();
}

uint8_t Handset_State_TakeExitPulse(void)
{
    uint8_t pulse = s_exit_pulse;

    s_exit_pulse = 0U;

    return pulse;
}

uint32_t Handset_State_GetExitTick(void)
{
    return s_exit_tick;
}
