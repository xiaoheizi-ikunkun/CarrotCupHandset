/**
 * @file    joy.h
 * @brief   摇杆：ADC+DMA 采样、上电取中心、死区、归一化到 ±100。
 * @owner   电控B（A 侧）
 */

#ifndef HANDSET_JOY_H
#define HANDSET_JOY_H

#include <stdint.h>

/** 启动 ADC+DMA，并开始上电校准（前 200 ms 静置取中心） */
void Handset_Joy_Init(void);

/** 1 ms 调一次：采样→平滑→归一化，结果写进 g_handset_state.vx / g_handset_state.vy */
void Handset_Joy_Update(void);

/** 校准是否完成（完成前摇杆输出 0） */
uint8_t Handset_Joy_IsReady(void);

/** 取当前中心值（调试用） */
void Handset_Joy_GetCenter(uint16_t *cx, uint16_t *cy);

#endif /* HANDSET_JOY_H */
