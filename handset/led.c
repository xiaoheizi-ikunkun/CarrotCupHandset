/**
 * @file    led.c
 * @brief   13 路 LED 状态机实现。
 * @owner   电控B
 */

#include "led.h"
#include "board.h"

/** 端口与引脚表 */
static GPIO_TypeDef *const s_ports[HS_LED_NUM] = HS_LED_PORTS;
static const uint16_t s_pins[HS_LED_NUM] = HS_LED_PINS;

/** 每个 LED 的模式与计时 */
static HsLedMode_t s_mode[HS_LED_NUM];
static uint16_t s_tick[HS_LED_NUM];

/**
 * @brief 写一个 LED 的亮灭
 * @param idx LED 索引
 * @param on  1 = 点亮
 */
static void Hs_Led_Write(uint8_t idx, uint8_t on)
{
    HAL_GPIO_WritePin(s_ports[idx], s_pins[idx],
                      (on == 0U) ? HS_LED_OFF_LEVEL : HS_LED_ON_LEVEL);
}

void Hs_Led_Init(void)
{
    uint8_t i;

    for (i = 0U; i < (uint8_t)HS_LED_NUM; i++)
    {
        s_mode[i] = HS_LED_OFF;
        s_tick[i] = 0U;
        Hs_Led_Write(i, 0U);
    }
}

void Hs_Led_SetMode(uint8_t idx, HsLedMode_t mode)
{
    if (idx >= (uint8_t)HS_LED_NUM)
    {
        return;
    }

    s_mode[idx] = mode;
    s_tick[idx] = 0U;
}

void Hs_Led_Tick1ms_Update(void)
{
    uint8_t i;
    uint8_t on;

    for (i = 0U; i < (uint8_t)HS_LED_NUM; i++)
    {
        switch (s_mode[i])
        {
            case HS_LED_ON:
                on = 1U;
                break;

            case HS_LED_BLINK_8HZ:
                s_tick[i] = (uint16_t)((s_tick[i] + 1U) % 125U);
                on = (s_tick[i] < 62U) ? 1U : 0U;
                break;

            case HS_LED_BLINK_1HZ:
                s_tick[i] = (uint16_t)((s_tick[i] + 1U) % 1000U);
                on = (s_tick[i] < 500U) ? 1U : 0U;
                break;

            case HS_LED_FLASH3:
                /* 250 ms 一个周期，闪 3 次共 750 ms，然后熄灭 */
                s_tick[i]++;
                if (s_tick[i] < 750U)
                {
                    on = ((s_tick[i] % 250U) < 125U) ? 1U : 0U;
                }
                else
                {
                    s_mode[i] = HS_LED_OFF;
                    on = 0U;
                }
                break;

            case HS_LED_OFF:
            default:
                on = 0U;
                break;
        }

        Hs_Led_Write(i, on);
    }
}
