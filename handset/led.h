/**
 * @file    led.h
 * @brief   13 路 LED 状态机：常亮 / 灭 / 8 Hz 闪 / 1 Hz 闪 / 三闪。
 * @owner   电控B
 */

#ifndef HANDSET_LED_H
#define HANDSET_LED_H

#include <stdint.h>

/** 单个 LED 的显示模式 */
typedef enum
{
    HANDSET_LED_OFF = 0,     /**< 常灭 */
    HANDSET_LED_ON,          /**< 常亮 */
    HANDSET_LED_BLINK_8HZ,   /**< 8 Hz 快闪（候选待确认） */
    HANDSET_LED_BLINK_1HZ,   /**< 1 Hz 慢闪 */
    HANDSET_LED_FLASH3,      /**< 快闪 3 次后回到 OFF（按键被拒） */

    /** 断续 8 Hz：闪 350 ms、停 150 ms，周期 500 ms。
     *  用途：模式组里一颗灯要表示两个子模式时，
     *        第 1 个子模式用 BLINK_8HZ（连续），第 2 个用本模式（断续），
     *        这样候选时一眼能看出是哪一档。 */
    HANDSET_LED_BLINK_8HZ_BURST
} HandsetLedMode_t;

/** 初始化 13 路 GPIO */
void Handset_Led_Init(void);

/**
 * @brief 设置某个 LED 的模式
 * @param idx  LED 索引（HANDSET_LED_xxx）
 * @param mode 模式
 */
void Handset_Led_SetMode(uint8_t idx, HandsetLedMode_t mode);

/** 1 ms 调一次，推进闪烁 */
void Handset_Led_Tick1ms_Update(void);

#endif /* HANDSET_LED_H */
