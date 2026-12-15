/**
 * @file    joy.h
 * @brief   双摇杆：ADC 四通道 + DMA 采样、上电取中心、死区、归一化到 ±100。
 * @owner   电控B（A 侧）
 *
 * 依据：协议 V2.0 §二（vx/vy/vx2/vy2）+ §八（200 ms 取中心、75/25 滤波、±5 死区）
 */

#ifndef HANDSET_JOY_H
#define HANDSET_JOY_H

#include <stdint.h>

/** 启动 ADC+DMA，并阻塞约 200 ms 做静置校准（四轴各自取中心） */
void Handset_Joy_Init(void);

/**
 * @brief 1 ms 调一次：采样→平滑→归一化
 * @note  结果写进 g_handset_state.vx / vy / vx2 / vy2
 */
void Handset_Joy_Update(void);

/**
 * @brief 取当前中心值（调试用）
 * @param cx  左杆 X 中心（PA0）
 * @param cy  左杆 Y 中心（PA1）
 * @param cx2 右杆 X 中心（PA6）
 * @param cy2 右杆 Y 中心（PA7）
 */
void Handset_Joy_GetCenter(uint16_t *cx, uint16_t *cy, uint16_t *cx2, uint16_t *cy2);
/** 取四轴原始 ADC 值（诊断用） */
void Handset_Joy_GetRaw(uint16_t *r0, uint16_t *r1, uint16_t *r2, uint16_t *r3);


#endif /* HANDSET_JOY_H */
