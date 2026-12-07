/**
 * @file    watchdog.h
 * @brief   IWDG 看门狗：约 1 s 超时，主循环每圈喂一次。
 * @owner   电控B
 *
 * 用法：
 *   Handset_Watchdog_Init();   // 全部初始化做完、准备进主循环前调一次
 *   Handset_Watchdog_Feed();   // 主循环每圈调一次
 *
 * HANDSET_USE_IWDG = 0 时两个函数是空函数（台架调试方便）。
 */

#ifndef HANDSET_WATCHDOG_H
#define HANDSET_WATCHDOG_H

/** 启动 IWDG 并打开"调试器停住 CPU 时冻结看门狗" */
void Handset_Watchdog_Init(void);

/** 喂狗 */
void Handset_Watchdog_Feed(void);

#endif /* HANDSET_WATCHDOG_H */
