/**
 * @file    bringup.c
 * @brief   最小启动自检：只闪开发板自带的 LED（PC13），不碰任何外设
 * @owner   B 线
 *
 * 用途：把"芯片到底有没有在跑我们写的程序"和"OLED 接线对不对"彻底分开。
 *   - 蓝板（STM32F103C8T6 最小系统板）板载 LED 在 PC13，低电平点亮
 *   - 本函数只配 PC13 + 每 500 ms 翻转一次，不初始化 OLED / 按键 / 摇杆 / LoRa / 看门狗
 *
 * 判定：
 *   绿灯 1 Hz 闪 -> 芯片在跑我们的代码，工具链/启动/时钟都没问题
 *   绿灯不闪    -> 芯片没执行到我们的代码（BOOT0、晶振、芯片本身）
 */

#include "bringup.h"

#include "main.h"

void Handset_Bringup_Blink(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();

    gpio.Pin   = GPIO_PIN_13;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &gpio);

    /* 上电先把灯点亮 1 秒，表示"程序已经跑到这里" */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
    HAL_Delay(1000U);

    while (1)
    {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        HAL_Delay(500U);
    }
}
