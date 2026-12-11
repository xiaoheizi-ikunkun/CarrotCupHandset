/**
 * @file    oled_test.h
 * @brief   OLED + 字库芯片 台架自检（不需要万用表 / 串口，结果直接画在屏上）
 * @owner   B 线
 */

#ifndef HANDSET_OLED_TEST_H
#define HANDSET_OLED_TEST_H

/**
 * @brief 跑一整套自检，正常情况**不返回**（结尾死循环）
 *
 * 屏幕依次显示：
 *   1) 全亮 → 全灭 → 棋盘格        —— 屏通信是否正常
 *   2) 0x210 处读出的 8x16 点阵放大 4 倍 + "A@000210" —— 基址猜 0 时的结果
 *   3) 进度条（扫描 0x000000~0x7FFFF 找 'A'）
 *   4) 找到：放大 3 倍的点阵 + "A@" + 6 位地址；没找到：显示 "NO"
 */
void Handset_OledTest_Run(void);

#endif /* HANDSET_OLED_TEST_H */
