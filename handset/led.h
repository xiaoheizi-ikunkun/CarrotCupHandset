/**
 * @file    led.h
 * @brief   13 路 LED 状态机：常亮 / 灭 / 8 Hz 闪 / 1 Hz 闪 / 三闪。
 * @owner   电控B
 */

#ifndef HS_LED_H
#define HS_LED_H

#include <stdint.h>

/** 单个 LED 的显示模式 */
typedef enum
{
    HS_LED_OFF = 0,     /**< 常灭 */
    HS_LED_ON,          /**< 常亮 */
    HS_LED_BLINK_8HZ,   /**< 8 Hz 快闪（候选待确认） */
    HS_LED_BLINK_1HZ,   /**< 1 Hz 慢闪 */
    HS_LED_FLASH3       /**< 快闪 3 次后回到 OFF（按键被拒） */
} HsLedMode_t;

/** 初始化 13 路 GPIO */
void Hs_Led_Init(void);

/**
 * @brief 设置某个 LED 的模式
 * @param idx  LED 索引（HS_LED_xxx）
 * @param mode 模式
 */
void Hs_Led_Set(uint8_t idx, HsLedMode_t mode);

/** 取某个 LED 当前模式 */
HsLedMode_t Hs_Led_Get(uint8_t idx);

/** 1 ms 调一次，推进闪烁 */
void Hs_Led_Tick1ms(void);

#endif /* HS_LED_H */
