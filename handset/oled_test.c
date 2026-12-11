/**
 * @file    oled_test.c
 * @brief   OLED + 字库芯片 台架自检 v9：中文 + ASCII 混排最终验证
 * @owner   B 线
 *
 * 2026-12-10 台架标定（全部实拍确认）：
 *   - 屏方向：0xA1 + 0xC8，不镜像
 *   - ASCII 8x16 基址 = 0x3B7C0（实测 0x3B900 是字符 '4'）
 *   - GB2312 基址 = 0，'啊'(B0A1) 在 0x69C0 = 846*32
 */

#include "oled_test.h"

#include "main.h"

#include "config.h"
#include "fontchip.h"
#include "oled.h"

/* GB2312 编码的字符串（源码是 UTF-8，所以这里直接写内码字节） */
static const uint8_t kTxtCn[]   = { 0xD6U, 0xD0U, 0xCEU, 0xC4U, 0x00U };              /* 中文 */
static const uint8_t kTxtMode[] = { 0xC4U, 0xA3U, 0xCAU, 0xBDU, 0x00U };              /* 模式 */
static const uint8_t kTxtAh[]   = { 0xB0U, 0xA1U, 0xB0U, 0xA2U, 0xB0U, 0xA3U, 0x00U }; /* 啊阿埃 */
static const uint8_t kTxtTest[] = { 0xB2U, 0xE2U, 0xCAU, 0xD4U, 0x00U };              /* 测试 */

void Handset_OledTest_Run(void)
{
    Oled_Pins_Init();
    Oled_Init();

    Oled_Clear();

    /* 第 1 行（黄区）：中文 + 型号 */
    Oled_TextGb(0, 0, kTxtCn, 1U);
    Oled_TextGb(36, 0, (const uint8_t *)"V2.1", 1U);

    /* 第 2 行：模式 + 编号 */
    Oled_TextGb(0, 16, kTxtMode, 1U);
    Oled_TextGb(36, 16, (const uint8_t *)"M0", 1U);

    /* 第 3 行：连续三个汉字（啊、阿、埃） */
    Oled_TextGb(0, 32, kTxtAh, 1U);

    /* 第 4 行：测试 + 数字 */
    Oled_TextGb(0, 48, kTxtTest, 1U);
    Oled_TextGb(36, 48, (const uint8_t *)"123", 1U);

    Oled_Flush();

    while (1)
    {
        HAL_Delay(1000U);
    }
}
