/**
 * @file    tick.h
 * @brief   1 ms 系统节拍（SysTick 里只加一，不做事）。
 * @owner   电控B
 */

#ifndef HS_TICK_H
#define HS_TICK_H

#include <stdint.h>

/** 由 SysTick 中断调用，每 1 ms 一次 */
void Hs_Tick1ms(void);

/** 取毫秒计数（回绕安全：用差值比较） */
uint32_t Hs_GetTickMs(void);

#endif /* HS_TICK_H */
