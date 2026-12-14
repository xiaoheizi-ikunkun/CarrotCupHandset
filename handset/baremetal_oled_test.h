/**
 * @file    baremetal_oled_test.h
 * @brief   裸寄存器 OLED 自检（不依赖 HAL / 时钟 / SysTick）
 * @owner   B 线
 */

#ifndef HANDSET_BAREMETAL_OLED_TEST_H
#define HANDSET_BAREMETAL_OLED_TEST_H

/**
 * @brief 用纯寄存器方式点亮 OLED 全屏，正常**不返回**
 * @note  不配置时钟（跑在复位默认 8 MHz HSI），不需要 SysTick
 */
void Handset_Baremetal_OledTest(void);

#endif /* HANDSET_BAREMETAL_OLED_TEST_H */
