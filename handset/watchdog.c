/**
 * @file    watchdog.c
 * @brief   IWDG 看门狗（直接操作寄存器，不依赖 HAL 的 IWDG 模块）。
 * @owner   电控B
 *
 * 为什么不用 HAL_IWDG_Init：
 *   本工程的 CubeMX 没生成 IWDG，stm32f1xx_hal_conf.h 里没开 HAL_IWDG_MODULE_ENABLED。
 *   IWDG 只有 4 个寄存器，直接写更省事，也不用改生成的构建文件。
 *
 * 参数（STM32F103，LSI 标称 40 kHz）：
 *   预分频 /64  → 625 Hz
 *   重装 625    → 1.0 s
 *   注意 LSI 精度差（手册给的范围很宽），实际超时可能 0.5~1.5 s，别按精确 1 s 算。
 *
 * 一旦启动无法关闭，只能复位；调试时靠 DBGMCU 的 IWDG freeze 才不会被断点打断就复位。
 */

#include "watchdog.h"

#include "main.h"

#include "config.h"

#if (HANDSET_USE_IWDG != 0)

/* IWDG 寄存器密钥（参考手册 RM0008 §19） */
#define WDG_KEY_START      0x0000CCCCU   /**< 启动 IWDG */
#define WDG_KEY_UNLOCK     0x00005555U   /**< 允许写 PR / RLR */
#define WDG_KEY_FEED       0x0000AAAAU   /**< 重装计数器 */

/* 预分频：PR = 4 → LSI / 64 */
#define WDG_PR_DIV64       0x00000004U

void Handset_Watchdog_Init(void)
{
    /* 调试器把核心停住时冻结 IWDG，否则一打断点就复位，没法调试 */
    DBGMCU->CR |= (uint32_t)DBGMCU_CR_DBG_IWDG_STOP;

    IWDG->KR  = WDG_KEY_START;
    IWDG->KR  = WDG_KEY_UNLOCK;
    IWDG->PR  = WDG_PR_DIV64;
    IWDG->RLR = (uint32_t)HANDSET_IWDG_RELOAD;

    /* 等 PR/RLR 真正写进去（SR 清零表示完成） */
    while (IWDG->SR != 0U)
    {
    }

    IWDG->KR = WDG_KEY_FEED;
}

void Handset_Watchdog_Feed(void)
{
    IWDG->KR = WDG_KEY_FEED;
}

#else

void Handset_Watchdog_Init(void)
{
}

void Handset_Watchdog_Feed(void)
{
}

#endif /* HANDSET_USE_IWDG */
