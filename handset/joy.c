/**
 * @file    joy.c
 * @brief   双摇杆采样与归一化（左杆 vx/vy，右杆 vx2/vy2）
 * @owner   电控B（A 侧）
 *
 * 流程：ADC1 四通道**软件触发 + 轮询**读取 → 一阶滤波
 *       → 上电 200 ms 取中心 → 以中心为界归一化到 ±100 → 死区 ±5
 *
 * 依据：
 *   协议 V2.0 §二 摇杆字段：vx/vy/vx2/vy2 各 -100~+100
 *   协议 V2.0 §八 手柄侧行为：静置 200 ms 取中心、一阶滤波 新 75% / 旧 25%、死区 ±5
 *   改板方案 rev4 §2：右杆 X→PA6(IN6)、Y→PA7(IN7)
 *
 * 【2026-12-14 重大改动：从 DMA 改成轮询】
 *   现象：只要调用 HAL_ADC_Start_DMA()，OLED 就连"写屏"都失效（字库读不出来、
 *         屏幕全黑），停止 DMA 也不能恢复；探测版（不启 ADC）稳定 5 分钟。
 *   结论：这块板上"ADC + DMA 常驻搬运"与软件模拟 SPI 不能共存。
 *   改法：ADC 改成**单次扫描 + 软件触发 + 轮询**，读一次转一轮，
 *         不用 DMA、不开任何 ADC/DMA 中断，每次只占几十微秒。
 *   代价：每 1 ms 多花约 50 µs CPU（约 5%），换来显示稳定。
 *   注意：必须把 adc.c 里的 ContinuousConvMode 改成 DISABLE，
 *         否则轮询会和转换序列错位、读到同一个通道。
 */

#include "joy.h"
#include "board.h"
#include "config.h"
#include "handset_state.h"
#include "adc.h"
#include "tick.h"

/** 轴数：左杆 X/Y + 右杆 X/Y */
#define HANDSET_JOY_AXIS_NUM        4U

/** 轮询一次等待转换完成的最长时间（ms） */
#define HANDSET_JOY_POLL_TIMEOUT_MS 2U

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

/**
 * @brief 触发一轮四通道扫描并读回（软件触发，单次）
 * @param out 4 个通道的原始值，按 0=PA0 1=PA1 2=PA6 3=PA7 顺序
 * @note  读不到时保留 out 原值，绝不阻塞超过 HANDSET_JOY_POLL_TIMEOUT_MS
 */
static void Handset_Joy_AdcEnable(void)
{
    uint32_t guard;

    /* ADON 只置一次，之后一直保持上电；F1 的模拟部分要 tSTAB（约 1 ms） */
    ADC1->CR2 |= ADC_CR2_ADON;

    for (guard = 0U; guard < 30000U; guard++)
    {
        __NOP();
    }
}

static void Handset_Joy_ReadAll(uint16_t *out)
{
    /* F1 的 ADC_SR_EOC 其实是 ADC_SR_EOS（整组序列结束），
     * 所以不能"扫 4 通道 + 等 4 次 EOC"——第 2 次起就再也等不到了。
     * 改成：每次只选 1 个通道（序列长度 1），各自触发、各自等一次。 */
    static const uint8_t ch[HANDSET_JOY_AXIS_NUM] = {0U, 1U, 6U, 7U};
    uint8_t  i;
    uint32_t guard;

    for (i = 0U; i < HANDSET_JOY_AXIS_NUM; i++)
    {
        ADC1->SQR1 = 0U;                 /* L = 0 -> 1 个转换 */
        ADC1->SQR3 = (uint32_t)ch[i];    /* 只选这个通道 */

        ADC1->CR2 |= (ADC_CR2_SWSTART | ADC_CR2_EXTTRIG);

        guard = 0U;

        while (((ADC1->SR & ADC_SR_EOC) == 0U) && (guard < 200000U))
        {
            guard++;
        }

        out[i] = (uint16_t)(ADC1->DR & 0x0FFFU);
    }

    ADC1->SR = 0U;
}

void Handset_Joy_Init(void)
{
    uint32_t sum[HANDSET_JOY_AXIS_NUM] = {0U, 0U, 0U, 0U};
    uint32_t i;
    uint8_t  axis;
    uint16_t raw[HANDSET_JOY_AXIS_NUM];

    Handset_Joy_AdcEnable();

    /* 先把中心设成中点：万一 ADC 全程读不到，摇杆至少输出 0（不跳） */
    for (axis = 0U; axis < HANDSET_JOY_AXIS_NUM; axis++)
    {
        s_center_value[axis]   = (uint16_t)(HANDSET_JOY_RAW_MAX / 2);
        s_filtered_value[axis] = (int32_t)s_center_value[axis];
        s_adc_raw[axis]        = (uint16_t)s_center_value[axis];
    }

    /* 静置校准：连续采 HANDSET_JOY_CAL_MS 次（每次间隔 1 ms），取平均当中心 */
    for (i = 0U; i < HANDSET_JOY_CAL_MS; i++)
    {
        raw[0] = s_adc_raw[0];
        raw[1] = s_adc_raw[1];
        raw[2] = s_adc_raw[2];
        raw[3] = s_adc_raw[3];

        Handset_Joy_ReadAll(raw);

        for (axis = 0U; axis < HANDSET_JOY_AXIS_NUM; axis++)
        {
            sum[axis] += (uint32_t)raw[axis];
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
 * @param value 平滑后的原始值
 * @param center 该轴的中心值
 * @return -100~100
 */
static int8_t Handset_Joy_Convert(int32_t value, uint16_t center)
{
    int32_t span;
    int32_t out;

    /* 以中心为界，两边各用各的量程归一化（摇杆机械行程不一定对称） */
    if (value >= (int32_t)center)
    {
        span = (int32_t)HANDSET_JOY_RAW_MAX - (int32_t)center;

        if (span <= 0)
        {
            return 0;
        }

        out = ((value - (int32_t)center) * (int32_t)HANDSET_JOY_OUTPUT_MAX) / span;
    }
    else
    {
        span = (int32_t)center;

        if (span <= 0)
        {
            return 0;
        }

        out = ((value - (int32_t)center) * (int32_t)HANDSET_JOY_OUTPUT_MAX) / span;
    }

    if (out > (int32_t)HANDSET_JOY_OUTPUT_MAX)
    {
        out = (int32_t)HANDSET_JOY_OUTPUT_MAX;
    }

    if (out < -(int32_t)HANDSET_JOY_OUTPUT_MAX)
    {
        out = -(int32_t)HANDSET_JOY_OUTPUT_MAX;
    }

    /* 死区：中心附近的小抖动直接当 0 */
    if ((out < (int32_t)HANDSET_JOY_DEADZONE) && (out > -(int32_t)HANDSET_JOY_DEADZONE))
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
    uint16_t raw[HANDSET_JOY_AXIS_NUM];

    raw[0] = s_adc_raw[0];
    raw[1] = s_adc_raw[1];
    raw[2] = s_adc_raw[2];
    raw[3] = s_adc_raw[3];

    Handset_Joy_ReadAll(raw);

    for (axis = 0U; axis < HANDSET_JOY_AXIS_NUM; axis++)
    {
        s_adc_raw[axis] = raw[axis];

        /* 一阶低通，滤掉 ADC 噪声 */
        s_filtered_value[axis] = ((s_filtered_value[axis] * (int32_t)HANDSET_JOY_FILT_OLD_PCT)
                     + ((int32_t)s_adc_raw[axis] * (int32_t)HANDSET_JOY_FILT_NEW_PCT))
                     / (int32_t)(HANDSET_JOY_FILT_OLD_PCT + HANDSET_JOY_FILT_NEW_PCT);
    }

    /* 左杆：PA0 = 前后(vx)，PA1 = 左右(vy)；协议约定 +vx 前、+vy 左 */
    g_handset_state.vx = Handset_Joy_ApplyInvert(
                              Handset_Joy_Convert(s_filtered_value[0], s_center_value[0]),
                              (uint8_t)HANDSET_JOY_VX_INVERT);
    g_handset_state.vy = Handset_Joy_ApplyInvert(
                              Handset_Joy_Convert(s_filtered_value[1], s_center_value[1]),
                              (uint8_t)HANDSET_JOY_VY_INVERT);

    /* 右杆：PA6 = 上下(vx2)，PA7 = 左右(vy2)
     * 协议约定 +vx2 = 高度上升（默认）/ 脉宽增大（单控），+vy2 = 夹爪闭合 */
    g_handset_state.vx2 = Handset_Joy_ApplyInvert(
                              Handset_Joy_Convert(s_filtered_value[2], s_center_value[2]),
                              (uint8_t)HANDSET_JOY_VX2_INVERT);
    g_handset_state.vy2 = Handset_Joy_ApplyInvert(
                              Handset_Joy_Convert(s_filtered_value[3], s_center_value[3]),
                              (uint8_t)HANDSET_JOY_VY2_INVERT);
}

void Handset_Joy_GetRaw(uint16_t *r0, uint16_t *r1, uint16_t *r2, uint16_t *r3)
{
    if (r0 != 0) { *r0 = s_adc_raw[0]; }
    if (r1 != 0) { *r1 = s_adc_raw[1]; }
    if (r2 != 0) { *r2 = s_adc_raw[2]; }
    if (r3 != 0) { *r3 = s_adc_raw[3]; }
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
