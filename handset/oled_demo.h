/**
 * @file    oled_demo.h
 * @brief   OLED 状态页轮播演示（模拟按键触发各种状态）
 * @owner   B 线
 */

#ifndef HANDSET_OLED_DEMO_H
#define HANDSET_OLED_DEMO_H

/**
 * @brief 上电后自动轮播所有状态，每个停 1.8 秒，正常**不返回**
 *
 * 轮播顺序：
 *   待命 → 手动 → 手动+颠簸 → 槽位 2/2 → 单控 J1 → J2 → J3
 *   → 自动 → 臂调试 → 底盘调试 → 链路断 → 急停锁存（整屏反白）
 */
void Handset_OledDemo_Run(void);

#endif /* HANDSET_OLED_DEMO_H */
