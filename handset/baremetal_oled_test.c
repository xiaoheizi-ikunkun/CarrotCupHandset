/**
 * @file    baremetal_oled_test.c
 * @brief   裸寄存器 OLED 自检：不依赖 HAL / 时钟配置 / SysTick / 中断
 * @owner   B 线
 *
 * 为什么要有这个：
 *   正常的 Oled_Init 走的是 HAL + 72 MHz 时钟 + SysTick 延时。只要其中任何一环
 *   有问题（晶振不起、SysTick 没跑、HAL 初始化失败），屏都不会亮，而且看不出是哪一环。
 *   这个版本只做四件事：
 *     1. 直接往 RCC 寄存器开 GPIOA/GPIOB 时钟
 *     2. 直接写 CRL/CRH 配引脚
 *     3. 用纯忙等延时（不靠 SysTick）
 *     4. 软件 SPI 发 SSD1306 初始化 + 全屏点亮
 *   跑在复位默认的 8 MHz HSI 上，不配置任何时钟。
 *
 * 判定：
 *   屏整屏全亮 -> 硬件（芯片 GPIO + 接线 + 屏）全部正常，问题在正常固件的分层里
 *   屏还是不亮 -> 硬件问题（接线 / 屏 / 供电），跟固件无关
 */

#include "baremetal_oled_test.h"

#include "main.h"

/* ---- 引脚（与正式固件一致）----
 * PB7  CLK
 * PB8  MOS
 * PB9  DC
 * PB11 CS1
 * PB0  CS2
 * PA4  FSO（输入，本测试不用）
 */

#define PIN_CLK     GPIO_PIN_7
#define PIN_MOS     GPIO_PIN_8
#define PIN_DC      GPIO_PIN_9
#define PIN_CS1     GPIO_PIN_11
#define PIN_CS2     GPIO_PIN_0

static void bm_delay(volatile uint32_t n)
{
    while (n-- != 0U)
    {
        __NOP();
    }
}

static void bm_clk_hi(void) { GPIOB->BSRR = (uint32_t)PIN_CLK; }
static void bm_clk_lo(void) { GPIOB->BRR  = (uint32_t)PIN_CLK; }
static void bm_mos_hi(void) { GPIOB->BSRR = (uint32_t)PIN_MOS; }
static void bm_mos_lo(void) { GPIOB->BRR  = (uint32_t)PIN_MOS; }
static void bm_dc_hi(void)  { GPIOB->BSRR = (uint32_t)PIN_DC; }
static void bm_dc_lo(void)  { GPIOB->BRR  = (uint32_t)PIN_DC; }
static void bm_cs1_hi(void) { GPIOB->BSRR = (uint32_t)PIN_CS1; }
static void bm_cs1_lo(void) { GPIOB->BRR  = (uint32_t)PIN_CS1; }
static void bm_cs2_hi(void) { GPIOB->BSRR = (uint32_t)PIN_CS2; }

/** 软件 SPI 写一个字节（MSB 先行，模式 0），故意放慢 */
static void bm_spi(uint8_t b)
{
    uint8_t i;

    for (i = 0U; i < 8U; i++)
    {
        if ((b & 0x80U) != 0U)
        {
            bm_mos_hi();
        }
        else
        {
            bm_mos_lo();
        }

        b = (uint8_t)(b << 1);

        bm_clk_hi();
        bm_delay(2U);
        bm_clk_lo();
        bm_delay(2U);
    }
}

static void bm_cmd(uint8_t c)
{
    bm_cs1_lo();
    bm_dc_lo();
    bm_spi(c);
    bm_cs1_hi();
}

void Handset_Baremetal_OledTest(void)
{
    uint16_t i;

    /* 1. 开 GPIOA / GPIOB 时钟（复位默认 8 MHz HSI） */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;
    (void)RCC->APB2ENR;                     /* 读一次，保证时钟已生效 */

    /* 2. 配引脚
     *   CRL 管 Pin0~7，CRH 管 Pin8~15，每脚 4 位：
     *     输出推挽 2 MHz = MODE 10 + CNF 00 = 0b0010 = 0x2
     *     输入上拉     = MODE 00 + CNF 10 = 0b1000 = 0x8
     */
    GPIOB->CRL = (GPIOB->CRL & ~(0xFUL << 0))  | (0x2UL << 0);    /* PB0  CS2  */
    GPIOB->CRL = (GPIOB->CRL & ~(0xFUL << 28)) | (0x2UL << 28);   /* PB7  CLK  */

    GPIOB->CRH = (GPIOB->CRH & ~(0xFUL << 0))  | (0x2UL << 0);    /* PB8  MOS  */
    GPIOB->CRH = (GPIOB->CRH & ~(0xFUL << 4))  | (0x2UL << 4);    /* PB9  DC   */
    GPIOB->CRH = (GPIOB->CRH & ~(0xFUL << 12)) | (0x2UL << 12);   /* PB11 CS1  */

    GPIOA->CRL = (GPIOA->CRL & ~(0xFUL << 16)) | (0x8UL << 16);   /* PA4  FSO  */
    GPIOA->ODR |= GPIO_PIN_4;                                     /* 上拉 */

    /* 3. 空闲电平 + 等电源稳定（8 MHz 下约 300 ms，粗算即可） */
    bm_clk_lo();
    bm_mos_lo();
    bm_dc_lo();
    bm_cs1_hi();
    bm_cs2_hi();

    bm_delay(400000U);

    /* 4. SSD1306 初始化（与正式固件同一套命令） */
    bm_cmd(0xAEU);              /* display off */

    bm_cmd(0xD5U); bm_cmd(0x80U);
    bm_cmd(0xA8U); bm_cmd(0x3FU);
    bm_cmd(0xD3U); bm_cmd(0x00U);
    bm_cmd(0x40U);
    bm_cmd(0x8DU); bm_cmd(0x14U);   /* 电荷泵开 */
    bm_cmd(0x20U); bm_cmd(0x00U);
    bm_cmd(0xA1U);
    bm_cmd(0xC8U);
    bm_cmd(0xDAU); bm_cmd(0x12U);
    bm_cmd(0x81U); bm_cmd(0xCFU);
    bm_cmd(0xD9U); bm_cmd(0xF1U);
    bm_cmd(0xDBU); bm_cmd(0x40U);
    bm_cmd(0xA4U);
    bm_cmd(0xA6U);
    bm_cmd(0x2EU);
    bm_cmd(0xAFU);              /* display on */

    bm_delay(100000U);

    /* 5. 全屏点亮：设窗口后连续写 1024 个 0xFF */
    bm_cmd(0x21U); bm_cmd(0x00U); bm_cmd(0x7FU);   /* 列 0~127 */
    bm_cmd(0x22U); bm_cmd(0x00U); bm_cmd(0x07U);   /* 页 0~7   */

    bm_cs1_lo();
    bm_dc_hi();
    for (i = 0U; i < 1024U; i++)
    {
        bm_spi(0xFFU);
    }
    bm_cs1_hi();

    /* 6. 停在这里，保持全亮 */
    while (1)
    {
        bm_delay(200000U);
    }
}
