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

/** 一阶平滑后的值，避免摇杆抖动 */
static int32_t s_filtered_value[2];

#define HANDSET_JOY_CAL_MS       200U   /**< 上电静置校准时长 */
#define HANDSET_JOY_DEADZONE     5      /**< 死区，|v| < 5 输出 0 */

/* 一阶滤波权重：旧值留多少、新值占多少。比例随便定，除数自动按两者之和算。 */
#define HANDSET_JOY_FILT_OLD_PCT 75U    /**< 旧值权重 75% */
#define HANDSET_JOY_FILT_NEW_PCT 25U    /**< 新值权重 25% */

#define HANDSET_JOY_RAW_MAX      4095   /**< 12 位 ADC 满量程 */

void Handset_Joy_Init(void)
{
    uint32_t sum[2] = {0U, 0U};
    uint32_t i;

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)s_adc_raw, 2U);

    /* 循环模式下 DMA 不需要传输完成中断：HAL 会自动开启，这里关掉，
     * 否则每秒 7 万多次中断白烧 10~15% CPU。 */
    if (hadc1.DMA_Handle != 0)
    {
        __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_TC);
    }

    /* 等 DMA 把第一轮数据写进 s_adc_raw */
    HAL_Delay(5U);

    /* 静置校准：连续采 HANDSET_JOY_CAL_MS 次（每次间隔 1 ms），取平均当中心。
     * 这里故意阻塞约 200 ms：上电时没有别的活要干，标定完再返回，语义更简单。 */
    for (i = 0U; i < HANDSET_JOY_CAL_MS; i++)
    {
        sum[0] += (uint32_t)s_adc_raw[0];
        sum[1] += (uint32_t)s_adc_raw[1];
        HAL_Delay(1U);
    }

    s_center_value[0] = (uint16_t)(sum[0] / HANDSET_JOY_CAL_MS);
    s_center_value[1] = (uint16_t)(sum[1] / HANDSET_JOY_CAL_MS);

    /* 滤波初值直接用中心，避免上电第一拍跳变 */
    s_filtered_value[0] = (int32_t)s_center_value[0];
    s_filtered_value[1] = (int32_t)s_center_value[1];
}

/**
 * @brief 把一个 12 位原始值归一化到 -100~100
 * @param value  平滑后的原始值
 * @param center 该轴的中心值
 * @return -100~100
 */
static int8_t Handset_Joy_Convert(int32_t value, uint16_t center)
{
    int32_t span;
    int32_t out;

    /* 以中心为界，两边各用各的量程归一化（摇杆机械行程不一定对称）。
     * span 恒 >= 0，只在校准期间摇杆正好压到端点时为 0，这里只是防除以零。 */
    if (value >= (int32_t)center)
    {
        span = HANDSET_JOY_RAW_MAX - (int32_t)center;
        out  = (span > 0) ? ((value - (int32_t)center) * HANDSET_JOY_OUTPUT_MAX) / span : 0;
    }
    else
    {
        span = (int32_t)center;
        out  = (span > 0) ? ((value - (int32_t)center) * HANDSET_JOY_OUTPUT_MAX) / span : 0;
    }

    if (out > HANDSET_JOY_OUTPUT_MAX)
    {
        out = HANDSET_JOY_OUTPUT_MAX;
    }
    else if (out < -HANDSET_JOY_OUTPUT_MAX)
    {
        out = -HANDSET_JOY_OUTPUT_MAX;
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
                     + ((int32_t)s_adc_raw[i] * (int32_t)HANDSET_JOY_FILT_NEW_PCT))
                     / (int32_t)(HANDSET_JOY_FILT_OLD_PCT + HANDSET_JOY_FILT_NEW_PCT);
    }

    /* PA0 = 前后(vx)，PA1 = 左右(vy)；协议约定 +vx 前、+vy 左 */
    g_handset_state.vx = Handset_Joy_Convert(s_filtered_value[0], s_center_value[0]);
    g_handset_state.vy = Handset_Joy_Convert(s_filtered_value[1], s_center_value[1]);
}

void Handset_Joy_GetCenter(uint16_t *cx, uint16_t *cy)
{
    if ((cx != 0) && (cy != 0))
    {
        *cx = s_center_value[0];
        *cy = s_center_value[1];
    }
}
