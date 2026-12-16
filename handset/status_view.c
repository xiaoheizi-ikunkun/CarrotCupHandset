/**
 * @file    status_view.c
 * @brief   手柄状态页绘制
 * @owner   B 线
 *
 * 中文全部用 GB2312 内码（源码是 UTF-8，直接写 "模式" 会被当成 UTF-8 字节，
 * 字库查不到，所以这里一律写成字节数组）。
 *
 * 普通页（模式 0/1/2）：
 *   模式: 手动
 *   地形: 颠簸      槽: 1/2
 *   单控: 底座            J1
 *   链路: OK
 *
 * 调试页（模式 3 臂调试 / 4 底盘调试）：
 *   模式: 臂调试
 *   J1 1500   J2 1500
 *   J3 1500   J4 1500
 *   单控: 无
 */

#include "status_view.h"

/** 台架调试：StatusView_Update1ms 被调用的次数（>0 且递增说明主循环在跑） */
static volatile uint32_t s_upd_cnt;

/* 候选闪烁用的状态（status_view 内部） */
static uint8_t g_cand_has;
static uint8_t g_cand_src;
static uint8_t g_cand_val;
static uint8_t g_cand_phase;

/** 台架诊断开关：1 = StatusView_Draw() 直接返回，不画屏 */
#ifndef HANDSET_STATUS_DRAW_OFF
#define HANDSET_STATUS_DRAW_OFF   0
#endif

#include "main.h"

#include "arm_mirror.h"
#include "config.h"
#include "emergency_stop.h"
#include "handset_state.h"
#include "tick.h"
#include "frame_tx.h"
#include "key.h"
#include "lora.h"
#include "oled.h"
#include "panel_control.h"

/* ---------------- GB2312 字串 ---------------- */
static const uint8_t kTxtMode[]    = { 0xC4U, 0xA3U, 0xCAU, 0xBDU, 0x00U };                  /* 模式 */
static const uint8_t kTxtDaiMing[] = { 0xB4U, 0xFDU, 0xC3U, 0xFCU, 0x00U };                  /* 待命 */
static const uint8_t kTxtZiDong[]  = { 0xD7U, 0xD4U, 0xB6U, 0xAFU, 0x00U };                  /* 自动 */
static const uint8_t kTxtShouDong[]= { 0xCAU, 0xD6U, 0xB6U, 0xAFU, 0x00U };                  /* 手动 */
static const uint8_t kTxtBiDiao[]  = { 0xB1U, 0xDBU, 0xB5U, 0xF7U, 0xCAU, 0xD4U, 0x00U };     /* 臂调试 */
static const uint8_t kTxtDiPan[]   = { 0xB5U, 0xD7U, 0xC5U, 0xCCU, 0xB5U, 0xF7U, 0xCAU, 0xD4U, 0x00U }; /* 底盘调试 */

static const uint8_t kTxtTerrain[] = { 0xB5U, 0xD8U, 0xD0U, 0xCEU, 0x00U };                  /* 地形 */
static const uint8_t kTxtFlat[]    = { 0xC6U, 0xBDU, 0xC2U, 0xB7U, 0x00U };                  /* 平路 */
static const uint8_t kTxtBump[]    = { 0xB5U, 0xDFU, 0xF4U, 0xA4U, 0x00U };                  /* 颠簸 */

static const uint8_t kTxtSlot[]    = { 0xB2U, 0xDBU, 0x00U };                                /* 槽 */
static const uint8_t kTxtSingle[]  = { 0xB5U, 0xA5U, 0xBFU, 0xD8U, 0x00U };                  /* 单控 */
static const uint8_t kTxtNone[]    = { 0xCEU, 0xDEU, 0x00U };                                /* 无 */
static const uint8_t kTxtBase[]    = { 0xB5U, 0xD7U, 0xD7U, 0xF9U, 0x00U };                  /* 底座 */
static const uint8_t kTxtLowArm[]  = { 0xCFU, 0xC2U, 0xB1U, 0xDBU, 0x00U };                  /* 下臂 */
static const uint8_t kTxtUpArm[]   = { 0xC9U, 0xCFU, 0xB1U, 0xDBU, 0x00U };                  /* 上臂 */

#if (HANDSET_VIEW_KEYS == 0)
static const uint8_t kTxtArmJia[]   = { 0xBCU, 0xD0U, 0xC8U, 0xA1U, 0xD4U, 0xA4U, 0xB1U, 0xB8U, 0x00U };   /* 夹取预备 */
static const uint8_t kTxtArmShou[]  = { 0xCAU, 0xD5U, 0xC4U, 0xC9U, 0x00U };                               /* 收纳 */
static const uint8_t kTxtArmSafe[]  = { 0xB0U, 0xB2U, 0xC8U, 0xABU, 0xCEU, 0xBBU, 0x00U };                 /* 安全位 */
static const uint8_t kTxtArmSlot[]  = { 0xD2U, 0xC6U, 0xB6U, 0xAFU, 0xB5U, 0xBDU, 0xB2U, 0xDBU, 0xCEU, 0xBBU, 0x00U }; /* 移动到槽位 */
static const uint8_t kTxtArmGrip[]  = { 0xBFU, 0xECU, 0xCBU, 0xD9U, 0xCBU, 0xC9U, 0xD7U, 0xA6U, 0x00U };   /* 快速松爪 */
static const uint8_t kTxtArmDone[]  = { 0xCDU, 0xEAU, 0xB3U, 0xC9U, 0x00U };                               /* 完成 */
static const uint8_t kTxtExitSent[] = { 0xCDU, 0xCBU, 0xB3U, 0xF6U, 0xB5U, 0xA5U, 0xBFU, 0xD8U, 0x00U };   /* 退出单控 */
static const uint8_t kTxtSendRetry[] = { 0xB7U, 0xA2U, 0xCBU, 0xCDU, 0xD6U, 0xD8U, 0xCAU, 0xD4U, 0x00U }; /* 发送重试 */
#endif


static const uint8_t kColon[]      = { (uint8_t)':', 0x00U };

#if (HANDSET_VIEW_KEYS == 0)
static const uint8_t kTxtLink[]    = { 0xC1U, 0xB4U, 0xC2U, 0xB7U, 0x00U };                  /* 链路 */
static const uint8_t kTxtBroken[]  = { 0xB6U, 0xCFU, 0x00U };                                /* 断 */
static const uint8_t kAsciiOk[]    = { 'O', 'K', 0x00U };
#endif

/* ---------------- 查表 ---------------- */
static const uint8_t *const kModeTxt[5] =
{
    kTxtDaiMing, kTxtZiDong, kTxtShouDong, kTxtBiDiao, kTxtDiPan
};

static const uint8_t *const kSingleTxt[4] =
{
    kTxtNone, kTxtBase, kTxtLowArm, kTxtUpArm
};

#if (HANDSET_VIEW_KEYS == 0)
static const uint8_t *const kArmTxt[6] =
{
    kTxtNone, kTxtArmJia, kTxtArmSafe, kTxtArmShou, kTxtArmSlot, kTxtArmGrip
};
#endif

/**
 * @brief 画十进制（digits 位，高位补 0）
 */
static void StatusView_DrawDec(int16_t x, int16_t y, uint32_t v, uint8_t digits)
{
    char    s[7];
    uint8_t i;

    if (digits > 6U)
    {
        digits = 6U;
    }

    for (i = 0U; i < digits; i++)
    {
        s[digits - 1U - i] = (char)('0' + (uint8_t)(v % 10U));
        v = v / 10U;
    }

    s[digits] = '\0';
    Oled_TextGb(x, y, (const uint8_t *)s, 1U);
}

/**
 * @brief 估算 GB2312 字串的像素宽度（汉字 16，ASCII 8）
 */
static int16_t StatusView_Width(const uint8_t *s)
{
    int16_t w = 0;

    if (s == 0)
    {
        return 0;
    }

    while (*s != 0U)
    {
        if (*s < 0x80U)
        {
            w = (int16_t)(w + 8);
            s++;
        }
        else
        {
            w = (int16_t)(w + 16);
            s += 2;
        }
    }

    return w;
}

/** 画一个"Jx 1234"（宽 56 px） */
static void StatusView_DrawJoint(int16_t x, int16_t y, uint8_t idx, uint16_t pulse)
{
    char buf[3];

    buf[0] = 'J';
    buf[1] = (char)('1' + idx);
    buf[2] = '\0';

    Oled_TextGb(x, y, (const uint8_t *)buf, 1U);          /* Jx  16 px */
    StatusView_DrawDec((int16_t)(x + 24), y, (uint32_t)pulse, 4U);   /* 4 位 = 32 px */
}

void StatusView_Draw(const StatusView_State_t *st)
{
#if (HANDSET_STATUS_DRAW_OFF != 0)
    /* 台架诊断：置 1 时不画屏，用来判断"画屏这一步是否触发异常" */
    (void)st;
    return;
#endif

    char    buf[6];
    uint8_t m;
    uint8_t s;
    uint8_t t;
    uint8_t dbg;
    uint8_t i;
    int16_t w;
    int16_t x;
    int16_t y;

    if (st == 0)
    {
        return;
    }

    m = (st->mode    < (uint8_t)HANDSET_MODE_NUM)    ? st->mode    : 0U;
    t = (st->terrain < (uint8_t)HANDSET_TERRAIN_NUM) ? st->terrain : 0U;
    s = (st->single  <= 3U)                          ? st->single  : 0U;

    /* 【候选值闪烁】2026-12-14：
     * 模式/地形键只是"选候选"，要长按 OK 才提交。没有候选显示时，
     * 按了键屏幕上一点反应都没有，用起来就像"按键坏了"。
     * 这里让候选值每 250 ms 交替显示 —— 闪起来就说明候选变了。 */
    {
        static uint8_t s_blink = 0U;
        uint8_t csrc = 0U;
        uint8_t cval = 0U;

        s_blink ^= 1U;

        /* 注意顺序：必须先取候选，再保存 —— 2026-12-14 这里写反过，
         * 取到的是未初始化的旧值，导致闪烁逻辑永远不成立。 */
        g_cand_has   = Handset_Panel_GetCandidate(&csrc, &cval) ? 1U : 0U;
        g_cand_src   = csrc;
        g_cand_val   = cval;
        g_cand_phase = s_blink;   /* 1 = 亮相，0 = 暗相（暗相不画字，看起来在闪） */

        if (g_cand_has != 0U)
        {
            if ((csrc == (uint8_t)CANDIDATE_SOURCE_MODE) && (cval < (uint8_t)HANDSET_MODE_NUM))
            {
                m = cval;
            }
            else if ((csrc == (uint8_t)CANDIDATE_SOURCE_TERRAIN) && (cval < (uint8_t)HANDSET_TERRAIN_NUM))
            {
                t = cval;
            }
        }
    }

    /* 调试模式（臂调试/底盘调试）显示四个关节脉宽；其他模式显示普通状态页 */
    dbg = ((m == 3U) || (m == 4U)) ? 1U : 0U;

    Oled_Clear();

    /* ---- 第 1 行：模式（两种页面都一样，居中） ---- */
    w = (int16_t)(StatusView_Width(kTxtMode) + StatusView_Width(kColon) + StatusView_Width(kModeTxt[m]));
    x = (int16_t)((128 - w) / 2);

    Oled_TextGb(x, 0, kTxtMode, 1U);
    Oled_TextGb((int16_t)(x + 32), 0, kColon, 1U);

    /* 候选闪烁：暗相不画字（黑底 = 灭），亮相才画候选值 */
    if (!((g_cand_has != 0U) && (g_cand_src == (uint8_t)CANDIDATE_SOURCE_MODE) &&
          (g_cand_phase == 0U)))
    {
        Oled_TextGb((int16_t)(x + 40), 0, kModeTxt[m], 1U);
    }

    if (dbg != 0U)
    {
        /* ---- 调试页：第 2、3 行 = 四个关节脉宽 ---- */
        for (i = 0U; i < 4U; i++)
        {
            x = ((i & 1U) != 0U) ? 64 : 0;
            y = (i < 2U) ? 16 : 32;

            StatusView_DrawJoint(x, y, i, st->arm_pulse[i]);
        }

        /* ---- 第 4 行：单控状态 ---- */
        w = (int16_t)(StatusView_Width(kTxtSingle) + StatusView_Width(kColon) + StatusView_Width(kSingleTxt[s]));
        x = (int16_t)((128 - w) / 2);

        Oled_TextGb(x, 48, kTxtSingle, 1U);
        Oled_TextGb((int16_t)(x + 32), 48, kColon, 1U);
        Oled_TextGb((int16_t)(x + 40), 48, kSingleTxt[s], 1U);
    }
    else
    {
        /* ---- 普通页：第 2 行 = 地形 + 槽位 ---- */
        Oled_TextGb(0, 16, kTxtTerrain, 1U);
        Oled_TextGb(32, 16, kColon, 1U);

        if (!((g_cand_has != 0U) && (g_cand_src == (uint8_t)CANDIDATE_SOURCE_TERRAIN) &&
              (g_cand_phase == 0U)))
        {
            Oled_TextGb(40, 16, (t == 0U) ? kTxtFlat : kTxtBump, 1U);
        }

        Oled_TextGb(76, 16, kTxtSlot, 1U);
        Oled_TextGb(92, 16, kColon, 1U);

        /* 协议 slot 是 0 起，屏上给人看 +1 */
        buf[0] = (char)('0' + ((st->slot < 9U) ? (uint8_t)(st->slot + 1U) : 9U));
        buf[1] = '/';
        buf[2] = (char)('0' + (st->slot_num > 9U ? 9U : st->slot_num));
        buf[3] = '\0';
        Oled_TextGb(100, 16, (const uint8_t *)buf, 1U);

        /* ---- 第 3 行 = 单控 ---- */
        if (s == 0U)
        {
            w = (int16_t)(StatusView_Width(kTxtSingle) + StatusView_Width(kColon) + StatusView_Width(kSingleTxt[0]));
            x = (int16_t)((128 - w) / 2);

            Oled_TextGb(x, 32, kTxtSingle, 1U);
            Oled_TextGb((int16_t)(x + 32), 32, kColon, 1U);
            Oled_TextGb((int16_t)(x + 40), 32, kSingleTxt[0], 1U);
        }
        else
        {
            Oled_TextGb(0, 32, kTxtSingle, 1U);
            Oled_TextGb(32, 32, kColon, 1U);
            Oled_TextGb(40, 32, kSingleTxt[s], 1U);

            buf[0] = 'J';
            buf[1] = (char)('0' + s);
            buf[2] = '\0';
            Oled_TextGb(88, 32, (const uint8_t *)buf, 1U);
        }

#if (HANDSET_VIEW_KEYS == 2)
        {
            uint16_t raw;
            uint16_t colbits;
            uint32_t dw;

            HAL_GPIO_WritePin(GPIOB,
                              GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15,
                              GPIO_PIN_RESET);

            for (dw = 0U; dw < 200U; dw++)
            {
                __NOP();
            }

            raw = (uint16_t)GPIOB->IDR;

            HAL_GPIO_WritePin(GPIOB,
                              GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15,
                              GPIO_PIN_SET);

            colbits = (uint16_t)(~raw & (uint16_t)(GPIO_PIN_3 | GPIO_PIN_4 |
                                                   GPIO_PIN_5 | GPIO_PIN_6));

            Oled_Text5x7(0, 52, "K:");

            colbits = 0U;
            {
                uint8_t kk;

                for (kk = 0U; kk < 16U; kk++)
                {
                    if (Handset_Key_IsDown(kk) != 0U)
                    {
                        colbits = (uint16_t)(colbits | (uint16_t)(1U << kk));
                    }
                }
            }

            Oled_Hex4(16, 52, (uint32_t)g_key_debug_last);

            /* 直接把 GPIOB->CRH 的 bit16~31（也就是 PB12~PB15 的 4 个配置位）印出来：
             * 0x6666 = 四行都配成开漏输出；0x4444 = 还是浮空输入（那就是没配成功） */
            Oled_Text5x7(64, 52, "M:");
            Oled_Hex4(76, 52, (uint32_t)g_key_debug_bits);
        }
#elif (HANDSET_VIEW_KEYS == 1)
        /* ---- 台架调试：第 4 行改成显示"按键位图"（16 位按下的键） ---- */
        {
            uint16_t kmask = 0U;
            uint8_t  kidx;

            for (kidx = 0U; kidx < 16U; kidx++)
            {
                if (Handset_Key_IsDown(kidx) != 0U)
                {
                    kmask = (uint16_t)(kmask | (uint16_t)(1U << kidx));
                }
            }

            Oled_Text5x7(0, 52, "KEY:");
            Oled_Hex4(28, 52, kmask);
        }
#else
        /* ---- 第 4 行 = 机械臂操作（原 链路 行） ---- */
        {
            uint32_t nowt = Handset_GetTickMs();
            uint32_t exit_tick = Handset_State_GetExitTick();
            uint32_t ex_age = (exit_tick != 0U) ? (nowt - exit_tick) : 0xFFFFFFFFUL;

            if (ex_age < 1500U)
            {
                /* 退出单控：先空行 150 ms，再显示 退出单控（手柄单向发送，无回执） */
                if (ex_age >= 150U)
                {
                    Oled_TextGb(0, 48, kTxtExitSent, 1U);
                }
            }
            else if ((st->arm_busy != 0U) && (st->arm_action > 0U) && (st->arm_action < 6U))
            {
                int16_t aw = StatusView_Width(kArmTxt[st->arm_action]);
                Oled_TextGb(0, 48, kArmTxt[st->arm_action], 1U);

                if (st->arm_total != 0U)
                {
                    char    sb[8];
                    uint8_t k = 0U;
                    uint8_t v = st->arm_stage;
                    uint8_t t = st->arm_total;

                    if (v >= 10U) { sb[k++] = (char)('0' + (v / 10U)); }
                    sb[k++] = (char)('0' + (v % 10U));
                    sb[k++] = '/';
                    if (t >= 10U) { sb[k++] = (char)('0' + (t / 10U)); }
                    sb[k++] = (char)('0' + (t % 10U));
                    sb[k] = '\0';
                    Oled_Text5x7((int16_t)(aw + 4), 51, sb);
                }
            }
            else if ((st->arm_done != 0U) && (st->arm_action > 0U) && (st->arm_action < 6U))
            {
                int16_t aw = StatusView_Width(kArmTxt[st->arm_action]);
                Oled_TextGb(0, 48, kArmTxt[st->arm_action], 1U);
                Oled_TextGb((int16_t)(aw + 4), 48, kTxtArmDone, 1U);
            }
            else if ((st->link_ok != 0U) &&
                     (Handset_FrameTx_GetRetryTick() != 0U) &&
                     ((nowt - Handset_FrameTx_GetRetryTick()) < 1000U))
            {
                /* 模块忙、这一帧被推迟：显示 1 秒，然后回链路 */
                int16_t tw = StatusView_Width(kTxtSendRetry);
                Oled_TextGb((int16_t)((128 - tw) / 2), 48, kTxtSendRetry, 1U);
            }
            else
            {
                /* 默认：链路（居中） */
                w = (int16_t)(StatusView_Width(kTxtLink) + StatusView_Width(kColon) +
                              StatusView_Width((st->link_ok != 0U) ? kAsciiOk : kTxtBroken));
                x = (int16_t)((128 - w) / 2);

                Oled_TextGb(x, 48, kTxtLink, 1U);
                Oled_TextGb((int16_t)(x + 32), 48, kColon, 1U);

                if (st->link_ok == 2U)
                {
                    Oled_Text5x7((int16_t)(x + 40), 51, "--");   /* 预热中 */
                }
                else
                {
                    Oled_TextGb((int16_t)(x + 40), 48,
                                (st->link_ok != 0U) ? kAsciiOk : kTxtBroken, 1U);
                }
            }
        }
#endif
    }

    /* ---- 急停：整屏反白 ---- */
    Oled_SetInvert((st->estop != 0U) ? 1U : 0U);

    Oled_Flush();
}

/* ===================== 正式版：状态页任务 ===================== */

static uint8_t  s_div10;    /**< 1 ms → 10 ms 分频 */
static uint16_t s_ms;       /**< 刷屏计时 */

/**
 * @brief 从真实状态 + 机械臂镜像组装一帧并上屏
 */
static void StatusView_DrawCurrent(void)
{
    StatusView_State_t st;
    uint8_t            i;
    uint8_t            single = Handset_Panel_GetSingleControl();

    st.mode      = g_handset_state.mode;
    st.terrain   = g_handset_state.terrain;
    st.slot      = g_handset_state.slot;
    st.slot_num  = (uint8_t)HANDSET_SLOT_NUM;
    st.single    = (single <= 3U) ? single : 0U;   /* 面板 M：0 无 / 1 底座 / 2 下臂 / 3 上臂 */
    st.estop     = Handset_EmergencyStop_IsLatched();
    {
        static uint8_t  s_prev_busy;
        static uint8_t  s_prev_act;
        static uint8_t  s_last_act;
        static uint32_t s_done_tick;
        uint8_t  busy = ArmMirror_IsBusy();
        uint8_t  act  = ArmMirror_GetAction();
        uint32_t nowt = Handset_GetTickMs();

        if (busy != 0U) { s_prev_act = act; }
        if ((s_prev_busy != 0U) && (busy == 0U))
        {
            s_last_act  = s_prev_act;
            s_done_tick = nowt;
        }
        s_prev_busy = busy;

        st.arm_busy   = busy;
        st.arm_action = (busy != 0U) ? act : s_last_act;
        st.arm_stage  = ArmMirror_GetStage();
        st.arm_total  = ArmMirror_GetStageCount();
        st.arm_done   = ((busy == 0U) && (s_last_act != 0U) &&
                         ((nowt - s_done_tick) < 2000U)) ? 1U : 0U;
    }
    /* 0 = 断，1 = OK，2 = 预热中（显示为 "--"，避免上电时误报"断"） */
    st.link_ok   = (Handset_Lora_IsWarmingUp() != 0U) ? 2U : Handset_Lora_IsReady();
    st.frame_cnt = 0U;

    for (i = 0U; i < 4U; i++)
    {
        st.arm_pulse[i] = ArmMirror_GetPulse(i);
    }

    StatusView_Draw(&st);
}

/**
 * @brief 开机动画：反相（亮底暗字）的“悍妇”满屏，从上往下揭开
 * @note  16x16 字模 ×4 倍 = 64x64，两字正好 128x64 占满屏
 */
void StatusView_BootAnimation(void)
{
    static const uint8_t kHanFu[] = { 0xBAU, 0xB7U, 0xB8U, 0xBEU, 0x00U };   /* 悍妇 */
    uint8_t  *fb = Oled_Buffer();
    uint8_t   step;
    uint8_t   page;
    uint16_t  i;

    Oled_SetInvert(1U);          /* 反相：显存 0 = 亮、1 = 暗 */

    for (step = 0U; step <= 8U; step++)
    {
        Oled_Clear();
        Oled_TextGb(0, 0, kHanFu, 4U);         /* 字 = 1，反相后是暗字 */

        /* 还没揭开的页（step 及以下）填 1 → 反相后是暗 */
        for (page = step; page < 8U; page++)
        {
            for (i = 0U; i < 128U; i++)
            {
                fb[(uint16_t)page * 128U + i] = 0xFFU;
            }
        }

        Oled_Flush();
        HAL_Delay(40U);
    }

    HAL_Delay(1500U);            /* 停住给人看：全亮后多停 1.5 s */

    Oled_SetInvert(0U);          /* 恢复正相 */
    Oled_Clear();
    Oled_Flush();
}

void StatusView_Start(void)
{
    Oled_Pins_Init();
    Oled_Init();


    ArmMirror_Reset();

    s_div10 = 0U;
    s_ms    = 0U;
}

void StatusView_DrawNow(void)
{
    StatusView_DrawCurrent();
}

void StatusView_Update1ms(void)
{
    uint8_t hi;

    s_upd_cnt++;

    s_div10++;

    if (s_div10 >= 10U)                 /* 10 ms：喂机械臂镜像 */
    {
        s_div10 = 0U;

        hi = Handset_Panel_GetHighMask();

        ArmMirror_SetMode(g_handset_state.mode);
        ArmMirror_SetSlot(g_handset_state.slot);
        ArmMirror_HandleButtons(g_handset_state.btn_low, hi);
        ArmMirror_Update10ms(g_handset_state.vx2, g_handset_state.vy2,
                             (uint8_t)(((hi & 0x01U) != 0U) ? 1U : 0U));
    }

    s_ms++;

    if (s_ms >= 150U)                   /* 150 ms：刷一次屏（约 6.7 Hz，按键反馈更跟手） */
    {
        s_ms = 0U;
        StatusView_DrawCurrent();
    }
}
