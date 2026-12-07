/**
 * @file    joy.c
 * @brief   双摇杆采样与归一化（左杆 vx/vy，右杆 vx2/vy2）。
 * @owner   电控B（A 侧）
 *
 * 流程：ADC1 四通道 DMA 循环落点 → 一阶滤波 → 上电 200 ms 取中心
 *       → 以中心为界归一化到 ±100 → 死区 ±5。
 *
 * 依据：
 *   协议 V2.0 §二 摇杆字段：vx/vy/vx2/vy2 各 -100~+100
 *   协议 V2.0 §八 手柄侧行为：静置 200 ms 取中心、一阶滤波 新 75% / 旧 25%、死区 ±5
 *   改板方案 rev4 §2：右杆 X→PA6(IN6)、Y→PA7(IN7)
 */

#include "joy.h"
#include "board.h"
#include "config.h"
#include "handset_state.h"
#include "adc.h"
#include "tick.h"

/** 轴数：左杆 X/Y + 右杆 X/Y */
#define HANDSET_JOY_AXIS_NUM        4U

/** DMA 落点：0=vx(PA0) 1=vy(PA1) 2=vx2(PA6) 3=vy2(PA7) */
static volatile uint16_t s_adc_raw[HANDSET_JOY_AXIS_NUM];

/** 中心值（上电校准得到，四轴各一份） */
static uint16_t s_center_value[HANDSET_JOY_AXIS_NUM];

/** 一阶平滑后的值，避免摇杆抖动 */
static int32_t s_filtered_value[HANDSET_JOY_AXIS_NUM];

#define HANDSET_JOY_CAL_MS       200U   /**< 上电静置校准时长 */
#define HANDSET_JOY_DEADZONE     5      /**< 死区，|v| < 5 输出 0 */

/* 一阶滤波权重：旧值留多少、新值占多少。比例随便定，除数自动按两者之和算。
 * 协议 V2.1 §九 明确：新值 75% / 旧值 25%（V2.0 文档里也是这么写的）。 */
#define HANDSET_JOY_FILT_OLD_PCT 25U    /**< 旧值权重 25% */
#define HANDSET_JOY_FILT_NEW_PCT 75U    /**< 新值权重 75% */

#define HANDSET_JOY_RAW_MAX      4095   /**< 12 位 ADC 满量程 */

void Handset_Joy_Init(void)
{
    uint32_t sum[HANDSET_JOY_AXIS_NUM] = {0U, 0U, 0U, 0U};
    uint32_t i;
    uint8_t  axis;

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)s_adc_raw, (uint32_t)HANDSET_JOY_AXIS_NUM);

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
        for (axis = 0U; axis < HANDSET_JOY_AXIS_NUM; axis++)
        {
            sum[axis] += (uint32_t)s_adc_raw[axis];
        }

        HAL_Delay(1U);
    }

    for (axis = 0U; axis < HANDSET_JOY_AXIS_NUM; axis++)
    {
        s_center_value[axis] = (uint16_t)(sum[axis] / HANDSET_JOY_CAL_MS);

        /* 滤波初值直接用中心，避免上电第一拍跳变 */
        s_filtered_value[axis] = (int32_t)s_center_value[axis];
    }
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

/**
 * @brief 右杆方向取反（装配方向与协议约定不一致时用，见 board.h）
 */
static int8_t Handset_Joy_ApplyInvert(int8_t value, uint8_t invert)
{
    return (invert != 0U) ? (int8_t)(-value) : value;
}

void Handset_Joy_Update(void)
{
    uint8_t axis;

    for (axis = 0U; axis < HANDSET_JOY_AXIS_NUM; axis++)
    {
        /* 一阶低通，滤掉 ADC 噪声 */
        s_filtered_value[axis] = ((s_filtered_value[axis] * (int32_t)HANDSET_JOY_FILT_OLD_PCT)
                     + ((int32_t)s_adc_raw[axis] * (int32_t)HANDSET_JOY_FILT_NEW_PCT))
                     / (int32_t)(HANDSET_JOY_FILT_OLD_PCT + HANDSET_JOY_FILT_NEW_PCT);
    }

    /* 左杆：PA0 = 前后(vx)，PA1 = 左右(vy)；协议约定 +vx 前、+vy 左 */
    g_handset_state.vx = Handset_Joy_Convert(s_filtered_value[0], s_center_value[0]);
    g_handset_state.vy = Handset_Joy_Convert(s_filtered_value[1], s_center_value[1]);

    /* 右杆：PA6 = 上下(vx2)，PA7 = 左右(vy2)
     * 协议约定 +vx2 = 高度上升（默认）/ 脉宽增大（单控），+vy2 = 夹爪闭合 */
    g_handset_state.vx2 = Handset_Joy_ApplyInvert(
                              Handset_Joy_Convert(s_filtered_value[2], s_center_value[2]),
                              (uint8_t)HANDSET_JOY_VX2_INVERT);
    g_handset_state.vy2 = Handset_Joy_ApplyInvert(
                              Handset_Joy_Convert(s_filtered_value[3], s_center_value[3]),
                              (uint8_t)HANDSET_JOY_VY2_INVERT);
}

void Handset_Joy_GetCenter(uint16_t *cx, uint16_t *cy, uint16_t *cx2, uint16_t *cy2)
{
    if (cx != 0)
    {
        *cx = s_center_value[0];
    }

    if (cy != 0)
    {
        *cy = s_center_value[1];
    }

    if (cx2 != 0)
    {
        *cx2 = s_center_value[2];
    }

    if (cy2 != 0)
    {
        *cy2 = s_center_value[3];
    }
}
