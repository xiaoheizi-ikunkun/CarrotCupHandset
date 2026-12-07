/**
 * @file    led.c
 * @brief   13 路 LED 状态机实现。
 * @owner   电控B
 */

#include "led.h"
#include "board.h"

/** 端口与引脚表 */
static GPIO_TypeDef *const s_led_ports[HANDSET_LED_NUM] = HANDSET_LED_PORTS;
static const uint16_t s_led_pins[HANDSET_LED_NUM] = HANDSET_LED_PINS;

/** 每个 LED 的模式与计时 */
static HandsetLedMode_t s_current_mode[HANDSET_LED_NUM];
static uint16_t s_elapsed_milliseconds[HANDSET_LED_NUM];

/**
 * @brief 写一个 LED 的亮灭
 * @param idx LED 索引
 * @param on  1 = 点亮
 */
static void Handset_Led_Write(uint8_t idx, uint8_t on)
{
    HAL_GPIO_WritePin(s_led_ports[idx], s_led_pins[idx],
                      (on == 0U) ? HANDSET_LED_OFF_LEVEL : HANDSET_LED_ON_LEVEL);
}

void Handset_Led_Init(void)
{
    uint8_t i;

    for (i = 0U; i < (uint8_t)HANDSET_LED_NUM; i++)
    {
        s_current_mode[i] = HANDSET_LED_OFF;
        s_elapsed_milliseconds[i] = 0U;
        Handset_Led_Write(i, 0U);
    }
}

void Handset_Led_SetMode(uint8_t idx, HandsetLedMode_t mode)
{
    if (idx >= (uint8_t)HANDSET_LED_NUM)
    {
        return;
    }

    s_current_mode[idx] = mode;
    s_elapsed_milliseconds[idx] = 0U;
}

void Handset_Led_Tick1ms_Update(void)
{
    uint8_t i;
    uint8_t on;

    for (i = 0U; i < (uint8_t)HANDSET_LED_NUM; i++)
    {
        switch (s_current_mode[i])
        {
            case HANDSET_LED_ON:
                on = 1U;
                break;

            case HANDSET_LED_BLINK_8HZ:
                s_elapsed_milliseconds[i] = (uint16_t)((s_elapsed_milliseconds[i] + 1U) % 125U);
                on = (s_elapsed_milliseconds[i] < 62U) ? 1U : 0U;
                break;

            case HANDSET_LED_BLINK_1HZ:
                s_elapsed_milliseconds[i] = (uint16_t)((s_elapsed_milliseconds[i] + 1U) % 1000U);
                on = (s_elapsed_milliseconds[i] < 500U) ? 1U : 0U;
                break;

            case HANDSET_LED_BLINK_8HZ_BURST:
                /* 500 ms 一个周期：
                 *   前 350 ms 里按 8 Hz 闪（125 ms 周期、62 ms 亮）
                 *   后 150 ms 熄灭
                 * 和连续 8 Hz 摆在一起，肉眼能明显区分"一阵一阵"。 */
                s_elapsed_milliseconds[i] = (uint16_t)((s_elapsed_milliseconds[i] + 1U) % 500U);
                if (s_elapsed_milliseconds[i] < 350U)
                {
                    on = ((s_elapsed_milliseconds[i] % 125U) < 62U) ? 1U : 0U;
                }
                else
                {
                    on = 0U;
                }
                break;

            case HANDSET_LED_FLASH3:
                /* 250 ms 一个周期，闪 3 次共 750 ms，然后熄灭 */
                s_elapsed_milliseconds[i]++;
                if (s_elapsed_milliseconds[i] < 750U)
                {
                    on = ((s_elapsed_milliseconds[i] % 250U) < 125U) ? 1U : 0U;
                }
                else
                {
                    s_current_mode[i] = HANDSET_LED_OFF;
                    on = 0U;
                }
                break;

            case HANDSET_LED_OFF:
            default:
                on = 0U;
                break;
        }

        Handset_Led_Write(i, on);
    }
}
