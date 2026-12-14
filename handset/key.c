/**
 * @file    key.c
 * @brief   4x4 按键矩阵 + 2 颗独立键扫描、消抖、事件队列。
 * @owner   电控B
 *
 * 行线开漏输出：拉低选中，置高 = 释放（高阻），避免多键按下时两条行线互怼。
 * 列线内部上拉：读到 0 = 按下。
 * 无二极管，三键成 L 会出鬼键：一轮里 ≥3 个闭合就整轮丢弃，沿用上一轮。
 *
 * 协议 V2.1（2026-12-02）：矩阵 16 格已满，新增的两个功能走独立脚：
 *   PA15（U2 第 38 脚）选下一个槽位、PC15（U2 第 4 脚）快速松爪，
 *   都是上拉输入、低 = 按下，和急停 PA8 同款接法，不加外部电阻。
 */

#include "key.h"
#include "board.h"
#include "config.h"

/** 行/列引脚表（行序照原理图：R1=PB12, R2=PB13, R3=PB14, R4=PB15） */
static const uint16_t s_rows[HANDSET_MATRIX_ROWS] = HANDSET_ROW_PINS;
static const uint16_t s_cols[HANDSET_MATRIX_COLS] = HANDSET_COL_PINS;

/** 每个键的消抖移位历史（低 HANDSET_KEY_DEBOUNCE_MS 位有效） */
static uint16_t s_debounce_history[KEY_ID_TOTAL];

/** 消抖后的稳定状态 */
static uint8_t s_pressed_state[KEY_ID_TOTAL];

/** 上一次矩阵扫描结果（鬼键兜底用） */
static uint16_t s_last_scan_bits;

/* 事件队列 */
#define HANDSET_EVENT_QUEUE_LENGTH    16U
static uint8_t s_event_queue_key_id[HANDSET_EVENT_QUEUE_LENGTH];
static uint8_t s_event_queue_pressed[HANDSET_EVENT_QUEUE_LENGTH];
static uint8_t s_event_queue_head;
static uint8_t s_event_queue_tail;

/**
 * @brief 入队一个事件
 * @param kid  键号
 * @param down 1 = 按下
 * @note  队列满时丢新事件，不覆盖旧事件
 */
volatile uint8_t g_key_debug_last = 0xFFU;
volatile uint16_t g_key_debug_bits = 0U;

static void Handset_Key_Push(uint8_t kid, uint8_t down)
{
    if (down != 0U) { g_key_debug_last = kid; }
    uint8_t next = (uint8_t)((s_event_queue_head + 1U) % HANDSET_EVENT_QUEUE_LENGTH);

    if (next == s_event_queue_tail)
    {
        return;
    }

    s_event_queue_key_id[s_event_queue_head] = kid;
    s_event_queue_pressed[s_event_queue_head] = down;
    s_event_queue_head = next;
}

/**
 * @brief 扫一遍矩阵
 * @return 16 位按键位图（bit = 行*4 + 列）
 */
static uint16_t Handset_Key_ScanMatrix(void)
{
    uint16_t bits = 0U;
    uint16_t idr;
    uint8_t r;
    uint8_t c;
    volatile uint32_t wait;

    for (r = 0U; r < (uint8_t)HANDSET_MATRIX_ROWS; r++)
    {
        HAL_GPIO_WritePin(HANDSET_ROW_PORT, s_rows[r], GPIO_PIN_RESET);

        /* 等行列电平稳定（72 MHz 下几十个循环足够） */
        for (wait = 0U; wait < 60U; wait++)
        {
        }

        idr = (uint16_t)HANDSET_COL_PORT->IDR;

        for (c = 0U; c < (uint8_t)HANDSET_MATRIX_COLS; c++)
        {
            if ((idr & s_cols[c]) == 0U)
            {
                bits |= (uint16_t)(1U << ((r * 4U) + c));
            }
        }

        HAL_GPIO_WritePin(HANDSET_ROW_PORT, s_rows[r], GPIO_PIN_SET);
    }

    /* 【列被直接拉低的兜底】2026-12-14：
     * 实测本板"列 1（PB3）"上的几颗键，按下时四行读到的都是低（M = 0x1111），
     * 说明该列被拉到了一个与"行选择"无关的低电平上。原来的防鬼键规则会
     * 把这种整轮丢弃，导致模式键完全没反应。
     * 这里先做兜底：某一列在 4 行里全为低 -> 收敛成"该列第 1 行"那一颗键，
     * 让它至少能正常触发（代价：该列其余几颗键会并到同一颗上）。 */
    for (c = 0U; c < (uint8_t)HANDSET_MATRIX_COLS; c++)
    {
        uint16_t colmask = (uint16_t)((1U << c) |
                                      (1U << (4U + c)) |
                                      (1U << (8U + c)) |
                                      (1U << (12U + c)));

        if ((bits & colmask) == colmask)
        {
            bits = (uint16_t)(bits & (uint16_t)~colmask);
            bits |= (uint16_t)(1U << c);
        }
    }

    return bits;
}

/**
 * @brief 数位图里有几个 1
 */
static uint8_t Handset_Key_PopCount(uint16_t bits)
{
    uint8_t n = 0U;

    while (bits != 0U)
    {
        n = (uint8_t)(n + (bits & 1U));
        bits >>= 1;
    }

    return n;
}

void Handset_Key_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t k;

    /* 行线改成开漏输出，空闲时释放（高阻） */
    gpio.Pin = HANDSET_ROW_MASK;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HANDSET_ROW_PORT, &gpio);

    HAL_GPIO_WritePin(HANDSET_ROW_PORT, HANDSET_ROW_MASK, GPIO_PIN_SET);

    /* V2.1 独立键：PA15 / PC15 上拉输入（低 = 按下） */
    gpio.Pin  = HANDSET_KEY_SLOT_NEXT_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(HANDSET_KEY_SLOT_NEXT_PORT, &gpio);

    gpio.Pin  = HANDSET_KEY_GRIP_RELEASE_PIN;
    HAL_GPIO_Init(HANDSET_KEY_GRIP_RELEASE_PORT, &gpio);

    for (k = 0U; k < (uint8_t)KEY_ID_TOTAL; k++)
    {
        s_debounce_history[k] = 0U;
        s_pressed_state[k] = 0U;
    }

    s_last_scan_bits = 0U;
    s_event_queue_head = 0U;
    s_event_queue_tail = 0U;
}

void Handset_Key_Scan1ms(void)
{
    uint16_t bits = Handset_Key_ScanMatrix();

    g_key_debug_bits = bits;
    uint32_t state;
    uint16_t window;
    uint8_t k;

    /* 无二极管：3 键以上同时闭合会产生鬼键，整轮丢弃 */
    if ((Handset_Key_PopCount(bits) >= 3U) && (HANDSET_MATRIX_HAS_DIODES == 0))
    {
        bits = s_last_scan_bits;
    }

    s_last_scan_bits = bits;

    /* 矩阵 16 位 + V2.1 的两颗独立键（低有效） */
    state = (uint32_t)bits;

    if (HAL_GPIO_ReadPin(HANDSET_KEY_SLOT_NEXT_PORT, HANDSET_KEY_SLOT_NEXT_PIN) == GPIO_PIN_RESET)
    {
        state |= (1UL << KEY_ID_SLOT_NEXT);
    }

    if (HAL_GPIO_ReadPin(HANDSET_KEY_GRIP_RELEASE_PORT, HANDSET_KEY_GRIP_RELEASE_PIN) == GPIO_PIN_RESET)
    {
        state |= (1UL << KEY_ID_GRIP_RELEASE);
    }

    for (k = 0U; k < (uint8_t)KEY_ID_TOTAL; k++)
    {
        s_debounce_history[k] = (uint16_t)((s_debounce_history[k] << 1) | (uint16_t)((state >> k) & 1U));
        window = (uint16_t)(s_debounce_history[k] & 0x03FFU);

        if ((window == 0x03FFU) && (s_pressed_state[k] == 0U))
        {
            s_pressed_state[k] = 1U;
            Handset_Key_Push(k, 1U);
        }
        else if ((window == 0x0000U) && (s_pressed_state[k] != 0U))
        {
            s_pressed_state[k] = 0U;
            Handset_Key_Push(k, 0U);
        }
    }
}

uint8_t Handset_Key_PopEvent(uint8_t *kid, uint8_t *down)
{
    if (s_event_queue_tail == s_event_queue_head)
    {
        return 0U;
    }

    *kid = s_event_queue_key_id[s_event_queue_tail];
    *down = s_event_queue_pressed[s_event_queue_tail];
    s_event_queue_tail = (uint8_t)((s_event_queue_tail + 1U) % HANDSET_EVENT_QUEUE_LENGTH);

    return 1U;
}

uint8_t Handset_Key_IsDown(uint8_t kid)
{
    if (kid >= (uint8_t)KEY_ID_TOTAL)
    {
        return 0U;
    }

    return s_pressed_state[kid];
}
