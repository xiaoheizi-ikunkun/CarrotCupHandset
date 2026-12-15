/**
 * @file    frame_tx.h
 * @brief   B 线：30 Hz 组帧与发送。
 * @owner   硬件（B 线）
 *
 * 依赖现状（不新增、不改动 A 侧文件）：
 *   - handset_state.h : g_handset_state
 *   - protocol.h      : HsFrame_t / Handset_BuildFrame()
 *   - config.h        : HANDSET_FRAME_LEN / HANDSET_FRAME_HZ / HANDSET_TICK_HZ
 *   - main.h          : huart1
 *
 * 调用约定：
 *   Handset_FrameTx_Init()   上电调一次
 *   Handset_FrameTx_Update() 主循环 1 ms 调一次
 */
#ifndef HANDSET_FRAME_TX_H
#define HANDSET_FRAME_TX_H

#include <stdint.h>

/** @brief 初始化：清 seq、清展宽计数 */
void Handset_FrameTx_Init(void);

/** @brief 1 ms 调一次：凑满 33 ms 发一帧；急停上升沿立即插一帧 */
void Handset_FrameTx_Update(void);

/**
 * @brief 请求"下一圈立刻发一帧"（不等 33 ms 节拍）
 * @note  只能置一个标志，可在中断里调用
 */
void Handset_FrameTx_RequestNow(void);

/**
 * @brief 上一次"模块忙、推迟一帧"的时刻（ms）；从未发生为 0
 */
uint32_t Handset_FrameTx_GetRetryTick(void);

#endif /* HANDSET_FRAME_TX_H */
