/**
 * @file    oled.c
 * @brief   SSD1306 128x64 软件 SPI 驱动
 * @owner   B 线
 *
 * 时序（SSD1306 SPI 4 线，模式 0）：
 *   CLK 空闲低；MOS 在 CLK 低电平时改，CLK 上升沿被屏采样。
 * 每字节约 8 个"高-低"脉冲，1~2 MHz 量级。
 */

#include "oled.h"

#include "main.h"

#include "board.h"

#include "fontchip.h"

#define OLED_W   128
#define OLED_H   64
#define OLED_PAGES (OLED_H / 8)

/* ---------- 位操作宏（直接写寄存器，比 HAL 快） ---------- */
#define CLK_H()   (HANDSET_OLED_CLK_PORT->BSRR = (uint32_t)HANDSET_OLED_CLK_PIN)
#define CLK_L()   (HANDSET_OLED_CLK_PORT->BRR  = (uint32_t)HANDSET_OLED_CLK_PIN)
#define MOS_H()   (HANDSET_OLED_MOS_PORT->BSRR = (uint32_t)HANDSET_OLED_MOS_PIN)
#define MOS_L()   (HANDSET_OLED_MOS_PORT->BRR  = (uint32_t)HANDSET_OLED_MOS_PIN)
#define DC_H()    (HANDSET_OLED_DC_PORT->BSRR  = (uint32_t)HANDSET_OLED_DC_PIN)
#define DC_L()    (HANDSET_OLED_DC_PORT->BRR   = (uint32_t)HANDSET_OLED_DC_PIN)
#define CS1_H()   (HANDSET_OLED_CS1_PORT->BSRR = (uint32_t)HANDSET_OLED_CS1_PIN)
#define CS1_L()   (HANDSET_OLED_CS1_PORT->BRR  = (uint32_t)HANDSET_OLED_CS1_PIN)
#define CS2_H()   (HANDSET_OLED_CS2_PORT->BSRR = (uint32_t)HANDSET_OLED_CS2_PIN)
#define CS2_L()   (HANDSET_OLED_CS2_PORT->BRR  = (uint32_t)HANDSET_OLED_CS2_PIN)
#define FSO_R()   (((HANDSET_OLED_FSO_PORT->IDR & HANDSET_OLED_FSO_PIN) != 0U) ? 1U : 0U)

/** 128x64 / 8 = 1024 B 帧缓存 */
static uint8_t s_fb[OLED_W * OLED_PAGES];

/* ===================== 基础 SPI ===================== */

/**
 * @brief 软件 SPI 写一个字节（MSB 先行，模式 0）
 * @note  调用者负责 CS/DC
 */
void Oled_SpiWrite(uint8_t b)
{
    uint8_t i;

    for (i = 0U; i < 8U; i++)
    {
        if ((b & 0x80U) != 0U)
        {
            MOS_H();
        }
        else
        {
            MOS_L();
        }

        b = (uint8_t)(b << 1);

        CLK_H();
        CLK_L();
    }
}

/**
 * @brief 软件 SPI 读一个字节（字库芯片用，数据在 CLK 高电平期间采）
 */
uint8_t Oled_SpiRead(void)
{
    uint8_t i;
    uint8_t v = 0U;

    for (i = 0U; i < 8U; i++)
    {
        v = (uint8_t)(v << 1);

        CLK_H();
        v |= FSO_R();
        CLK_L();
    }

    return v;
}

/**
 * @brief 给 OLED 写命令
 */
static void Oled_Cmd(uint8_t c)
{
    CS1_L();
    DC_L();
    Oled_SpiWrite(c);
    CS1_H();
}

/**
 * @brief 给 OLED 写数据（一整段，CS 保持低）
 */
static void Oled_Data(const uint8_t *d, uint16_t n)
{
    uint16_t i;

    CS1_L();
    DC_H();

    for (i = 0U; i < n; i++)
    {
        Oled_SpiWrite(d[i]);
    }

    CS1_H();
}

/* ===================== 对外接口 ===================== */

void Oled_Pins_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* MOS / CLK / DC / CS1 / CS2 输出 */
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;

    gpio.Pin = HANDSET_OLED_CLK_PIN;
    HAL_GPIO_Init(HANDSET_OLED_CLK_PORT, &gpio);

    gpio.Pin = HANDSET_OLED_MOS_PIN;
    HAL_GPIO_Init(HANDSET_OLED_MOS_PORT, &gpio);

    gpio.Pin = HANDSET_OLED_DC_PIN;
    HAL_GPIO_Init(HANDSET_OLED_DC_PORT, &gpio);

    gpio.Pin = HANDSET_OLED_CS1_PIN;
    HAL_GPIO_Init(HANDSET_OLED_CS1_PORT, &gpio);

    gpio.Pin = HANDSET_OLED_CS2_PIN;
    HAL_GPIO_Init(HANDSET_OLED_CS2_PORT, &gpio);

    /* FSO：模块输出，MCU 输入（上拉，未接时读数稳定为 1） */
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Pin  = HANDSET_OLED_FSO_PIN;
    HAL_GPIO_Init(HANDSET_OLED_FSO_PORT, &gpio);

    /* 空闲电平 */
    CLK_L();
    MOS_L();
    DC_L();
    CS1_H();    /* 两个片选都释放 */
    CS2_H();
}

void Oled_Init(void)
{
    /* SSD1306 上电初始化（128x64，内部电荷泵） */
    Oled_Cmd(0xAEU);            /* display off */

    Oled_Cmd(0xD5U); Oled_Cmd(0x80U);   /* clock div */
    Oled_Cmd(0xA8U); Oled_Cmd(0x3FU);   /* multiplex 64 */
    Oled_Cmd(0xD3U); Oled_Cmd(0x00U);   /* display offset */
    Oled_Cmd(0x40U);                    /* start line 0 */
    Oled_Cmd(0x8DU); Oled_Cmd(0x14U);   /* charge pump on */
    Oled_Cmd(0x20U); Oled_Cmd(0x00U);   /* horizontal addressing */
    Oled_Cmd(0xA1U);                    /* segment remap：A1 = 正常（2026-12-10 实拍确认：
                                         * 用 A0 会整屏左右镜像，字序也反） */
    Oled_Cmd(0xC8U);                    /* COM scan dec (上下) */
    Oled_Cmd(0xDAU); Oled_Cmd(0x12U);   /* COM pins */
    Oled_Cmd(0x81U); Oled_Cmd(0xCFU);   /* contrast */
    Oled_Cmd(0xD9U); Oled_Cmd(0xF1U);   /* precharge */
    Oled_Cmd(0xDBU); Oled_Cmd(0x40U);   /* vcomh */
    Oled_Cmd(0xA4U);                    /* resume to RAM content */
    Oled_Cmd(0xA6U);                    /* normal (not inverted) */
    Oled_Cmd(0x2EU);                    /* deactivate scroll */
    Oled_Cmd(0xAFU);                    /* display on */

    Oled_Clear();
    Oled_Flush();
}

void Oled_Clear(void)
{
    uint16_t i;

    for (i = 0U; i < (uint16_t)sizeof(s_fb); i++)
    {
        s_fb[i] = 0x00U;
    }
}

void Oled_Fill(uint8_t pattern)
{
    uint16_t i;

    for (i = 0U; i < (uint16_t)sizeof(s_fb); i++)
    {
        s_fb[i] = pattern;
    }
}

void Oled_SetPixel(int16_t x, int16_t y, uint8_t on)
{
    uint16_t idx;
    uint8_t  mask;

    if ((x < 0) || (x >= (int16_t)OLED_W) || (y < 0) || (y >= (int16_t)OLED_H))
    {
        return;
    }

    /* 页优先：page = y/8，页内 bit = y%8 */
    idx  = (uint16_t)(((uint16_t)y / 8U) * OLED_W + (uint16_t)x);
    mask = (uint8_t)(1U << ((uint8_t)y & 7U));

    if (on != 0U)
    {
        s_fb[idx] |= mask;
    }
    else
    {
        s_fb[idx] &= (uint8_t)(~mask);
    }
}

void Oled_Flush(void)
{
    Oled_Cmd(0x21U); Oled_Cmd(0x00U); Oled_Cmd((uint8_t)(OLED_W - 1U));  /* 列范围 */
    Oled_Cmd(0x22U); Oled_Cmd(0x00U); Oled_Cmd((uint8_t)(OLED_PAGES - 1U)); /* 页范围 */
    Oled_Data(s_fb, (uint16_t)sizeof(s_fb));
}

uint8_t *Oled_Buffer(void)
{
    return s_fb;
}

void Oled_Cs1(uint8_t high)
{
    if (high != 0U)
    {
        CS1_H();
    }
    else
    {
        CS1_L();
    }
}

void Oled_SetInvert(uint8_t on)
{
    Oled_Cmd((on != 0U) ? 0xA7U : 0xA6U);
}

void Oled_Cs2(uint8_t high)
{
    if (high != 0U)
    {
        CS2_H();
    }
    else
    {
        CS2_L();
    }
}

/* ===================== 5x7 小字 =====================
 * 每个字形 7 行，每行低 5 位 = 左→右的 5 列
 */
typedef struct
{
    char    ch;
    uint8_t rows[7];
} OledGlyph5x7_t;

static const OledGlyph5x7_t s_font5x7[] =
{
    { '0', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F } },
    { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { '@', { 0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E } },
    { ':', { 0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00 } },
    { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
};

static const uint8_t *Oled_FindGlyph(char c)
{
    uint8_t i;

    for (i = 0U; i < (uint8_t)(sizeof(s_font5x7) / sizeof(s_font5x7[0])); i++)
    {
        if (s_font5x7[i].ch == c)
        {
            return s_font5x7[i].rows;
        }
    }

    return s_font5x7[sizeof(s_font5x7) / sizeof(s_font5x7[0]) - 1U].rows; /* 空格 */
}

void Oled_Text5x7(int16_t x, int16_t y, const char *s)
{
    Oled_Text5x7Scale(x, y, s, 1U);
}

void Oled_Text5x7Scale(int16_t x, int16_t y, const char *s, uint8_t scale)
{
    const uint8_t *g;
    int16_t        cx = x;
    uint8_t        row;
    uint8_t        col;
    uint8_t        sx;
    uint8_t        sy;

    if (scale == 0U)
    {
        scale = 1U;
    }

    while ((s != 0) && (*s != '\0'))
    {
        g = Oled_FindGlyph(*s);

        for (row = 0U; row < 7U; row++)
        {
            for (col = 0U; col < 5U; col++)
            {
                if ((g[row] & (uint8_t)(1U << col)) == 0U)
                {
                    continue;
                }

                for (sx = 0U; sx < scale; sx++)
                {
                    for (sy = 0U; sy < scale; sy++)
                    {
                        Oled_SetPixel((int16_t)(cx + col * scale + sx),
                                      (int16_t)(y + row * scale + sy), 1U);
                    }
                }
            }
        }

        cx = (int16_t)(cx + 6 * scale);
        s++;
    }
}

void Oled_Hex4(int16_t x, int16_t y, uint16_t v)
{
    char    s[5];
    uint8_t i;

    for (i = 0U; i < 4U; i++)
    {
        uint8_t nib = (uint8_t)((v >> ((3U - i) * 4U)) & 0x0FU);
        s[i] = (nib < 10U) ? (char)('0' + nib) : (char)('A' + (nib - 10U));
    }

    s[4] = '\0';
    Oled_Text5x7(x, y, s);
}

void Oled_Hex6(int16_t x, int16_t y, uint32_t v)
{
    char    s[7];
    uint8_t i;

    for (i = 0U; i < 6U; i++)
    {
        uint8_t nib = (uint8_t)((v >> ((5U - i) * 4U)) & 0x0FU);
        s[i] = (nib < 10U) ? (char)('0' + nib) : (char)('A' + (nib - 10U));
    }

    s[6] = '\0';
    Oled_Text5x7(x, y, s);
}

void Oled_DrawGlyph8x16(int16_t x, int16_t y, const uint8_t *bmp, uint8_t scale)
{
    uint8_t col;
    uint8_t row;
    uint8_t on;
    uint8_t sx;
    uint8_t sy;

    if (scale == 0U)
    {
        scale = 1U;
    }

    for (col = 0U; col < 8U; col++)
    {
        /* 上半：rows 0~7 */
        for (row = 0U; row < 8U; row++)
        {
            on = (uint8_t)((bmp[col] >> row) & 1U);

            for (sx = 0U; sx < scale; sx++)
            {
                for (sy = 0U; sy < scale; sy++)
                {
                    Oled_SetPixel((int16_t)(x + col * scale + sx),
                                  (int16_t)(y + row * scale + sy), on);
                }
            }
        }

        /* 下半：rows 8~15 */
        for (row = 0U; row < 8U; row++)
        {
            on = (uint8_t)((bmp[8U + col] >> row) & 1U);

            for (sx = 0U; sx < scale; sx++)
            {
                for (sy = 0U; sy < scale; sy++)
                {
                    Oled_SetPixel((int16_t)(x + col * scale + sx),
                                  (int16_t)(y + (8U + row) * scale + sy), on);
                }
            }
        }
    }
}

void Oled_DrawGlyph16x16(int16_t x, int16_t y, const uint8_t *bmp, uint8_t scale)
{
    uint8_t col;
    uint8_t row;
    uint8_t on;
    uint8_t sx;
    uint8_t sy;

    if (scale == 0U)
    {
        scale = 1U;
    }

    for (col = 0U; col < 16U; col++)
    {
        for (row = 0U; row < 8U; row++)
        {
            /* 上半：字节 col */
            on = (uint8_t)((bmp[col] >> row) & 1U);
            for (sx = 0U; sx < scale; sx++)
            {
                for (sy = 0U; sy < scale; sy++)
                {
                    Oled_SetPixel((int16_t)(x + col * scale + sx),
                                  (int16_t)(y + row * scale + sy), on);
                }
            }

            /* 下半：字节 16+col */
            on = (uint8_t)((bmp[16U + col] >> row) & 1U);
            for (sx = 0U; sx < scale; sx++)
            {
                for (sy = 0U; sy < scale; sy++)
                {
                    Oled_SetPixel((int16_t)(x + col * scale + sx),
                                  (int16_t)(y + (8U + row) * scale + sy), on);
                }
            }
        }
    }
}

/* ===================== 走字库芯片的画字接口 ===================== */

void Oled_DrawAscii(int16_t x, int16_t y, uint8_t c, uint8_t scale)
{
    uint8_t buf[16];

    Font_ReadAscii(c, buf);
    Oled_DrawGlyph8x16(x, y, buf, scale);
}

void Oled_DrawGb(int16_t x, int16_t y, uint8_t hi, uint8_t lo, uint8_t scale)
{
    uint8_t buf[32];

    Font_ReadGb(hi, lo, buf);
    Oled_DrawGlyph16x16(x, y, buf, scale);
}

void Oled_TextGb(int16_t x, int16_t y, const uint8_t *s, uint8_t scale)
{
    int16_t cx = x;

    if (s == 0)
    {
        return;
    }

    while (*s != 0U)
    {
        if (*s < 0x80U)
        {
            Oled_DrawAscii(cx, y, *s, scale);
            cx = (int16_t)(cx + 8 * scale);
            s++;
        }
        else
        {
            if (s[1] == 0U)
            {
                break;
            }

            Oled_DrawGb(cx, y, s[0], s[1], scale);
            cx = (int16_t)(cx + 16 * scale);
            s += 2;
        }
    }
}
