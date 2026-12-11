/**
 * @file    fontchip.h
 * @brief   GT20L16S1Y 字库芯片读取（与 OLED 共用 CLK/MOS，CS2 选中，FSO 收数据）
 * @owner   B 线
 *
 * 依据【GT20L16S1Y 规格书 V4.0I_M】
 *   §2.2 Read Data Bytes：CS#↓ → 0x03 → 3 字节地址 → 数据（SCLK 上升沿锁存、下降沿移出）
 *   §7   点阵数据验证：'A'（8x16 竖置横排）=
 *        00 E0 9C 82 9C E0 00 00 0F 00 00 00 00 00 0F 00
 *
 * 注意：规格书里**没有字符地址表**（要用电控用的库文件），
 *       所以 ASCII/汉字的基址靠 Font_FindA() 现场标定。
 */

#ifndef HANDSET_FONTCHIP_H
#define HANDSET_FONTCHIP_H

#include <stdint.h>

/** 读任意地址的原始字节 */
void Font_Read(uint32_t addr, uint8_t *buf, uint16_t len);

/**
 * @brief 在整片地址空间里找 'A'（8x16 竖置横排）的 16 字节点阵
 * @param[out] addr 找到的地址（'A' 所在处）
 * @return 1 = 找到，0 = 没找到
 * @note  扫描步长 16 B，范围 0x000000 ~ 0x07FFF0
 */
uint8_t Font_FindA(uint32_t *addr);

/** 'A' 的标准点阵（规格书 §7 校验向量） */
extern const uint8_t g_font_a_ref[16];

/* ===================== 地址换算（2026-12-10 台架实测标定） =====================
 * ASCII 8x16：实测 0x3B900 处是字符 '4'(0x34)，反推
 *             基址 = 0x3B900 - (0x34-0x20)*16 = 0x3B7C0（与高通官方库一致）
 *             => 'A' 在 0x3B9D0
 * GB2312 16x16：'啊'(B0A1) 实测在 0x69C0 = 846*32 => 基址 0，与官方库公式一致
 *   idx = 846 + (hi-0xB0)*94 + (lo-0xA1)
 *
 * 注：规格书 §7 给的"字母A 点阵数据"在本芯片上实际对应 '4' 的字形，
 *     不能拿它当 'A' 去扫地址，已踩过坑。
 */
#define FONT_ASCII_BASE   0x0003B7C0UL
#define FONT_GB_BASE      0x00000000UL

uint32_t Font_AsciiAddr(uint8_t c);
uint32_t Font_GbAddr(uint8_t hi, uint8_t lo);

/** 读一个 ASCII 字符的 8x16 点阵（16 字节） */
void Font_ReadAscii(uint8_t c, uint8_t *buf16);

/** 读一个汉字的 16x16 点阵（32 字节） */
void Font_ReadGb(uint8_t hi, uint8_t lo, uint8_t *buf32);

#endif /* HANDSET_FONTCHIP_H */
