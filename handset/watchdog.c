/**
 * @file    watchdog.c
 * @brief   IWDG 看门狗（直接操作寄存器，不依赖 HAL 的 IWDG 模块）。
 * @owner   B 线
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
 * 2026-12-13 修正（实机排查）：
 *   1. 原来先写 0xCCCC 启动、再配 PR/RLR —— 启动瞬间用的是复位默认值
 *      （PR=0 → /4、RLR=0x0FFF），超时只有约 0.4 s；若随后的初始化稍有耽搁，
 *      芯片会在初始化途中被咬，表现成"烧完就连不上、外设也不亮"的复位死循环。
 *      现在改成：先解锁并配置 PR/RLR（此时看门狗还没跑），再启动。
 *   2. 原来 `while (IWDG->SR != 0U)` 没有上限，LSI 异常时会死等；
 *      现在加了计数上限，超时就往下走，绝不把启动流程卡死。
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

/* 等 PR/RLR 生效的最大轮询次数（约几百微秒量级，留足余量） */
#define WDG_SR_GUARD       200000UL

void Handset_Watchdog_Init(void)
{
    uint32_t guard;

    /* 调试器把核心停住时冻结 IWDG，否则一打断点就复位，没法调试 */
    DBGMCU->CR |= (uint32_t)DBGMCU_CR_DBG_IWDG_STOP;

    /* ---- 先配置，后启动：此时 IWDG 还没跑，不会有默认超时偷袭 ---- */
    IWDG->KR  = WDG_KEY_UNLOCK;
    IWDG->PR  = WDG_PR_DIV64;
    IWDG->RLR = (uint32_t)HANDSET_IWDG_RELOAD;

    /* 等 PR/RLR 真正写进去（SR 清零表示完成）；有上限，不会死等 */
    guard = 0UL;
    while ((IWDG->SR != 0U) && (guard < WDG_SR_GUARD))
    {
        guard++;
    }

    IWDG->KR = WDG_KEY_FEED;    /* 先喂一次，再从当前值开始计时 */
    IWDG->KR = WDG_KEY_START;   /* 此时 PR/RLR 已经是 /64、625 → 约 1 s */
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
