/**
 * @file    tick.c
 * @brief   1 ms 节拍计数。
 * @owner   电控B
 */

#include "tick.h"

/** 毫秒计数，只在 SysTick 里自增 */
static volatile uint32_t s_ms;

void Hs_Tick1ms(void)
{
    s_ms++;
}

uint32_t Hs_GetTickMs(void)
{
    return s_ms;
}
