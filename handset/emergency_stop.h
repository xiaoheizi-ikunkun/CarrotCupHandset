/**
 * @file    emergency_stop.h
 * @brief   急停键（PA8）：锁存 + 同键长按解锁，并驱动预留灯。
 * @owner   硬件（B 线）
 *
 * 依据：协议 V1.7 §4.3「bit1 急停：按下即置 1」
 *       引脚总表 v1.2「PA8 急停 → GND」（未按下为高，按下为低）
 *
 * ================= 行为约定（2026-11-27 与电控确认）=================
 *   按下急停        -> 锁存，btn_high.bit1 = 1，预留灯 PC14 常亮
 *   再次长按 ≥2 s   -> 解锁，btn_high.bit1 = 0，预留灯熄灭
 *   解锁后必须先松开 -> 才允许下一次锁存（防止按着不放来回跳）
 *   上电时若按键已按下 -> 直接进入锁存（安全优先）
 *
 * ================= 与协议 V1.7 的差异（需要电控同步改协议表）=======
 *   V1.7 §7 原文：预留灯（PC14）=「上电自检时亮 200 ms 后灭」
 *   现在改为：  预留灯（PC14）=「急停锁存时常亮，自检仍是 200 ms」
 *   -> 协议灯表那一行需要补一句；代码改这里：
 *        emergency_stop.h 的 HANDSET_ESTOP_UNLOCK_MS（解锁长按时长）
 *        led_map.c 里 "预留灯" 那一段（灯效）
 *
 * ================= 底盘侧要做的（电控负责）=======================
 *   收到第 8 字节 bit1 = 1 -> 停车 / 锁动作
 *   收到 bit1 = 0           -> 按自己的策略恢复
 */
#ifndef HANDSET_EMERGENCY_STOP_H
#define HANDSET_EMERGENCY_STOP_H

#include <stdint.h>

/** 长按多久解锁（ms）。2 s：实测握着摇杆时手臂一晃就过 1 s，故加长。改这里即可调整手感。 */
#define HANDSET_ESTOP_UNLOCK_MS     2000U

/** 按键消抖（ms）。PA8 走 EXTI，不经过 key.c 的消抖，这里自己做。 */
#define HANDSET_ESTOP_DEBOUNCE_MS   10U

/**
 * @brief 初始化 PA8：上拉 + 双边沿中断，并读一次初始电平
 * @note  CubeMX 里 PA8 配的是 IT_RISING + NOPULL（gpio.c:102-103），
 *        按键接地时按下是下降沿，配上升沿不会触发；这里运行时纠正。
 */
void Handset_EmergencyStop_Init(void);

/** @brief 1 ms 调一次：消抖、长按计时、锁存/解锁 */
void Handset_EmergencyStop_Update(void);

/**
 * @brief 当前是否处于急停锁存
 * @return 1 = 锁存中
 * @note  正常情况用 Handset_State_IsEstop() 判断即可（2026-12-03 起急停是独立标志，
 *        不再存在 g_handset_state.btn_high 里）；本函数给调试用。
 */
uint8_t Handset_EmergencyStop_IsLatched(void);

#endif /* HANDSET_EMERGENCY_STOP_H */
