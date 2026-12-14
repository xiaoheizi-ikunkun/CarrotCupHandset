/**
 * @file    oled_demo.c
 * @brief   OLED 状态页轮播演示（含机械臂脉宽镜像 + 动作分段回放）
 * @owner   B 线
 *
 * 调试页的数字由 arm_mirror 按主控同样的规则**真算**：
 *   摇杆积分 + 13 张动作分段表回放，不是写死的。
 */

#include "oled_demo.h"

#include "main.h"

#include "arm_mirror.h"
#include "config.h"
#include "oled.h"
#include "status_view.h"

/** 调试页每多少拍重画一次（100 ms） */
#define OLEDDEMO_REDRAW    10U

typedef struct
{
    uint8_t mode;
    uint8_t terrain;
    uint8_t slot;
    uint8_t link_ok;
    uint8_t estop;
    uint8_t btn_low;     /**< 本步开始时按下的低键（按下沿触发动作） */
    uint8_t btn_high;    /**< 本步开始时按下的高键（单控/槽位/松爪） */
    int8_t  ud;
    int8_t  lr;
    uint8_t fine;
    uint16_t ticks;      /**< 本步持续多少拍（10 ms/拍） */
} OledDemo_Step_t;

static const OledDemo_Step_t s_steps[] =
{
    /* 1  待命                          */ { 0U, 0U, 0U, 1U, 0U, 0x00U, 0x00U,   0,   0, 0U, 180U },
    /* 2  手动                          */ { 2U, 0U, 0U, 1U, 0U, 0x00U, 0x00U,   0,   0, 0U, 180U },
    /* 3  手动 + 颠簸                   */ { 2U, 1U, 0U, 1U, 0U, 0x00U, 0x00U,   0,   0, 0U, 180U },
    /* 4  选槽位 -> 2/2                 */ { 2U, 1U, 1U, 1U, 0U, 0x00U, 0x40U,   0,   0, 0U, 180U },
    /* 5  单控 1（底座）                */ { 2U, 1U, 1U, 1U, 0U, 0x00U, 0x04U,   0,   0, 0U, 180U },
    /* 6  单控 2（下臂）                */ { 2U, 1U, 1U, 1U, 0U, 0x00U, 0x08U,   0,   0, 0U, 180U },
    /* 7  单控 3（上臂）                */ { 2U, 1U, 1U, 1U, 0U, 0x00U, 0x10U,   0,   0, 0U, 180U },
    /* 8  自动                          */ { 1U, 0U, 0U, 1U, 0U, 0x00U, 0x20U,   0,   0, 0U, 180U },
    /* 9  臂调试：推上下 +80，脉宽涨     */ { 3U, 0U, 1U, 1U, 0U, 0x00U, 0x00U,  80,   0, 0U, 180U },
    /* 10 臂调试：按"夹取预备"，分段回放 */ { 3U, 0U, 1U, 1U, 0U, 0x01U, 0x00U,   0,   0, 0U, 420U },
    /* 11 臂调试：按"安全位"            */ { 3U, 0U, 1U, 1U, 0U, 0x04U, 0x00U,   0,   0, 0U, 380U },
    /* 12 底盘调试：推上下 -80           */ { 4U, 1U, 0U, 1U, 0U, 0x00U, 0x00U, -80,   0, 0U, 180U },
    /* 13 链路断                        */ { 2U, 1U, 1U, 0U, 0U, 0x00U, 0x00U,   0,   0, 0U, 180U },
    /* 14 急停锁存：整屏反白            */ { 2U, 1U, 1U, 1U, 1U, 0x00U, 0x00U,   0,   0, 0U, 150U }
};

/** 镜像的关节号 → 状态页的 single 口径（0 无 / 1 底座 / 2 下臂 / 3 上臂） */
static uint8_t OledDemo_SingleForDisplay(void)
{
    uint8_t s = ArmMirror_GetSingle();

    return (s < 4U) ? (uint8_t)(s + 1U) : 0U;
}

static void OledDemo_Fill(StatusView_State_t *st, const OledDemo_Step_t *step, uint16_t frame_cnt)
{
    uint8_t j;

    st->mode      = step->mode;
    st->terrain   = step->terrain;
    st->slot      = step->slot;
    st->slot_num  = (uint8_t)HANDSET_SLOT_NUM;
    st->link_ok   = step->link_ok;
    st->estop     = step->estop;
    st->frame_cnt = frame_cnt;
    st->single    = OledDemo_SingleForDisplay();

    for (j = 0U; j < 4U; j++)
    {
        st->arm_pulse[j] = ArmMirror_GetPulse(j);
    }
}

void Handset_OledDemo_Run(void)
{
    StatusView_State_t st;
    uint8_t            i;
    uint16_t           t;
    uint16_t           frame_cnt = 0U;
    uint8_t            is_debug;

    Oled_Pins_Init();
    Oled_Init();

    /* 上电立刻给一个"全屏点亮"的反馈（400 ms），
     * 否则要等第 1 屏（1 s 上电等待 + 1.8 s 停留）才看得出屏是不是好的。 */
    Oled_Fill(0xFFU);
    Oled_Flush();
    HAL_Delay(400U);
    Oled_Clear();
    Oled_Flush();

    ArmMirror_Reset();

    while (1)
    {
        for (i = 0U; i < (uint8_t)(sizeof(s_steps) / sizeof(s_steps[0])); i++)
        {
            const OledDemo_Step_t *step = &s_steps[i];

            ArmMirror_SetMode(step->mode);

            /* 按下沿：先按下，下一拍松开 */
            ArmMirror_HandleButtons(step->btn_low, step->btn_high);

            is_debug = ((step->mode == 3U) || (step->mode == 4U)) ? 1U : 0U;

            for (t = 0U; t < step->ticks; t++)
            {
                if (t == 1U)
                {
                    ArmMirror_HandleButtons(0U, 0U);   /* 松开 */
                }

                ArmMirror_Update10ms(step->ud, step->lr, step->fine);

                if ((is_debug != 0U) && ((t % OLEDDEMO_REDRAW) == 0U))
                {
                    OledDemo_Fill(&st, step, frame_cnt);
                    StatusView_Draw(&st);
                }

                HAL_Delay(10U);
            }

            if (is_debug == 0U)
            {
                OledDemo_Fill(&st, step, frame_cnt);
                StatusView_Draw(&st);
            }

            frame_cnt = (uint16_t)(frame_cnt + 36U);   /* 20 Hz × 1.8 s */
        }
    }
}
