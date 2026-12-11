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

#include "main.h"

#include "arm_mirror.h"
#include "config.h"
#include "emergency_stop.h"
#include "handset_state.h"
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

static const uint8_t kTxtLink[]    = { 0xC1U, 0xB4U, 0xC2U, 0xB7U, 0x00U };                  /* 链路 */
static const uint8_t kTxtBroken[]  = { 0xB6U, 0xCFU, 0x00U };                                /* 断 */

static const uint8_t kColon[]      = { (uint8_t)':', 0x00U };
static const uint8_t kAsciiOk[]    = { 'O', 'K', 0x00U };

/* ---------------- 查表 ---------------- */
static const uint8_t *const kModeTxt[5] =
{
    kTxtDaiMing, kTxtZiDong, kTxtShouDong, kTxtBiDiao, kTxtDiPan
};

static const uint8_t *const kSingleTxt[4] =
{
    kTxtNone, kTxtBase, kTxtLowArm, kTxtUpArm
};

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

    /* 调试模式（臂调试/底盘调试）显示四个关节脉宽；其他模式显示普通状态页 */
    dbg = ((m == 3U) || (m == 4U)) ? 1U : 0U;

    Oled_Clear();

    /* ---- 第 1 行：模式（两种页面都一样，居中） ---- */
    w = (int16_t)(StatusView_Width(kTxtMode) + StatusView_Width(kColon) + StatusView_Width(kModeTxt[m]));
    x = (int16_t)((128 - w) / 2);

    Oled_TextGb(x, 0, kTxtMode, 1U);
    Oled_TextGb((int16_t)(x + 32), 0, kColon, 1U);
    Oled_TextGb((int16_t)(x + 40), 0, kModeTxt[m], 1U);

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
        Oled_TextGb(40, 16, (t == 0U) ? kTxtFlat : kTxtBump, 1U);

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

        /* ---- 第 4 行 = 链路（居中） ---- */
        w = (int16_t)(StatusView_Width(kTxtLink) + StatusView_Width(kColon) +
                      StatusView_Width((st->link_ok != 0U) ? kAsciiOk : kTxtBroken));
        x = (int16_t)((128 - w) / 2);

        Oled_TextGb(x, 48, kTxtLink, 1U);
        Oled_TextGb((int16_t)(x + 32), 48, kColon, 1U);
        Oled_TextGb((int16_t)(x + 40), 48, (st->link_ok != 0U) ? kAsciiOk : kTxtBroken, 1U);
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
    uint8_t            single = ArmMirror_GetSingle();

    st.mode      = g_handset_state.mode;
    st.terrain   = g_handset_state.terrain;
    st.slot      = g_handset_state.slot;
    st.slot_num  = (uint8_t)HANDSET_SLOT_NUM;
    st.single    = (single < 4U) ? (uint8_t)(single + 1U) : 0U;
    st.estop     = Handset_EmergencyStop_IsLatched();
    st.link_ok   = Handset_Lora_IsReady();
    st.frame_cnt = 0U;

    for (i = 0U; i < 4U; i++)
    {
        st.arm_pulse[i] = ArmMirror_GetPulse(i);
    }

    StatusView_Draw(&st);
}

void StatusView_Start(void)
{
    Oled_Pins_Init();
    Oled_Init();

    ArmMirror_Reset();

    s_div10 = 0U;
    s_ms    = 0U;
}

void StatusView_Update1ms(void)
{
    uint8_t hi;

    s_div10++;

    if (s_div10 >= 10U)                 /* 10 ms：喂机械臂镜像 */
    {
        s_div10 = 0U;

        hi = Handset_Panel_GetHighMask();

        ArmMirror_SetMode(g_handset_state.mode);
        ArmMirror_HandleButtons(g_handset_state.btn_low, hi);
        ArmMirror_Update10ms(g_handset_state.vx2, g_handset_state.vy2,
                             (uint8_t)(((hi & 0x01U) != 0U) ? 1U : 0U));
    }

    s_ms++;

    if (s_ms >= 250U)                   /* 250 ms：刷一次屏 */
    {
        s_ms = 0U;
        StatusView_DrawCurrent();
    }
}
