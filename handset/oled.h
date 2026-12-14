/**
 * @file    oled.h
 * @brief   SSD1306 128x64 软件 SPI 驱动（含 5x7 小字与 8x16 字模绘制）
 * @owner   B 线
 *
 * 引脚（模块手册《8Pin 接口定义》）：
 *   CLK=PB7  MOS=PB8  DC=PB9  CS1=PB11  CS2=PB0  FSO=PA4（输入）
 *   VCC=3V3  GND=GND
 */

#ifndef HANDSET_OLED_H
#define HANDSET_OLED_H

#include <stdint.h>

/** 初始化 6 个 GPIO（MOS/CLK/DC/CS1/CS2 输出，FSO 输入） */
void Oled_Pins_Init(void);

/** 发 SSD1306 初始化序列并清屏 */
void Oled_Init(void);

/** 清空帧缓存（只清缓存，不上屏） */
void Oled_Clear(void);

/** 整个缓存填同一个字节（0x00 全灭 / 0xFF 全亮 / 0xAA|0x55 棋盘） */
void Oled_Fill(uint8_t pattern);

/** 画点（带裁剪），on=1 亮 */
void Oled_SetPixel(int16_t x, int16_t y, uint8_t on);

/** 把缓存整屏刷到屏上 */
void Oled_Flush(void);

/** 5x7 小字（只含 0-9 A-F N O E @ : 空格） */
void Oled_Text5x7(int16_t x, int16_t y, const char *s);

/**
 * @brief 5x7 小字，带整数放大
 * @param scale 1=原始 5x7；2=10x14；3=15x21（字宽含 1 像素间距）
 */
void Oled_Text5x7Scale(int16_t x, int16_t y, const char *s, uint8_t scale);

/** 打印 4 位十六进制 */
void Oled_Hex4(int16_t x, int16_t y, uint16_t v);

/** 打印 6 位十六进制（地址用） */
void Oled_Hex6(int16_t x, int16_t y, uint32_t v);

/**
 * @brief 画 8x16 字模（竖置横排，8 字节=上半 8 列，后 8 字节=下半）
 * @param scale 放大倍数（1=8x16，4=32x64）
 */
void Oled_DrawGlyph8x16(int16_t x, int16_t y, const uint8_t *bmp, uint8_t scale);

/**
 * @brief 画 16x16 汉字字模（竖置横排）
 * @param bmp 32 字节：前 16 = 上半（rows0-7，16 列），后 16 = 下半（rows8-15）
 */
void Oled_DrawGlyph16x16(int16_t x, int16_t y, const uint8_t *bmp, uint8_t scale);

/** 帧缓存指针（1024 B，页优先：每页 128 字节） */
uint8_t *Oled_Buffer(void);

/** 软件 SPI 写/读（给字库芯片复用；调用者自己管 CS/DC） */
void    Oled_SpiWrite(uint8_t b);
uint8_t Oled_SpiRead(void);

/** 片选控制：high=1 释放，high=0 选中 */
void Oled_Cs1(uint8_t high);
void Oled_Cs2(uint8_t high);

/** 整屏反白：on=1 反白（急停用） */
void Oled_SetInvert(uint8_t on);

/** 整屏强制点亮/恢复：on=1 全部像素亮（0xA5，不看显存）；on=0 回到显存内容（0xA4） */
void Oled_SetEntireOn(uint8_t on);

/* ===== 走字库芯片的画字接口（地址换算见 fontchip.h） ===== */

/** 画一个 ASCII 字符（8x16） */
void Oled_DrawAscii(int16_t x, int16_t y, uint8_t c, uint8_t scale);

/** 画一个汉字（16x16，hi/lo 为 GB2312 内码两字节） */
void Oled_DrawGb(int16_t x, int16_t y, uint8_t hi, uint8_t lo, uint8_t scale);

/**
 * @brief 画 GB2312 编码的字符串
 * @param s 以 0x00 结尾；<0x80 按 ASCII 画，>=0x80 取两字节当汉字
 */
void Oled_TextGb(int16_t x, int16_t y, const uint8_t *s, uint8_t scale);

#endif /* HANDSET_OLED_H */
