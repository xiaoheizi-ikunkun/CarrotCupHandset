/**
 * @file    emergency_stop.c
 * @brief   急停键（PA8）：锁存 + 同键长按解锁。
 * @owner   硬件（B 线）
 *
 * 行为（详细约定见 emergency_stop.h）：
 *   1. 按下（下降沿，消抖后）  -> 锁存，bit1 = 1
 *   2. 锁存期间松开一次        -> 允许解锁
 *   3. 再按住 ≥2 s             -> 解锁，bit1 = 0
 *   4. 解锁后必须松开          -> 才能再次锁存
 *
 * 为什么 Init 里改 GPIO：
 *   CubeMX 生成的是 GPIO_MODE_IT_RISING + GPIO_NOPULL（gpio.c:102-103）。
 *   按键接地时按下是下降沿，配上升沿根本不会触发；NOPULL 松开后还会悬空。
 *   这里运行时改成 IT_RISING_FALLING + PULLUP，
 *   边沿极性不依赖猜测，内部上拉保证松开是确定的高电平。
 *
 * 注意：本文件实现了 HAL_GPIO_EXTI_Callback 这个全局回调。
 *       以后若还有别的 EXTI 引脚，需要在这里加分支，不要另开同名函数。
 *
 * ================= 电控要改的地方 =================
 *   - 解锁时长：HANDSET_ESTOP_UNLOCK_MS（在 emergency_stop.h）
 *   - 灯效：led_map.c 的「预留灯」分支
 *   - 协议 V1.7 §7 的预留灯那一行需要补"急停锁存时常亮"
 */
#include <stdio.h>

#include "emergency_stop.h"

#include "main.h"

#include "board.h"
#include "handset_state.h"
#include "led.h"

/* ============ 临时诊断：PA8 电平可视化（诊断完改回 0）============
 * 1 = 把"反馈灯"临时当 PA8 指示灯：按下亮、松开灭
 *     用于判断按键到底有没有把 PA8 拉低（不依赖串口）
 * 0 = 恢复正式行为 */
#ifndef HANDSET_ESTOP_DEBUG
#define HANDSET_ESTOP_DEBUG     0
#endif

/** 1 = 急停锁存中（volatile：EXTI 回调和主循环都会读写） */
static volatile uint8_t s_latched;

/** 连续低电平毫秒数，消抖和长按计时共用 */
static volatile uint16_t s_low_ms;

/** 锁存期间松开过一次，允许长按解锁 */
static volatile uint8_t s_armed;

/** 解锁后还没松开，禁止再次锁存 */
static volatile uint8_t s_wait_release;

/** 消抖后的按下状态（用于取下降沿） */
static uint8_t s_pressed;

/**
 * @brief 把锁存状态同步到「急停标志」
 * @note  2026-12-03 重构：不再读-改-写 g_handset_state.btn_high，
 *        改为写 handset_state.c 里的独立标志（单字节写，中断里也能安全调用）。
 *        组帧时由 frame_tx.c 把标志并入 btn_high.bit1，那里是唯一合成点。
 */
static void EmergencyStop_Apply(void)
{
    Handset_State_SetEstop((s_latched != 0U) ? 1U : 0U);
}

/**
 * @brief 读 PA8 原始电平
 * @return 1 = 按下（低电平）
 */
static uint8_t EmergencyStop_RawPressed(void)
{
    return (HAL_GPIO_ReadPin(HANDSET_ESTOP_PORT, HANDSET_ESTOP_PIN) == GPIO_PIN_RESET) ? 1U : 0U;
}

void Handset_EmergencyStop_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin   = HANDSET_ESTOP_PIN;
    gpio.Mode  = GPIO_MODE_IT_RISING_FALLING;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HANDSET_ESTOP_PORT, &gpio);

    /* EXTI9_5 的优先级和使能已由 MX_GPIO_Init() 配好，这里不动 */

    s_latched      = 0U;
    s_low_ms       = 0U;
    s_armed        = 0U;
    s_wait_release = 0U;
    s_pressed      = 0U;

    /* 上电就按着：安全优先，直接锁存 */
    if (EmergencyStop_RawPressed() != 0U)
    {
        s_latched  = 1U;
        s_low_ms   = HANDSET_ESTOP_DEBOUNCE_MS;
        s_pressed  = 1U;
    }

    EmergencyStop_Apply();

#if HANDSET_ESTOP_DEBUG
    printf("PA8 init=%u\r\n", (unsigned)EmergencyStop_RawPressed());
#endif
}

void Handset_EmergencyStop_Update(void)
{
    uint8_t raw = EmergencyStop_RawPressed();
    uint8_t pressed;

    /* 1. 连续低电平计数（消抖 + 长按共用） */
    if (raw != 0U)
    {
        if (s_low_ms < 0xFFFFU)
        {
            s_low_ms++;
        }
    }
    else
    {
        s_low_ms = 0U;
    }

    pressed = (s_low_ms >= HANDSET_ESTOP_DEBOUNCE_MS) ? 1U : 0U;

    /* 2. 锁存中：松开一次后可长按解锁 */
    if (s_latched != 0U)
    {
        if (raw == 0U)
        {
            s_armed = 1U;
        }
        else if ((s_armed != 0U) && (s_low_ms >= HANDSET_ESTOP_UNLOCK_MS))
        {
            s_latched      = 0U;
            s_armed        = 0U;
            s_wait_release = 1U;
            s_low_ms       = 0U;
        }
        else
        {
            /* 还在计时 */
        }
    }
    /* 3. 未锁存：消抖后的下降沿触发锁存 */
    else
    {
        if (raw == 0U)
        {
            s_wait_release = 0U;
        }

        if ((s_wait_release == 0U) && (pressed != 0U) && (s_pressed == 0U))
        {
            s_latched = 1U;
            s_armed   = 0U;
        }
    }

    s_pressed = pressed;
    EmergencyStop_Apply();

#if HANDSET_ESTOP_DEBUG
    {
        static uint8_t s_dbg_last = 0xFFU;

        if (pressed != s_dbg_last)
        {
            s_dbg_last = pressed;
            printf("PA8=%u\r\n", (unsigned)pressed);

            /* 反馈灯直接跟 PA8 电平：按下亮、松开灭 */
            Handset_Led_SetMode(HANDSET_LED_FEEDBACK,
                                (pressed != 0U) ? HANDSET_LED_ON : HANDSET_LED_OFF);
        }
    }
#endif
}

uint8_t Handset_EmergencyStop_IsLatched(void)
{
    return (s_latched != 0U) ? 1U : 0U;
}

/**
 * @brief HAL 的 EXTI 总回调（覆盖 weak 版本）
 * @note  只为把"按下"这一下做到微秒级响应，勾锁存本身幂等；
 *        解锁计时放在 1 ms 的 Update 里做。
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin != HANDSET_ESTOP_PIN)
    {
        return;
    }

    /* 任何边沿（按下/松开）都说明按键被动过：只要没锁存、也不是解锁后等松开，
     * 就锁存。原来只在“中断回来时还按着”才锁，极短的按下会被漏掉
     * （中断执行时按键已松开 → RawPressed()==0 → 不锁）。 */
    if ((s_latched == 0U) && (s_wait_release == 0U))
    {
        s_latched = 1U;
        s_armed   = 0U;
        EmergencyStop_Apply();
    }
}
