/**
 * @file    bringup.h
 * @brief   最小启动自检（只闪 PC13 板载 LED）
 * @owner   B 线
 */

#ifndef HANDSET_BRINGUP_H
#define HANDSET_BRINGUP_H

/**
 * @brief 进无限循环：PC13 先常亮 1 秒，然后 1 Hz 闪烁
 * @note  不初始化任何其它外设；正常**不返回**
 */
void Handset_Bringup_Blink(void);

#endif /* HANDSET_BRINGUP_H */
