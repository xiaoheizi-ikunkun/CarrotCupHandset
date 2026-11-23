/**
 * @file    key.c
 * @brief   4x4 按键矩阵 + 独立键（摇杆按压）扫描、消抖、事件队列。
 * @owner   电控B
 *
 * 行线开漏输出：拉低选中，置高 = 释放（高阻），避免多键按下时两条行线互怼。
 * 列线内部上拉：读到 0 = 按下。
 * 无二极管，三键成 L 会出鬼键：一轮里 ≥3 个闭合就整轮丢弃，沿用上一轮。
 */

#include "key.h"
#include "board.h"
#include "cfg.h"

/** 行/列引脚表（行序照原理图：R1=PB12, R2=PB13, R3=PB15, R4=PB14） */
static const uint16_t s_rows[HS_MATRIX_ROWS] = HS_ROW_PINS;
static const uint16_t s_cols[HS_MATRIX_COLS] = HS_COL_PINS;

/** 每个键的消抖移位历史（低 HS_KEY_DEBOUNCE_MS 位有效） */
static uint16_t s_hist[KID_TOTAL];

/** 消抖后的稳定状态 */
static uint8_t s_down[KID_TOTAL];

/** 上一次矩阵扫描结果（鬼键兜底用） */
static uint16_t s_last_bits;

/* 事件队列 */
#define HS_EVT_QUEUE_LEN    16U
static uint8_t s_q_kid[HS_EVT_QUEUE_LEN];
static uint8_t s_q_down[HS_EVT_QUEUE_LEN];
static uint8_t s_q_head;
static uint8_t s_q_tail;

/**
 * @brief 入队一个事件
 * @param kid  键号
 * @param down 1 = 按下
 * @note  队列满时丢新事件，不覆盖旧事件
 */
static void Hs_Key_Push(uint8_t kid, uint8_t down)
{
    uint8_t next = (uint8_t)((s_q_head + 1U) % HS_EVT_QUEUE_LEN);

    if (next == s_q_tail)
    {
        return;
    }

    s_q_kid[s_q_head] = kid;
    s_q_down[s_q_head] = down;
    s_q_head = next;
}

/**
 * @brief 扫一遍矩阵
 * @return 16 位按键位图（bit = 行*4 + 列）
 */
static uint16_t Hs_Key_ScanMatrix(void)
{
    uint16_t bits = 0U;
    uint16_t idr;
    uint8_t r;
    uint8_t c;
    volatile uint32_t wait;

    for (r = 0U; r < (uint8_t)HS_MATRIX_ROWS; r++)
    {
        HAL_GPIO_WritePin(HS_ROW_PORT, s_rows[r], GPIO_PIN_RESET);

        /* 等行列电平稳定（72 MHz 下几十个循环足够） */
        for (wait = 0U; wait < 60U; wait++)
        {
        }

        idr = (uint16_t)HS_COL_PORT->IDR;

        for (c = 0U; c < (uint8_t)HS_MATRIX_COLS; c++)
        {
            if ((idr & s_cols[c]) == 0U)
            {
                bits |= (uint16_t)(1U << ((r * 4U) + c));
            }
        }

        HAL_GPIO_WritePin(HS_ROW_PORT, s_rows[r], GPIO_PIN_SET);
    }

    return bits;
}

/**
 * @brief 数位图里有几个 1
 */
static uint8_t Hs_Key_PopCount(uint16_t bits)
{
    uint8_t n = 0U;

    while (bits != 0U)
    {
        n = (uint8_t)(n + (bits & 1U));
        bits >>= 1;
    }

    return n;
}

void Hs_Key_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t k;

    /* 行线改成开漏输出，空闲时释放（高阻） */
    gpio.Pin = HS_ROW_MASK;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HS_ROW_PORT, &gpio);

    HAL_GPIO_WritePin(HS_ROW_PORT, HS_ROW_MASK, GPIO_PIN_SET);

    for (k = 0U; k < (uint8_t)KID_TOTAL; k++)
    {
        s_hist[k] = 0U;
        s_down[k] = 0U;
    }

    s_last_bits = 0U;
    s_q_head = 0U;
    s_q_tail = 0U;
}

void Hs_Key_Scan1ms(void)
{
    uint16_t bits = Hs_Key_ScanMatrix();
    uint32_t state;
    uint16_t window;
    uint8_t k;

    /* 无二极管：3 键以上同时闭合会产生鬼键，整轮丢弃 */
    if ((Hs_Key_PopCount(bits) >= 3U) && (HS_MATRIX_HAS_DIODES == 0))
    {
        bits = s_last_bits;
    }

    s_last_bits = bits;

    /* 矩阵 16 位 + 摇杆按压（PA15，低有效） */
    state = (uint32_t)bits;

    if (HAL_GPIO_ReadPin(HS_JOYBTN_PORT, HS_JOYBTN_PIN) == GPIO_PIN_RESET)
    {
        state |= (1UL << KID_JOYBTN);
    }

    for (k = 0U; k < (uint8_t)KID_TOTAL; k++)
    {
        s_hist[k] = (uint16_t)((s_hist[k] << 1) | (uint16_t)((state >> k) & 1U));
        window = (uint16_t)(s_hist[k] & 0x03FFU);

        if ((window == 0x03FFU) && (s_down[k] == 0U))
        {
            s_down[k] = 1U;
            Hs_Key_Push(k, 1U);
        }
        else if ((window == 0x0000U) && (s_down[k] != 0U))
        {
            s_down[k] = 0U;
            Hs_Key_Push(k, 0U);
        }
    }
}

uint8_t Hs_Key_PopEvent(uint8_t *kid, uint8_t *down)
{
    if (s_q_tail == s_q_head)
    {
        return 0U;
    }

    *kid = s_q_kid[s_q_tail];
    *down = s_q_down[s_q_tail];
    s_q_tail = (uint8_t)((s_q_tail + 1U) % HS_EVT_QUEUE_LEN);

    return 1U;
}

uint8_t Hs_Key_IsDown(uint8_t kid)
{
    if (kid >= (uint8_t)KID_TOTAL)
    {
        return 0U;
    }

    return s_down[kid];
}

uint16_t Hs_Key_RawBits(void)
{
    return s_last_bits;
}
