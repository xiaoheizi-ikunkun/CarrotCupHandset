/**
 * @file    joy.c
 * @brief   摇杆采样与归一化。
 * @owner   电控B（A 侧）
 *
 * 流程：ADC1 双通道 DMA 循环落点 → 一阶滤波 → 上电 200 ms 取中心
 *       → 以中心为界归一化到 ±100 → 死区 ±5。
 */

#include "joy.h"
#include "config.h"
#include "handset_state.h"
#include "adc.h"
#include "tick.h"

/** ADC DMA 落点：索引 0 = vx(PA0)，1 = vy(PA1) */
static volatile uint16_t s_adc_raw[2];

/** 中心值（上电校准得到） */
static uint16_t s_center_value[2];

/** 校准累加 */
static uint32_t s_calibration_sum[2];
static uint32_t s_calibration_count;
static uint8_t  s_calibration_ready;

/** 一阶平滑后的值，避免摇杆抖动 */
static int32_t s_filtered_value[2];

#define HANDSET_JOY_CAL_MS       200U   /**< 上电静置校准时长 */
#define HANDSET_JOY_DEADZONE     5      /**< 死区，|v| < 5 输出 0 */

/* 一阶滤波权重，两者之和必须是 100 */
#define HANDSET_JOY_FILT_OLD_PCT 75U    /**< 旧值权重 75% */
#define HANDSET_JOY_FILT_NEW_PCT 25U    /**< 新值权重 25% */

#define HANDSET_JOY_RAW_MAX      4095   /**< 12 位 ADC 满量程 */

void Handset_Joy_Init(void)
{
    s_calibration_sum[0] = 0U;
    s_calibration_sum[1] = 0U;
    s_calibration_count    = 0U;
    s_calibration_ready      = 0U;
    s_filtered_value[0]    = 2048;
    s_filtered_value[1]    = 2048;

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)s_adc_raw, 2U);
}

/**
 * @brief 把一个 12 位原始值归一化到 -100~100
 * @param value  平滑后的原始值
 * @param center 该轴的中心值
 * @return -100~100
 */
static int8_t Handset_Joy_Normalize(int32_t value, uint16_t center)
{
    int32_t span;
    int32_t out;

    if (value >= (int32_t)center)
    {
        span = HANDSET_JOY_RAW_MAX - (int32_t)center;
        out  = (span > 0) ? ((value - (int32_t)center) * 100) / span : 0;
    }
    else
    {
        span = (int32_t)center;
        out  = (span > 0) ? ((value - (int32_t)center) * 100) / span : 0;
    }

    if (out > 100)
    {
        out = 100;
    }
    else if (out < -100)
    {
        out = -100;
    }
    else if ((out < HANDSET_JOY_DEADZONE) && (out > -HANDSET_JOY_DEADZONE))
    {
        out = 0;
    }

    return (int8_t)out;
}

void Handset_Joy_Update(void)
{
    uint8_t i;

    for (i = 0U; i < 2U; i++)
    {
        /* 一阶低通，滤掉 ADC 噪声 */
        s_filtered_value[i] = ((s_filtered_value[i] * (int32_t)HANDSET_JOY_FILT_OLD_PCT)
                     + ((int32_t)s_adc_raw[i] * (int32_t)HANDSET_JOY_FILT_NEW_PCT)) / 100;
    }

    if (s_calibration_ready == 0U)
    {
        s_calibration_sum[0] += (uint32_t)s_filtered_value[0];
        s_calibration_sum[1] += (uint32_t)s_filtered_value[1];
        s_calibration_count++;

        if (s_calibration_count >= (HANDSET_JOY_CAL_MS * HANDSET_TICK_HZ / 1000U))
        {
            s_center_value[0] = (uint16_t)(s_calibration_sum[0] / s_calibration_count);
            s_center_value[1] = (uint16_t)(s_calibration_sum[1] / s_calibration_count);
            s_calibration_ready     = 1U;
        }

        g_handset_state.vx = 0;
        g_handset_state.vy = 0;
        return;
    }

    /* PA0 = 前后(vx)，PA1 = 左右(vy)；协议约定 +vx 前、+vy 左 */
    g_handset_state.vx = Handset_Joy_Normalize(s_filtered_value[0], s_center_value[0]);
    g_handset_state.vy = Handset_Joy_Normalize(s_filtered_value[1], s_center_value[1]);
}

uint8_t Handset_Joy_IsReady(void)
{
    return s_calibration_ready;
}

void Handset_Joy_GetCenter(uint16_t *cx, uint16_t *cy)
{
    if ((cx != 0) && (cy != 0))
    {
        *cx = s_center_value[0];
        *cy = s_center_value[1];
    }
}
