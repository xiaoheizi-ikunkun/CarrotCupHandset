/**
 * @file    fontchip.c
 * @brief   GT20L16S1Y 读取实现（软件 SPI）
 * @owner   B 线
 */

#include "fontchip.h"

#include "main.h"

#include "oled.h"

/** 规格书 §7 给出的 'A' 校验向量（8x16 竖置横排） */
const uint8_t g_font_a_ref[16] =
{
    0x00U, 0xE0U, 0x9CU, 0x82U, 0x9CU, 0xE0U, 0x00U, 0x00U,
    0x0FU, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x0FU, 0x00U
};

void Font_Read(uint32_t addr, uint8_t *buf, uint16_t len)
{
    uint16_t i;

    if ((buf == 0) || (len == 0U))
    {
        return;
    }

    Oled_Cs1(1U);          /* OLED 不选，DC 就无所谓了 */
    Oled_Cs2(0U);          /* 选字库 */

    Oled_SpiWrite(0x03U);                          /* READ 命令 */
    Oled_SpiWrite((uint8_t)((addr >> 16) & 0xFFU)); /* 地址高字节 */
    Oled_SpiWrite((uint8_t)((addr >> 8) & 0xFFU));
    Oled_SpiWrite((uint8_t)(addr & 0xFFU));

    for (i = 0U; i < len; i++)
    {
        buf[i] = Oled_SpiRead();
    }

    Oled_Cs2(1U);          /* 释放 */
}

uint32_t Font_AsciiAddr(uint8_t c)
{
    if ((c < 0x20U) || (c > 0x7EU))
    {
        c = (uint8_t)'?';
    }

    return FONT_ASCII_BASE + ((uint32_t)(c - 0x20U) * 16U);
}

uint32_t Font_GbAddr(uint8_t hi, uint8_t lo)
{
    uint32_t idx;

    if ((hi >= 0xA1U) && (hi <= 0xA3U))
    {
        idx = ((uint32_t)(hi - 0xA1U) * 94U) + (uint32_t)(lo - 0xA1U);
    }
    else if (hi == 0xA9U)
    {
        idx = 282U + (uint32_t)(lo - 0xA1U);
    }
    else if ((hi >= 0xB0U) && (hi <= 0xF7U))
    {
        idx = 846U + ((uint32_t)(hi - 0xB0U) * 94U) + (uint32_t)(lo - 0xA1U);
    }
    else
    {
        idx = 0U;
    }

    return FONT_GB_BASE + (idx * 32U);
}

void Font_ReadAscii(uint8_t c, uint8_t *buf16)
{
    Font_Read(Font_AsciiAddr(c), buf16, 16U);
}

void Font_ReadGb(uint8_t hi, uint8_t lo, uint8_t *buf32)
{
    Font_Read(Font_GbAddr(hi, lo), buf32, 32U);
}
