/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "board.h"
#include "key.h"
#include "led.h"
#include "tick.h"
#include "joy.h"
#include "panel_control.h"
#include "led_map.h"
#include "frame_tx.h"
#include "emergency_stop.h"
#include "lora.h"
#include "watchdog.h"
#include "config.h"
#include "handset_state.h"
#include "oled_test.h"
#include "oled_demo.h"
#include "status_view.h"
#include "bringup.h"
#include "baremetal_oled_test.h"
#include "oled.h"
#include "fontchip.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

#if (HANDSET_OLED_FIRST_TEST == 1)
  /* 用"正式驱动"，但在 HAL_Init / 时钟配置之前跑（复位默认 8 MHz HSI）。
   * 此时 SysTick 还没起来，所以构建时必须带 -DOLED_POWERON_DELAY_MS=0，
   * 上电等待改用下面的忙等。
   * 只发 0xA5（整屏强制点亮，不经过显存）——用来判断"命令路"通不通。 */
  {
    volatile uint32_t dly;

    Oled_Pins_Init();

    for (dly = 0U; dly < 300000U; dly++)
    {
      __NOP();
    }

    Oled_Init();
    Oled_SetEntireOn(1U);

    while (1)
    {
    }
  }
#elif (HANDSET_OLED_FIRST_TEST == 2)
  /* 同上，但走完整路径：初始化后填白并刷屏 —— 判断"数据路"通不通 */
  {
    volatile uint32_t dly;

    Oled_Pins_Init();

    for (dly = 0U; dly < 300000U; dly++)
    {
      __NOP();
    }

    Oled_Init();
    Oled_Fill(0xFFU);
    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_BAREMETAL_TEST != 0)
  /* 裸寄存器点屏：不配时钟、不进 HAL，跑在复位默认 8 MHz 上，整屏全亮后停住。
   * 用来区分"硬件/接线问题"和"正常固件的分层问题"。 */
  Handset_Baremetal_OledTest();   /* 不返回 */
#endif

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* 补上 ADC + DMA 初始化（原主的 MX 调用还在后面，测试块在此处循环不返回） */
  MX_DMA_Init();
  MX_ADC1_Init();

#if (HANDSET_OLED_FIRST_TEST == 36)
  /* PA0..PA7 全部 ADC 通道扫描：推右杆左右，看哪个通道跟着变。 */
  {
    uint32_t last = 0U;
    uint32_t now;
    uint32_t guard;
    uint16_t raw[8];
    uint8_t  ch;
    GPIO_InitTypeDef g;

    SystemClock_Config();
    MX_GPIO_Init();
    StatusView_Start();
    Handset_Joy_Init();

    /* 把 PA0..PA7 全配成模拟输入 */
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
            GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &g);

    while (1)
    {
      now = Handset_GetTickMs();
      if ((now - last) < 300U)
      {
        continue;
      }
      last = now;

      for (ch = 0U; ch < 8U; ch++)
      {
        ADC1->SQR1 = 0U;
        ADC1->SQR3 = (uint32_t)ch;
        ADC1->SR = 0U;
        ADC1->CR2 |= (ADC_CR2_SWSTART | ADC_CR2_EXTTRIG);
        for (guard = 0U; guard < 20000U; guard++) { __NOP(); }
        raw[ch] = (uint16_t)(ADC1->DR & 0x0FFFU);
      }

      Oled_Clear();
      Oled_Text5x7(0, 0,  "ADC SCAN PA0..PA7");
      Oled_Text5x7(0, 10, "0");
      Oled_Hex4(12, 10, raw[0]);
      Oled_Text5x7(44, 10, "1");
      Oled_Hex4(56, 10, raw[1]);
      Oled_Text5x7(88, 10, "2");
      Oled_Hex4(100, 10, raw[2]);

      Oled_Text5x7(0, 20, "3");
      Oled_Hex4(12, 20, raw[3]);
      Oled_Text5x7(44, 20, "4");
      Oled_Hex4(56, 20, raw[4]);
      Oled_Text5x7(88, 20, "5");
      Oled_Hex4(100, 20, raw[5]);

      Oled_Text5x7(0, 30, "6");
      Oled_Hex4(12, 30, raw[6]);
      Oled_Text5x7(44, 30, "7");
      Oled_Hex4(56, 30, raw[7]);

      Oled_Text5x7(0, 44, "push R-stick L/R");

      Oled_Flush();
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 35)
  /* PA7 全模式读数：输出回读 / 下拉 / 上拉 / 浮空 / ADC。
   * 推右杆左右，看哪几格跟着变。 */
  {
    uint32_t last = 0U;
    uint32_t now;
    uint32_t guard;
    uint16_t a7;
    uint8_t  o1, o0, pd, pu, fl;
    GPIO_InitTypeDef g;

    SystemClock_Config();
    MX_GPIO_Init();
    StatusView_Start();
    Handset_Joy_Init();

    while (1)
    {
      now = Handset_GetTickMs();
      if ((now - last) < 300U)
      {
        continue;
      }
      last = now;

      /* 1) 输出高 / 输出低 + 回读 */
      g.Pin = GPIO_PIN_7;
      g.Mode = GPIO_MODE_OUTPUT_PP;
      g.Pull = GPIO_NOPULL;
      g.Speed = GPIO_SPEED_FREQ_LOW;
      HAL_GPIO_Init(GPIOA, &g);

      HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
      for (guard = 0U; guard < 2000U; guard++) { __NOP(); }
      o1 = (uint8_t)(((GPIOA->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U);

      HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
      for (guard = 0U; guard < 2000U; guard++) { __NOP(); }
      o0 = (uint8_t)(((GPIOA->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U);

      /* 2) 下拉 / 上拉 / 浮空 数字读 */
      g.Mode = GPIO_MODE_INPUT;

      g.Pull = GPIO_PULLDOWN;
      HAL_GPIO_Init(GPIOA, &g);
      for (guard = 0U; guard < 2000U; guard++) { __NOP(); }
      pd = (uint8_t)(((GPIOA->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U);

      g.Pull = GPIO_PULLUP;
      HAL_GPIO_Init(GPIOA, &g);
      for (guard = 0U; guard < 2000U; guard++) { __NOP(); }
      pu = (uint8_t)(((GPIOA->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U);

      g.Pull = GPIO_NOPULL;
      HAL_GPIO_Init(GPIOA, &g);
      for (guard = 0U; guard < 2000U; guard++) { __NOP(); }
      fl = (uint8_t)(((GPIOA->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U);

      /* 3) 模拟 + ADC 通道 7 */
      g.Mode = GPIO_MODE_ANALOG;
      g.Pull = GPIO_NOPULL;
      HAL_GPIO_Init(GPIOA, &g);

      ADC1->SQR1 = 0U;
      ADC1->SQR3 = 7U;
      ADC1->SR = 0U;
      ADC1->CR2 |= (ADC_CR2_SWSTART | ADC_CR2_EXTTRIG);
      for (guard = 0U; guard < 200000U; guard++) { __NOP(); }
      a7 = (uint16_t)(ADC1->DR & 0x0FFFU);

      Oled_Clear();
      Oled_Text5x7(0, 0,  "O1");
      Oled_DrawAscii(20, 0, (uint8_t)('0' + o1), 1U);
      Oled_Text5x7(36, 0, "O0");
      Oled_DrawAscii(56, 0, (uint8_t)('0' + o0), 1U);

      Oled_Text5x7(0, 12, "PD");
      Oled_DrawAscii(20, 12, (uint8_t)('0' + pd), 1U);
      Oled_Text5x7(36, 12, "PU");
      Oled_DrawAscii(56, 12, (uint8_t)('0' + pu), 1U);
      Oled_Text5x7(72, 12, "FL");
      Oled_DrawAscii(92, 12, (uint8_t)('0' + fl), 1U);

      Oled_Text5x7(0, 26, "ADC7");
      Oled_Hex4(40, 26, a7);

      Oled_Text5x7(0, 42, "Push L/R and watch");

      Oled_Flush();
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 34)
  /* PA7 输出高/低（每 0.5 s 翻转）：量摇杆第 5 脚是否跟着 0<->3.3V。
   * 跟着 -> 线/脚都通；不跟 -> 连接问题。 */
  {
    uint32_t last = 0U;
    uint32_t now;
    uint8_t  level = 0U;
    GPIO_InitTypeDef g;

    SystemClock_Config();
    MX_GPIO_Init();
    StatusView_Start();

    g.Pin = GPIO_PIN_7;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &g);

    while (1)
    {
      now = Handset_GetTickMs();
      if ((now - last) >= 500U)
      {
        last = now;
        level = (uint8_t)(level ^ 1U);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, (level != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);

        Oled_Clear();
        Oled_Text5x7(0, 0, (level != 0U) ? "PA7 OUT 1" : "PA7 OUT 0");
        Oled_Text5x7(0, 16, "measure j-stick pin5");
        Oled_Flush();
      }
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 33)
  /* PA7 诊断：ADC 读数 vs 数字输入读数（判"引脚有没有收到电压"）。 */
  {
    uint32_t now;
    uint32_t guard;
    uint16_t a7;
    uint8_t  d7;
    uint8_t  frame;
    GPIO_InitTypeDef g;

    SystemClock_Config();
    MX_GPIO_Init();
    StatusView_Start();
    Handset_Joy_Init();

    while (1)
    {
      now = Handset_GetTickMs();
      frame = (uint8_t)((now / 200U) & 1U);

      if (frame != 0U)
      {
        /* 数字输入（下拉）：>=约 2V 读 1，<=约 1V 读 0，中间不确定 */
        g.Pin = GPIO_PIN_7;
        g.Mode = GPIO_MODE_INPUT;
        g.Pull = GPIO_PULLDOWN;
        HAL_GPIO_Init(GPIOA, &g);
        for (guard = 0U; guard < 200U; guard++) { __NOP(); }
        d7 = (uint8_t)(((GPIOA->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U);

        Oled_Clear();
        Oled_Text5x7(0, 0, "PA7 DIG");
        Oled_DrawAscii(60, 0, (uint8_t)('0' + d7), 1U);
        Oled_Text5x7(0, 16, "VY2");
        Oled_Text5x7(0, 32, "push L=1 R=0");
        Oled_Flush();
      }
      else
      {
        /* 模拟输入 + 采一次通道 7 */
        g.Pin = GPIO_PIN_7;
        g.Mode = GPIO_MODE_ANALOG;
        g.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(GPIOA, &g);

        ADC1->SQR1 = 0U;
        ADC1->SQR3 = 7U;
        ADC1->SR = 0U;
        ADC1->CR2 |= (ADC_CR2_SWSTART | ADC_CR2_EXTTRIG);
        for (guard = 0U; guard < 200000U; guard++) { __NOP(); }
        a7 = (uint16_t)(ADC1->DR & 0x0FFFU);

        Oled_Clear();
        Oled_Text5x7(0, 0, "PA7 ADC");
        Oled_Hex4(60, 0, a7);
        Oled_Text5x7(0, 16, "C3");
        Oled_Text5x7(0, 32, "push L=R3 up");
        Oled_Flush();
      }

      HAL_Delay(100U);
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 32)
  /* 摇杆数值（归一化 + 原始 ADC + 中心）+ 单控/模式/候选闪烁。 */
  {
    uint32_t last = 0U;
    uint32_t last_tick = 0U;
    uint32_t now;
    uint8_t  single;
    uint8_t  imode;
    uint8_t  csrc;
    uint8_t  cval;
    uint8_t  hasc;
    uint8_t  blink;
    int32_t  v;
    char     sb[10];
    uint8_t  k;
    uint16_t r0, r1, r2, r3;
    uint16_t c0, c1, c2, c3;

    SystemClock_Config();
    MX_GPIO_Init();

    StatusView_Start();
    Handset_Key_Init();
    Handset_Panel_Control_Init();
    Handset_Joy_Init();

    while (1)
    {
      now = Handset_GetTickMs();
      if (now != last_tick)
      {
        last_tick = now;
        Handset_Key_Scan1ms();
        Handset_Joy_Update();
        Handset_Panel_Control_Update();
      }

      blink = (uint8_t)((now / 250U) & 1U);

      if ((now - last) < 100U)
      {
        continue;
      }
      last = now;

      single = Handset_Panel_GetSingleControl();
      imode  = g_handset_state.mode;
      hasc = Handset_Panel_GetCandidate(&csrc, &cval);
      Handset_Joy_GetRaw(&r0, &r1, &r2, &r3);
      Handset_Joy_GetCenter(&c0, &c1, &c2, &c3);

      Oled_Clear();

      /* 归一化 */
      v = (int32_t)g_handset_state.vx; k = 0U;
      if (v < 0) { sb[k++] = '-'; v = -v; }
      if (v >= 100)
      {
        sb[k++] = (char)('0' + (v / 100));
        sb[k++] = (char)('0' + ((v / 10) % 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else if (v >= 10)
      {
        sb[k++] = (char)('0' + (v / 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else
      {
        sb[k++] = (char)('0' + v);
      }
      sb[k] = '\0';
      Oled_Text5x7(0, 0, "VX");   Oled_Text5x7(20, 0, sb);

      v = (int32_t)g_handset_state.vy; k = 0U;
      if (v < 0) { sb[k++] = '-'; v = -v; }
      if (v >= 100)
      {
        sb[k++] = (char)('0' + (v / 100));
        sb[k++] = (char)('0' + ((v / 10) % 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else if (v >= 10)
      {
        sb[k++] = (char)('0' + (v / 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else
      {
        sb[k++] = (char)('0' + v);
      }
      sb[k] = '\0';
      Oled_Text5x7(64, 0, "VY");  Oled_Text5x7(84, 0, sb);

      v = (int32_t)g_handset_state.vx2; k = 0U;
      if (v < 0) { sb[k++] = '-'; v = -v; }
      if (v >= 100)
      {
        sb[k++] = (char)('0' + (v / 100));
        sb[k++] = (char)('0' + ((v / 10) % 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else if (v >= 10)
      {
        sb[k++] = (char)('0' + (v / 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else
      {
        sb[k++] = (char)('0' + v);
      }
      sb[k] = '\0';
      Oled_Text5x7(0, 8, "VX2");  Oled_Text5x7(28, 8, sb);

      v = (int32_t)g_handset_state.vy2; k = 0U;
      if (v < 0) { sb[k++] = '-'; v = -v; }
      if (v >= 100)
      {
        sb[k++] = (char)('0' + (v / 100));
        sb[k++] = (char)('0' + ((v / 10) % 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else if (v >= 10)
      {
        sb[k++] = (char)('0' + (v / 10));
        sb[k++] = (char)('0' + (v % 10));
      }
      else
      {
        sb[k++] = (char)('0' + v);
      }
      sb[k] = '\0';
      Oled_Text5x7(64, 8, "VY2"); Oled_Text5x7(92, 8, sb);

      /* 原始 ADC / 中心 */
      Oled_Text5x7(0, 16, "R1");  Oled_Hex4(18, 16, r1);
      Oled_Text5x7(64, 16, "C1"); Oled_Hex4(82, 16, c1);

      Oled_Text5x7(0, 24, "R3");  Oled_Hex4(18, 24, r3);
      Oled_Text5x7(64, 24, "C3"); Oled_Hex4(82, 24, c3);

      Oled_Text5x7(0, 32, "R0");  Oled_Hex4(18, 32, r0);
      Oled_Text5x7(64, 32, "R2"); Oled_Hex4(82, 32, r2);

      /* 单控 / 模式 / 候选（闪） */
      Oled_Text5x7(0, 40, "S");
      Oled_DrawAscii(12, 40, (uint8_t)('0' + (single > 9U ? 9U : single)), 1U);
      Oled_Text5x7(28, 40, "M");
      Oled_DrawAscii(40, 40, (uint8_t)('0' + (imode > 9U ? 9U : imode)), 1U);
      if ((hasc != 0U) && (blink != 0U))
      {
        Oled_Text5x7(56, 40, "C");
        Oled_DrawAscii(68, 40, (uint8_t)('0' + (csrc > 9U ? 9U : csrc)), 1U);
        Oled_Text5x7(84, 40, "=");
        Oled_DrawAscii(96, 40, (uint8_t)('0' + (cval > 9U ? 9U : cval)), 1U);
      }

      Oled_Text5x7(0, 52, "MODE2=MAN 3=ARM");

      Oled_Flush();
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 31)
  /* 分段看：Init 能不能返回、中心值能不能读到。延时全部用空循环，不依赖 HAL_Delay。 */
  {
    uint16_t c0 = 0U, c1 = 0U, c2 = 0U, c3 = 0U;
    volatile uint32_t q;

    StatusView_Start();

    Oled_Clear();
    Oled_Text5x7(0, 0, "JOY START");
    Oled_Flush();

    Handset_Joy_Init();

    Oled_Clear();
    Oled_Text5x7(0, 0, "JOY INIT OK");
    Oled_Flush();

    while (1)
    {
      for (q = 0U; q < 200000U; q++) { __NOP(); }
      Handset_Joy_Update();
      Handset_Joy_GetCenter(&c0, &c1, &c2, &c3);

      Oled_Clear();
      Oled_Text5x7(0, 0,  "JOY INIT OK");
      Oled_Text5x7(0, 12, "C0");
      Oled_Hex4(16, 12, c0);
      Oled_Text5x7(0, 24, "C1");
      Oled_Hex4(16, 24, c1);
      Oled_Text5x7(0, 36, "C2");
      Oled_Hex4(16, 36, c2);
      Oled_Text5x7(0, 48, "C3");
      Oled_Hex4(16, 48, c3);
      Oled_Flush();
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 30)
  /* 直读 ADC 状态：ADON 之后等 tSTAB、触发一次 SWSTART、等 1 s，
   * 然后把 SR / DR / CR2 打出来。不依赖 joy.c、不依赖字库。 */
  {
    volatile uint32_t q;
    uint32_t sr;
    uint32_t dr;
    uint32_t cr2;

    StatusView_Start();

    ADC1->CR2 |= ADC_CR2_ADON;
    for (q = 0U; q < 30000U; q++) { __NOP(); }

    ADC1->CR2 |= (ADC_CR2_SWSTART | ADC_CR2_EXTTRIG);

    for (q = 0U; q < 6000000U; q++) { __NOP(); }

    sr  = ADC1->SR;
    dr  = ADC1->DR;
    cr2 = ADC1->CR2;

    Oled_Clear();
    Oled_Text5x7(0, 0,  "ADC STATE");
    Oled_Text5x7(0, 12, "SR");
    Oled_Hex4(24, 12, sr);
    Oled_Text5x7(0, 24, "DR");
    Oled_Hex4(24, 24, dr);
    Oled_Text5x7(0, 36, "CR2");
    Oled_Hex6(24, 36, cr2);
    Oled_Flush();
    while (1) { }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 29)
  /* 看数版：摇杆开着，画复位标志 + 四轴中心值。
   * FLAG 一直 0 且数值在动 -> ADC 没问题，是别的原因在闪。
   * FLAG 反复 1 -> 真在复位。
   * 卡住不动 -> 是卡死。 */
  {
    uint16_t c0 = 0U, c1 = 0U, c2 = 0U, c3 = 0U;
    volatile uint32_t k;

    StatusView_Start();
    Handset_Joy_Init();

    while (1)
    {
      uint32_t csr = RCC->CSR;
      uint8_t  code = 0U;

      if ((csr & RCC_CSR_IWDGRSTF) != 0U)      { code = 3U; }
      else if ((csr & RCC_CSR_SFTRSTF) != 0U)  { code = 4U; }
      else if ((csr & RCC_CSR_WWDGRSTF) != 0U) { code = 5U; }
      else if ((csr & RCC_CSR_LPWRRSTF) != 0U) { code = 6U; }
      else if ((csr & RCC_CSR_PORRSTF) != 0U)  { code = 1U; }
      else if ((csr & RCC_CSR_PINRSTF) != 0U)  { code = 2U; }

      RCC->CSR |= RCC_CSR_RMVF;

      for (k = 0U; k < 2000U; k++) { Handset_Joy_Update(); }
      Handset_Joy_GetCenter(&c0, &c1, &c2, &c3);

      Oled_Clear();
      Oled_Text5x7(0, 0,  "FLAG");
      Oled_DrawAscii(40, 0, (uint8_t)('0' + code), 1U);
      Oled_Text5x7(0, 12, "C0");
      Oled_Hex4(16, 12, c0);
      Oled_Text5x7(0, 24, "C1");
      Oled_Hex4(16, 24, c1);
      Oled_Text5x7(0, 36, "C2");
      Oled_Hex4(16, 36, c2);
      Oled_Text5x7(0, 48, "C3");
      Oled_Hex4(16, 48, c3);
      Oled_Flush();

      HAL_Delay(200U);
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 28)
  /* ADC 探针：只做指定的最小动作，然后画内置小字（不读字库）。
   *   HANDSET_ADC_MODE = 1 → 只 HAL_ADC_Start
   *                    = 2 → Start + 4 次轮询 + Stop
   *   有字 → 这个动作无罪；没字 → 就是这个动作破坏了显示 */
  {
    uint8_t  i;
    uint16_t v;

    StatusView_Start();

#if (HANDSET_ADC_MODE == 27)
    /* 读字库 16 字节，用 5x7 把原始数据打出来（不用字形绘制）。 */
    {
      uint8_t  buf[16];
      uint8_t  k;

      Oled_Pins_Init();
      Oled_Init();
      Oled_Clear();

      Font_Read(Font_AsciiAddr((uint8_t)'A'), buf, 16U);

      Oled_Text5x7(0, 0, "FONT RAW");
      for (k = 0U; k < 16U; k++)
      {
        Oled_Hex4(0, (int16_t)(12 + (k / 4U) * 10), (uint32_t)buf[k]);
      }
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 26)
    /* 只画一个"从字库芯片读出来"的字符（Oled_DrawAscii 会读 FSO）。
     * 能出字 -> 字库读没问题；闪 -> 字库读那条路在 72 MHz 下出问题。 */
    {
      Oled_Pins_Init();
      Oled_Init();
      Oled_Clear();
      Oled_DrawAscii(0, 0, (uint8_t)'A', 1U);
      Oled_Text5x7(0, 24, "FONTCHIP");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 25)
    /* 最简显示测试：只做 OLED 初始化 + 画一行，不经过 StatusView。 */
    {
      Oled_Pins_Init();
      Oled_Init();
      Oled_Clear();
      Oled_Text5x7(0, 0, "HELLO");
      Oled_Text5x7(0, 16, "72MHZ");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 24)
    /* 只读/清复位标志并反复显示，不碰 ADC、不跑主循环。
     * 值一直不变且不闪 -> 没有复位；反复出现 1/2 -> 真在复位。 */
    {
      uint32_t csr = RCC->CSR;
      uint8_t  code = 0U;
      volatile uint32_t q;

      if ((csr & RCC_CSR_IWDGRSTF) != 0U)      { code = 3U; }
      else if ((csr & RCC_CSR_SFTRSTF) != 0U)  { code = 4U; }
      else if ((csr & RCC_CSR_WWDGRSTF) != 0U) { code = 5U; }
      else if ((csr & RCC_CSR_LPWRRSTF) != 0U) { code = 6U; }
      else if ((csr & RCC_CSR_PORRSTF) != 0U)  { code = 1U; }
      else if ((csr & RCC_CSR_PINRSTF) != 0U)  { code = 2U; }

      RCC->CSR |= RCC_CSR_RMVF;

      Oled_Clear();
      Oled_Text5x7(0, 0,  "FLAG");
      Oled_DrawAscii(48, 0, (uint8_t)('0' + code), 1U);
      Oled_Text5x7(0, 20, "HOLDING");
      Oled_Flush();

      for (q = 0U; q < 60000000U; q++) { __NOP(); }

      Oled_Text5x7(0, 36, "STILL HERE");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 23)
    /* 只显示 RCC->CFGR，停 3 秒，不写任何 ADC 寄存器。
     * 用来确认 ADCPRE 分频位到底是不是 /6（=2）。 */
    {
      volatile uint32_t q;
      uint32_t cfgr = RCC->CFGR;
      uint32_t adcpre = (cfgr >> 14) & 3U;

      Oled_Clear();
      Oled_Text5x7(0, 0,  "RCC CFGR");
      Oled_Hex6(0, 12, cfgr);
      Oled_Text5x7(0, 24, "ADCPRE=");
      Oled_DrawAscii(56, 24, (uint8_t)('0' + adcpre), 1U);
      Oled_Text5x7(0, 36, "0=/2 1=/4 2=/6 3=/8");
      Oled_Flush();

      for (q = 0U; q < 60000000U; q++) { __NOP(); }   /* 约 3 秒 */

      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 22)
    /* ① 把 RCC->CFGR 读出来显示（看 ADCPRE 两位到底是几）
     * ② 强制把 ADC 分频改成 /8（9 MHz），再写 ADON。
     *    /8 也不行 -> 与 ADC 时钟无关。 */
    {
      uint32_t cfgr = RCC->CFGR;
      uint32_t adcpre = (cfgr >> 14) & 3U;

      Oled_Clear();
      Oled_Text5x7(0, 0, "CFGR");
      Oled_Hex6(0, 12, cfgr);
      Oled_Text5x7(0, 24, "ADCPRE=");
      Oled_DrawAscii(56, 24, (uint8_t)('0' + adcpre), 1U);
      Oled_Flush();

      RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_ADCPRE) | RCC_CFGR_ADCPRE_DIV8;

      Oled_Clear();
      Oled_Text5x7(0, 0, "SET /8");
      Oled_Flush();

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 = 0U;
      ADC1->CR2 = ADC_CR2_ADON;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADON /8 OK");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 21)
    /* 与 ADC 无关的"负载跳变"实验：把一批 GPIO 高速翻转，制造电流脉冲。
     * 如果板子也复位 -> 供电/去耦本身脆，不是 ADC 的问题。 */
    {
      uint32_t q;

      Oled_Clear();
      Oled_Text5x7(0, 0, "BEFORE STRESS");
      Oled_Flush();

      /* 配 PA0~PA7、PB0~PB15 为推挽输出（避开 PA13/PA14 的 SWD） */
      RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

      GPIOA->CRL = 0x33333333U;
      GPIOB->CRL = 0x33333333U;
      GPIOB->CRH = 0x33333333U;

      for (q = 0U; q < 20000U; q++)
      {
        GPIOA->BSRR = 0x000000FFU;
        GPIOB->BSRR = 0x0000FFFFU;
        GPIOA->BRR  = 0x000000FFU;
        GPIOB->BRR  = 0x0000FFFFU;
      }

      Oled_Clear();
      Oled_Text5x7(0, 0, "AFTER STRESS");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 20)
    /* 写完 ADON 之后**什么都不做**（不画屏），只死循环。
     * 如果这样也复位 -> 是 ADON 写本身；
     * 如果停住不动 -> 是"ADON 之后那次画屏"引发。 */
    {
      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 = 0U;

      Oled_Clear();
      Oled_Text5x7(0, 0, "BEFORE ADON");
      Oled_Flush();

      ADC1->CR2 = ADC_CR2_ADON;

      while (1)
      {
        __NOP();
      }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 19)
    /* 判定"真复位"还是"程序跳回"：
     * 开机先读并清掉复位标志，显示 flag 号，等 1 s，再写 ADON。
     * 下次开机如果 flag=0 -> 没有产生复位事件 -> 是程序跳回；
     * flag=1(POR)/2(PIN)/4(SFT) -> 是真复位。 */
    {
      uint32_t csr = RCC->CSR;
      uint8_t  code = 0U;
      volatile uint32_t q;

      if ((csr & RCC_CSR_IWDGRSTF) != 0U)      { code = 3U; }
      else if ((csr & RCC_CSR_SFTRSTF) != 0U)  { code = 4U; }
      else if ((csr & RCC_CSR_WWDGRSTF) != 0U) { code = 5U; }
      else if ((csr & RCC_CSR_LPWRRSTF) != 0U) { code = 6U; }
      else if ((csr & RCC_CSR_PORRSTF) != 0U)  { code = 1U; }
      else if ((csr & RCC_CSR_PINRSTF) != 0U)  { code = 2U; }

      RCC->CSR |= RCC_CSR_RMVF;

      Oled_Clear();
      Oled_Text5x7(0, 0,  "FLAG:");
      Oled_DrawAscii(40, 0, (uint8_t)('0' + code), 1U);
      Oled_Text5x7(0, 12, "0=none 1=POR");
      Oled_Text5x7(0, 24, "2=PIN 4=SFT");
      Oled_Flush();
      for (q = 0U; q < 2000000U; q++) { __NOP(); }

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 = ADC_CR2_ADON;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADON SET");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 18)
    /* 最紧的时序：画完 CR2 CLEARED 之后，**不等待**，立刻写 ADON，立刻画结果。
     * 画不出 "ADON SET" -> 就是 ADON 这一句。 */
    {
      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 = 0U;

      Oled_Clear();
      Oled_Text5x7(0, 0, "CR2 CLEARED");
      Oled_Flush();

      ADC1->CR2 = ADC_CR2_ADON;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADON SET");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 17)
    /* 先写 CR2=0 清零，再只写 ADON（不用读-改-写），看是不是 CR2 里别的位在作怪。 */
    {
      volatile uint32_t q;
      uint32_t cr2_before = 0U;

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      cr2_before = ADC1->CR2;

      Oled_Clear();
      Oled_Text5x7(0, 0, "CR2 BEFORE");
      Oled_Hex6(0, 16, cr2_before);
      Oled_Flush();
      for (q = 0U; q < 400000U; q++) { __NOP(); }

      ADC1->CR2 = 0U;

      Oled_Clear();
      Oled_Text5x7(0, 0, "CR2 CLEARED");
      Oled_Flush();
      for (q = 0U; q < 400000U; q++) { __NOP(); }

      ADC1->CR2 = ADC_CR2_ADON;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADON SET");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 16)
    /* 改用 ADC2（同一批引脚 PA0/1/6/7）试：若 ADC2 能工作而 ADC1 不行，
     * 说明 ADC1 外设本身有问题，摇杆可以改走 ADC2。 */
    {
      volatile uint32_t q;
      uint16_t v0 = 0U;
      uint16_t v1 = 0U;

      RCC->APB2ENR |= RCC_APB2ENR_ADC2EN;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADC2 CLK");
      Oled_Flush();
      for (q = 0U; q < 400000U; q++) { __NOP(); }

      ADC2->CR2 |= ADC_CR2_ADON;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADC2 ADON");
      Oled_Flush();
      for (q = 0U; q < 400000U; q++) { __NOP(); }

      ADC2->SQR1 = 0U;
      ADC2->SQR3 = 0U;
      ADC2->SMPR2 = (ADC2->SMPR2 & ~(7UL << 0)) | (7UL << 0);
      ADC2->CR2 |= ADC_CR2_SWSTART;
      for (q = 0U; q < 40000U; q++) { __NOP(); }
      v0 = (uint16_t)(ADC2->DR & 0x0FFFU);

      ADC2->CR2 |= ADC_CR2_SWSTART;
      for (q = 0U; q < 40000U; q++) { __NOP(); }
      v1 = (uint16_t)(ADC2->DR & 0x0FFFU);

      Oled_Clear();
      Oled_Text5x7(0, 0,  "ADC2 OK");
      Oled_Text5x7(0, 16, "V0=");
      Oled_Hex4(24, 16, (uint32_t)v0);
      Oled_Text5x7(0, 28, "V1=");
      Oled_Hex4(24, 28, (uint32_t)v1);
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 15)
    /* 只开 ADC 时钟，**不写 ADON**。若这版也复位 -> 是"开时钟"那一下。 */
    {
      volatile uint32_t q;

      Oled_Clear();
      Oled_Text5x7(0, 0, "BEFORE CLK");
      Oled_Flush();
      for (q = 0U; q < 2000000U; q++) { __NOP(); }

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

      Oled_Clear();
      Oled_Text5x7(0, 0, "CLK ON");
      Oled_Flush();
      for (q = 0U; q < 2000000U; q++) { __NOP(); }

      Oled_Clear();
      Oled_Text5x7(0, 0, "ALIVE");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 14)
    /* 对照实验：与 13 完全相同的循环和画屏，**但一行 ADC 寄存器都不写**。
     * 如果这个也复位 -> 问题与 ADC 无关，是循环/画屏本身。 */
    {
      volatile uint32_t q;
      uint8_t s = 0U;

      for (s = 0U; s < 5U; s++)
      {
        Oled_Clear();
        Oled_Text5x7(0, 0,  "STEP");
        Oled_DrawAscii(40, 0, (uint8_t)('0' + s), 1U);
        Oled_Flush();
        for (q = 0U; q < 300000U; q++) { __NOP(); }
      }

      Oled_Clear();
      Oled_Text5x7(0, 0, "ALL DONE");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 13)
    /* 步骤之间**不延时**：每句执行完立刻画 S 号，
     * 最后停住的 S 号 = 最后成功执行的那一句。 */
    {
      volatile uint32_t q;
      uint8_t s = 0U;

      for (s = 0U; s < 5U; s++)
      {
        if (s == 1U) { RCC->APB2ENR |= RCC_APB2ENR_ADC1EN; }
        if (s == 2U) { ADC1->CR2 |= ADC_CR2_ADON; }
        if (s == 3U) { ADC1->SQR1 = 0U; ADC1->SQR3 = 0U; }
        if (s == 4U) { ADC1->CR2 |= ADC_CR2_SWSTART; }

        Oled_Clear();
        Oled_Text5x7(0, 0,  "STEP");
        Oled_DrawAscii(40, 0, (uint8_t)('0' + s), 1U);
        Oled_Flush();
        for (q = 0U; q < 300000U; q++) { __NOP(); }
      }

      Oled_Clear();
      Oled_Text5x7(0, 0, "ALL DONE");
      Oled_Flush();
      while (1) { }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 12)
    /* 逐句标号：每执行一句就画一个 S 号，看究竟哪一句把程序带回去。 */
    {
      uint32_t n = 0U;

#define SHOW_STEP(s)                                   \
      do {                                             \
        Oled_Clear();                                  \
        Oled_Text5x7(0, 0, "STEP " s);                 \
        Oled_Flush();                                  \
        HAL_Delay(800U);                               \
      } while (0)

      SHOW_STEP("0");

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      SHOW_STEP("1 clock");

      ADC1->CR2 |= ADC_CR2_ADON;
      SHOW_STEP("2 adon");

      ADC1->SQR1 = 0U;
      ADC1->SQR3 = 0U;
      SHOW_STEP("3 sqr");

      ADC1->CR2 |= ADC_CR2_SWSTART;
      SHOW_STEP("4 swstart");

#undef SHOW_STEP

      while (1)
      {
        Oled_Clear();
        Oled_Text5x7(0, 0, "ALIVE");
        Oled_Text5x7(0, 16, "N=");
        Oled_Hex4(16, 16, n);
        Oled_Flush();
        n++;
        HAL_Delay(400U);
      }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 11)
    /* 分三段：先画 BEFORE；打开 ADC；再进循环画递增的 AFTER n。
     * 用来区分：ADC 无害 / 屏失效 / 板子在重启。 */
    {
      uint32_t n = 0U;

      Oled_Clear();
      Oled_Text5x7(0, 0, "BEFORE");
      Oled_Flush();
      HAL_Delay(1000U);

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 |= ADC_CR2_ADON;

      while (1)
      {
        Oled_Clear();
        Oled_Text5x7(0, 0, "AFTER");
        Oled_Text5x7(0, 16, "N=");
        Oled_Hex4(16, 16, n);
        Oled_Flush();

        n++;
        HAL_Delay(500U);
      }
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 10)
    /* 只使能 ADC 时钟 + ADON，**不启动任何转换**，然后画字。
     * 有字 -> 是"转换"那一下的电流；没字/复位 -> 是 ADC 块/VDDA 本身。 */
    {
      uint32_t csr = RCC->CSR;
      uint8_t  code = 1U;
      volatile uint32_t q;

      if ((csr & RCC_CSR_IWDGRSTF) != 0U)      { code = 3U; }
      else if ((csr & RCC_CSR_SFTRSTF) != 0U)  { code = 4U; }
      else if ((csr & RCC_CSR_PORRSTF) != 0U)  { code = 1U; }
      else if ((csr & RCC_CSR_PINRSTF) != 0U)  { code = 2U; }

      RCC->CSR |= RCC_CSR_RMVF;

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 |= ADC_CR2_ADON;

      for (q = 0U; q < 20000U; q++) { __NOP(); }

      Oled_Clear();
      Oled_Text5x7(0, 0,  "ADON ONLY");
      Oled_Text5x7(0, 12, "LAST:");
      Oled_DrawAscii(40, 12, (uint8_t)('0' + code), 1U);
      Oled_Flush();
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 9)
    /* 先显示"上次复位原因"，等 2 秒，再只开 PA0 启动 ADC。
     * 每次复位重启都会先把原因显示出来。 */
    {
      uint32_t csr = RCC->CSR;
      uint8_t  code = 1U;
      volatile uint32_t q;

      if ((csr & RCC_CSR_IWDGRSTF) != 0U)      { code = 3U; }
      else if ((csr & RCC_CSR_SFTRSTF) != 0U)  { code = 4U; }
      else if ((csr & RCC_CSR_WWDGRSTF) != 0U) { code = 5U; }
      else if ((csr & RCC_CSR_LPWRRSTF) != 0U) { code = 6U; }
      else if ((csr & RCC_CSR_PORRSTF) != 0U)  { code = 1U; }
      else if ((csr & RCC_CSR_PINRSTF) != 0U)  { code = 2U; }

      RCC->CSR |= RCC_CSR_RMVF;

      Oled_Clear();
      Oled_Text5x7(0, 0,  "LAST RESET");
      Oled_Text5x7(0, 12, "CODE:");
      Oled_DrawAscii(38, 12, (uint8_t)('0' + code), 1U);
      Oled_Text5x7(0, 24, "1POR 2PIN 3IWDG");
      Oled_Text5x7(0, 36, "4SFT 5WWDG 6LPWR");
      Oled_Flush();

      HAL_Delay(2000U);

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->SQR1 = 0U;
      ADC1->SQR2 = 0U;
      ADC1->SQR3 = 0U;
      ADC1->SMPR2 = (ADC1->SMPR2 & ~(7UL << 0)) | (7UL << 0);
      ADC1->CR2 |= ADC_CR2_ADON;
      for (q = 0U; q < 20000U; q++) { __NOP(); }
      ADC1->CR2 |= ADC_CR2_SWSTART;

      Oled_Clear();
      Oled_Text5x7(0, 0, "ADC STARTED");
      Oled_Flush();
    }
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 8)
    /* 只开 1 个通道（PA0 / ADC_IN0），全寄存器操作，再画字。
     * 用来判断：是"ADC 本身"还是"某一路模拟输入/引脚"在拖垮电源。 */
    {
      volatile uint32_t q;

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

      ADC1->SQR1 = 0U;                     /* 规则组只 1 个转换 */
      ADC1->SQR2 = 0U;
      ADC1->SQR3 = 0U;                     /* Rank1 = 通道 0 (PA0) */
      ADC1->SMPR2 = (ADC1->SMPR2 & ~(7UL << 0)) | (7UL << 0);  /* 239.5 周期 */

      ADC1->CR2 |= ADC_CR2_ADON;

      for (q = 0U; q < 20000U; q++) { __NOP(); }

      ADC1->CR2 |= ADC_CR2_SWSTART;
    }

    Oled_Clear();
    Oled_Text5x7(0, 0, "ADC CH0");
    Oled_Text5x7(0, 12, "OK");
    Oled_Flush();
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 7)
    /* 完全绕开 HAL，直接写 ADC1 寄存器启动转换，然后立刻画字。
     * 验证：如果这样屏不黑 -> 问题出在 HAL 的 ADC 启动路径上，
     *       摇杆可以改成"直接操作寄存器"来实现。 */
    {
      volatile uint32_t q;

      RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
      ADC1->CR2 |= ADC_CR2_ADON;

      for (q = 0U; q < 20000U; q++) { __NOP(); }

      ADC1->CR2 |= ADC_CR2_SWSTART;
    }

    Oled_Clear();
    Oled_Text5x7(0, 0, "REG ADC");
    Oled_Text5x7(0, 12, "OK");
    Oled_Flush();
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 6)
    /* ADC 启动/停止后，**只重新配置 OLED 的引脚**（不重初始化屏），再画字。
     * 验证：如果这样能救回来 -> ADC 启动改动了引脚配置，而不是把屏搞坏。 */
    (void)HAL_ADC_Start(&hadc1);
    (void)HAL_ADC_Stop(&hadc1);

    Oled_Pins_Init();

    Oled_Clear();
    Oled_Text5x7(0, 0, "PIN REINIT");
    Oled_Text5x7(0, 12, "OK");
    Oled_Flush();
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 4)
    /* ADC 启动 + 停止，然后把 OLED **重新初始化一次**再画字。
     * 验证：如果重新初始化能救回来，就说明 ADC 启动只是把屏的状态搞乱了，
     * 那就可以用"初始化 ADC 后立即重init屏"来兜底。 */
    (void)HAL_ADC_Start(&hadc1);
    (void)HAL_ADC_Stop(&hadc1);

    Oled_Pins_Init();
    Oled_Init();
    Oled_Clear();
    Oled_Text5x7(0, 0, "ADC REINIT");
    Oled_Text5x7(0, 12, "OK");
    Oled_Flush();
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 3)
    /* 前后打标记：判断是"卡在 HAL_ADC_Start 里"还是"它之后屏失效" */
    Oled_Clear();
    Oled_Text5x7(0, 0,  "BEFORE ADC");
    Oled_Text5x7(0, 12, "START HERE");
    Oled_Flush();
    HAL_Delay(800U);

    (void)HAL_ADC_Start(&hadc1);

    Oled_Clear();
    Oled_Text5x7(0, 0,  "AFTER ADC");
    Oled_Text5x7(0, 12, "START OK");
    Oled_Flush();
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 1)
    (void)HAL_ADC_Start(&hadc1);
    (void)i;
    (void)v;
#elif (HANDSET_ADC_MODE == 2)
    (void)HAL_ADC_Start(&hadc1);
    for (i = 0U; i < 4U; i++)
    {
      (void)HAL_ADC_PollForConversion(&hadc1, 2U);
      v = (uint16_t)HAL_ADC_GetValue(&hadc1);
      (void)v;
    }
    (void)HAL_ADC_Stop(&hadc1);
#else
    (void)i;
#endif

    Oled_Clear();
    Oled_Text5x7(0, 0, "ADC TEST");
    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 24)
  /* 用"稳定版"的结构（初始化 + 画一页），然后接**生产主循环**。
   * 稳定 → 这个结构可以直接做成产品固件；
   * 闪   → 问题就在生产主循环的写法上。 */
  {
    StatusView_State_t s;
    uint32_t last_tick = 0U;

    StatusView_Start();

    Handset_Key_Init();
    Handset_EmergencyStop_Init();
    Handset_Lora_Init();
#if (HANDSET_USE_JOY != 0)
    Handset_Joy_Init();
#endif
    Handset_Panel_Control_Init();
    Handset_FrameTx_Init();

    s.mode      = 0U;
    s.terrain   = 0U;
    s.slot      = 0U;
    s.slot_num  = 2U;
    s.single    = 0U;
    s.estop     = 0U;
    s.link_ok   = 1U;
    s.frame_cnt = 0U;
    s.arm_pulse[0] = 1500U;
    s.arm_pulse[1] = 1500U;
    s.arm_pulse[2] = 1500U;
    s.arm_pulse[3] = 1500U;
    (void)s;

#if (HANDSET_T24_LIVE != 0)
    /* 画实时状态（正式版用的那个函数） */
    StatusView_DrawNow();
#else
    StatusView_Draw(&s);
#endif

    while (1)
    {
      uint32_t now = Handset_GetTickMs();

      if (now != last_tick)
      {
        uint32_t n = now - last_tick;
        last_tick = now;

        if (n > 5U)
        {
          n = 5U;
        }

        while (n > 0U)
        {
          Handset_Key_Scan1ms();
#if (HANDSET_USE_JOY != 0)
          Handset_Joy_Update();
#endif
          Handset_EmergencyStop_Update();
          Handset_Panel_Control_Update();
          StatusView_Update1ms();
          Handset_FrameTx_Update();
          n--;
        }
      }
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 23)
  /* 与 15 相同（全初始化 + 画一页），但循环里**只读一次节拍**。
   * 不闪 → 说明"空转"无罪，差别在别处；
   * 闪   → 说明光是"在跑"就会触发，与业务代码无关。 */
  {
    StatusView_State_t s;

    StatusView_Start();

    Handset_Key_Init();
    Handset_EmergencyStop_Init();
    Handset_Lora_Init();
#if (HANDSET_USE_JOY != 0)
    Handset_Joy_Init();
#endif
    Handset_Panel_Control_Init();
    Handset_FrameTx_Init();

    s.mode      = 0U;
    s.terrain   = 0U;
    s.slot      = 0U;
    s.slot_num  = 2U;
    s.single    = 0U;
    s.estop     = 0U;
    s.link_ok   = 1U;
    s.frame_cnt = 0U;
    s.arm_pulse[0] = 1500U;
    s.arm_pulse[1] = 1500U;
    s.arm_pulse[2] = 1500U;
    s.arm_pulse[3] = 1500U;

    StatusView_Draw(&s);

    while (1)
    {
      volatile uint32_t t = Handset_GetTickMs();
      (void)t;
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 21)
  /* 复位计数器：把计数写在 .bss 之外的空闲 RAM（0x20004000），
   * 软件复位/看门狗复位都不会清它 → 真复位就 +1。
   * 画 N 条杠（N = 计数，最多 8 条）后跑正式主循环（关画屏），
   * 于是：屏在闪、杠数在涨 = 真复位；杠数不变 = 屏被刷花。 */
  {
    volatile uint32_t *p_cnt = (volatile uint32_t *)0x20004000U;
    volatile uint32_t *p_mag = (volatile uint32_t *)0x20004004U;
    uint8_t  n;
    int16_t  xx;
    int16_t  yy;

    if (*p_mag == 0xC0FFEE00U)
    {
      *p_cnt = *p_cnt + 1U;
    }
    else
    {
      *p_cnt = 1U;
      *p_mag = 0xC0FFEE00U;
    }

    StatusView_Start();

    n = (uint8_t)(*p_cnt);
    if (n > 8U)
    {
      n = 8U;
    }

    Oled_Clear();
    for (yy = 0; yy < (int16_t)(n * 8U); yy++)
    {
      for (xx = 0; xx < 128; xx++)
      {
        Oled_SetPixel(xx, yy, 1U);
      }
    }
    Oled_Flush();
    HAL_Delay(2000U);
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 20)
  /* ADC 启动后，只画"不读字库"的 5x7 小字（内置点阵）。
   * 有字 → 写屏没问题，坏的只是"读字库"；
   * 没字 → 连写屏都不行了。 */
  {
    static uint16_t raw[4] = {0U, 0U, 0U, 0U};

    StatusView_Start();

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)raw, 4U);

    if (hadc1.DMA_Handle != 0)
    {
      __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, (DMA_IT_TC | DMA_IT_HT));
    }

    Oled_Clear();
    Oled_Text5x7(0, 0,  "ABCDEFGHIJ");
    Oled_Text5x7(0, 12, "0123456789");
    Oled_Text5x7(0, 24, "OLED OK");
    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 19)
  /* 启动 ADC → 立刻停掉 → 再画字。
   * 有字 → 是"ADC 在跑"干扰了软件 SPI 读；没字 → ADC 初始化永久改坏了什么 */
  {
    static uint16_t raw[4] = {0U, 0U, 0U, 0U};

    StatusView_Start();

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)raw, 4U);
    HAL_Delay(5U);
    (void)HAL_ADC_Stop_DMA(&hadc1);

    Oled_Clear();
    Oled_SetEntireOn(0U);
    Oled_SetInvert(0U);

    Oled_DrawAscii(0,  0, (uint8_t)'0', 1U);
    Oled_DrawAscii(8,  0, (uint8_t)'1', 1U);
    Oled_DrawAscii(16, 0, (uint8_t)'2', 1U);
    Oled_DrawAscii(24, 0, (uint8_t)'3', 1U);
    Oled_Text5x7(0, 20, "ABCDEFGHIJ");
    Oled_TextGb(0,  40, (const uint8_t *)"\xB0\xA1", 1U);
    Oled_TextGb(20, 40, (const uint8_t *)"\xD6\xD0", 1U);

    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 18)
  /* 只启动 ADC+DMA（不标定、不延时），再画字。
   * 没字 → ADC/DMA 启动本身就破坏显示；有字 → 是那 200 ms 标定循环的锅 */
  {
    static uint16_t raw[4] = {0U, 0U, 0U, 0U};

    StatusView_Start();

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)raw, 4U);

    if (hadc1.DMA_Handle != 0)
    {
      __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, (DMA_IT_TC | DMA_IT_HT));
    }

    Oled_Clear();
    Oled_SetEntireOn(0U);
    Oled_SetInvert(0U);

    Oled_DrawAscii(0,  0, (uint8_t)'0', 1U);
    Oled_DrawAscii(8,  0, (uint8_t)'1', 1U);
    Oled_DrawAscii(16, 0, (uint8_t)'2', 1U);
    Oled_DrawAscii(24, 0, (uint8_t)'3', 1U);
    Oled_Text5x7(0, 20, "ABCDEFGHIJ");
    Oled_TextGb(0,  40, (const uint8_t *)"\xB0\xA1", 1U);
    Oled_TextGb(20, 40, (const uint8_t *)"\xD6\xD0", 1U);

    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 17)
  /* 只加"摇杆初始化"，再画同一套字体自检。
   * 出字 → 摇杆初始化无罪；没字 → 就是它把字库路径搞坏了 */
  {
    StatusView_Start();

    Handset_Joy_Init();

    Oled_Clear();
    Oled_SetEntireOn(0U);
    Oled_SetInvert(0U);

    Oled_DrawAscii(0,  0, (uint8_t)'0', 1U);
    Oled_DrawAscii(8,  0, (uint8_t)'1', 1U);
    Oled_DrawAscii(16, 0, (uint8_t)'2', 1U);
    Oled_DrawAscii(24, 0, (uint8_t)'3', 1U);
    Oled_DrawAscii(32, 0, (uint8_t)'4', 1U);
    Oled_Text5x7(0, 20, "ABCDEFGHIJ");
    Oled_TextGb(0,  40, (const uint8_t *)"\xB0\xA1", 1U);
    Oled_TextGb(20, 40, (const uint8_t *)"\xD6\xD0", 1U);
    Oled_TextGb(40, 40, (const uint8_t *)"\xCE\xC4", 1U);

    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 16)
  /* 字体自检：黑底 → 画 ASCII 数字 → 画一个汉字 → 停住。
   * 用来单独验证"字库芯片读取"这条路径。 */
  {
    StatusView_Start();

    Oled_Clear();
    Oled_SetEntireOn(0U);
    Oled_SetInvert(0U);

    /* ASCII 8x16：数字 0~9（逐字画） */
    Oled_DrawAscii(0,  0, (uint8_t)'0', 1U);
    Oled_DrawAscii(8,  0, (uint8_t)'1', 1U);
    Oled_DrawAscii(16, 0, (uint8_t)'2', 1U);
    Oled_DrawAscii(24, 0, (uint8_t)'3', 1U);
    Oled_DrawAscii(32, 0, (uint8_t)'4', 1U);
    Oled_DrawAscii(40, 0, (uint8_t)'5', 1U);
    Oled_DrawAscii(48, 0, (uint8_t)'6', 1U);
    Oled_DrawAscii(56, 0, (uint8_t)'7', 1U);
    Oled_DrawAscii(64, 0, (uint8_t)'8', 1U);
    Oled_DrawAscii(72, 0, (uint8_t)'9', 1U);

    /* 5x7 小字 */
    Oled_Text5x7(0, 20, "ABCDEFGHIJ");

    /* 汉字（GB2312）：啊 中 文 */
    Oled_TextGb(0,  40, (const uint8_t *)"\xB0\xA1", 1U);
    Oled_TextGb(20, 40, (const uint8_t *)"\xD6\xD0", 1U);
    Oled_TextGb(40, 40, (const uint8_t *)"\xCE\xC4", 1U);

    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 15)
  /* 跑完所有初始化，画一页就停住。
   * 能稳定显示 → 初始化全好，问题在**主循环**；
   * 还在闪     → 某个初始化在复位芯片。 */
  {
    StatusView_State_t s;

    StatusView_Start();

    Handset_Key_Init();
    Handset_EmergencyStop_Init();
    Handset_Lora_Init();
#if (HANDSET_USE_JOY != 0)
    Handset_Joy_Init();
#endif
    Handset_Panel_Control_Init();
    Handset_FrameTx_Init();

    s.mode      = 0U;
    s.terrain   = 0U;
    s.slot      = 0U;
    s.slot_num  = 2U;
    s.single    = 0U;
    s.estop     = 0U;
    s.link_ok   = 1U;
    s.frame_cnt = 0U;
    s.arm_pulse[0] = 1500U;
    s.arm_pulse[1] = 1500U;
    s.arm_pulse[2] = 1500U;
    s.arm_pulse[3] = 1500U;

    StatusView_Draw(&s);

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 13)
  /* 复位来源探针：读 RCC->CSR 的标志位，画成横杠后停住。
   *   1 条 = POR/PIN（上电或复位引脚）
   *   2 条 = SFT（软件复位）
   *   3 条 = IWDG（独立看门狗）
   *   4 条 = WWDG（窗口看门狗）
   *   5 条 = LPWR（低功耗）
   */
  {
    uint8_t  n = 0U;
    uint16_t k;
    int16_t  xx;
    int16_t  yy;
    uint32_t csr = RCC->CSR;

    /* 只显示"最要紧"的那一个原因，条数即含义：
     *   1 = POR（上电）      2 = PIN（复位脚 NRST）
     *   3 = IWDG（看门狗）   4 = SFT（软件复位）
     *   5 = WWDG             6 = LPWR
     * 注意顺序：POR 必须排在 PIN 前面。正常冷启动时 POR 和 PIN 都会置位，
     * 若 PIN 优先，正常上电也会显示 2 条，分不清是"上电"还是"被拉复位脚"。
     */
    if ((csr & RCC_CSR_IWDGRSTF) != 0U)
    {
      n = 3U;
    }
    else if ((csr & RCC_CSR_SFTRSTF) != 0U)
    {
      n = 4U;
    }
    else if ((csr & RCC_CSR_WWDGRSTF) != 0U)
    {
      n = 5U;
    }
    else if ((csr & RCC_CSR_LPWRRSTF) != 0U)
    {
      n = 6U;
    }
    else if ((csr & RCC_CSR_PORRSTF) != 0U)
    {
      n = 1U;
    }
    else if ((csr & RCC_CSR_PINRSTF) != 0U)
    {
      n = 2U;
    }
    else
    {
      n = 1U;
    }

    /* 清掉标志，方便下一次看 */
    RCC->CSR |= RCC_CSR_RMVF;

    StatusView_Start();

    Oled_Clear();
    for (k = 0U; k < (uint16_t)(n * 8U); k++)
    {
      for (xx = 0; xx < 128; xx++)
      {
        Oled_SetPixel(xx, (int16_t)k, 1U);
      }
    }
    Oled_Flush();

    (void)yy;

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 12)
  /* 把 Handset_Joy_Init 拆成 4 步，每步画一条杠，定位到底卡在哪一句 */
  {
    static uint16_t raw[4] = {0U, 0U, 0U, 0U};
    uint8_t  n;
    int16_t  xx;
    int16_t  yy;
    uint32_t i;

#define BAR(k)                                                        \
    do {                                                              \
      Oled_Clear();                                                   \
      for (yy = 0; yy < (int16_t)((k) * 8U); yy++)                    \
      {                                                               \
        for (xx = 0; xx < 128; xx++)                                  \
        {                                                             \
          Oled_SetPixel(xx, yy, 1U);                                  \
        }                                                             \
      }                                                               \
      Oled_Flush();                                                   \
      HAL_Delay(250U);                                                \
    } while (0)

    StatusView_Start();

    Handset_Key_Init();
    BAR(1);

    Handset_EmergencyStop_Init();
    BAR(2);

    Handset_Lora_Init();
    BAR(3);

    /* 先检查 ADC 句柄：DMA_Handle 为空时 HAL 会往地址 0 写 → 硬故障，
     * 表现就是"卡在这里"，所以用整屏白来报警。 */
    if ((hadc1.DMA_Handle == 0) || (hadc1.Instance == 0))
    {
      Oled_Fill(0xFFU);
      Oled_Flush();

      while (1)
      {
      }
    }

    /* 句柄正常：整屏画成"半白"（4 条），再开始 ADC */
    BAR(4);

    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)raw, 4U);
    BAR(5);

    if (hadc1.DMA_Handle != 0)
    {
      __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, (DMA_IT_TC | DMA_IT_HT));
    }
    BAR(6);

    HAL_Delay(5U);
    BAR(7);

    for (i = 0U; i < 200U; i++)
    {
      HAL_Delay(1U);
    }
    BAR(8);

    for (n = 0U; n < 1U; n++)
    {
      (void)n;
    }

#undef BAR

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 11)
  /* 与 10 相同，但**跳过 Handset_Joy_Init()**：
   * 若能画到 5 条 → 确认卡在摇杆初始化（ADC/DMA） */
  {
    uint8_t  n;
    int16_t  xx;
    int16_t  yy;

    StatusView_Start();

    for (n = 1U; n <= 5U; n++)
    {
      switch (n)
      {
        case 1U: Handset_Key_Init();           break;
        case 2U: Handset_EmergencyStop_Init(); break;
        case 3U: Handset_Lora_Init();          break;
        case 4U: Handset_Panel_Control_Init(); break;
        default: Handset_FrameTx_Init();       break;
      }

      Oled_Clear();
      for (yy = 0; yy < (int16_t)(n * 8U); yy++)
      {
        for (xx = 0; xx < 128; xx++)
        {
          Oled_SetPixel(xx, yy, 1U);
        }
      }
      Oled_Flush();
      HAL_Delay(300U);
    }

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 10)
  /* 进度条诊断：每完成一步初始化就多画一条横杠，最后停住。
   * 能稳定画到第 n 条 → 前 n 步都成功；若中途复位，屏幕上会反复停在前一步。 */
  {
    uint8_t  n;
    int16_t  xx;
    int16_t  yy;

    StatusView_Start();

    for (n = 1U; n <= 6U; n++)
    {
      switch (n)
      {
        case 1U: Handset_Key_Init();        break;
        case 2U: Handset_EmergencyStop_Init(); break;
        case 3U: Handset_Lora_Init();       break;
        case 4U: Handset_Joy_Init();        break;
        case 5U: Handset_Panel_Control_Init(); break;
        default: Handset_FrameTx_Init();    break;
      }

      /* 画 n 条横杠 */
      Oled_Clear();
      for (yy = 0; yy < (int16_t)(n * 8U); yy++)
      {
        for (xx = 0; xx < 128; xx++)
        {
          Oled_SetPixel(xx, yy, 1U);
        }
      }
      Oled_Flush();
      HAL_Delay(300U);
    }

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 9)
  /* StatusView_Start 之后画一屏固定内容就停住。
   * 用来判断：是"初始化+画屏"这一层有问题，还是后面的初始化/主循环把它搞崩。 */
  {
    StatusView_State_t s;

    StatusView_Start();

    s.mode      = 0U;
    s.terrain   = 0U;
    s.slot      = 0U;
    s.slot_num  = 2U;
    s.single    = 0U;
    s.estop     = 0U;
    s.link_ok   = 1U;
    s.frame_cnt = 0U;
    s.arm_pulse[0] = 1500U;
    s.arm_pulse[1] = 1500U;
    s.arm_pulse[2] = 1500U;
    s.arm_pulse[3] = 1500U;

    StatusView_Draw(&s);

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 4)
  /* 跑在"HAL_Init 之后、时钟配置之前"：仍是 8 MHz，但已经有 HAL/SysTick。
   * 用来把"HAL_Init"和"换主频"这两个因素分开。 */
  {
    volatile uint32_t dly;

    Oled_Pins_Init();

    for (dly = 0U; dly < 300000U; dly++)
    {
      __NOP();
    }

    Oled_Init();
    Oled_Fill(0xFFU);
    Oled_Flush();

    while (1)
    {
    }
  }
#endif

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

#if (HANDSET_OLED_FIRST_TEST == 5)
  /* 跑在 72 MHz，且**先等足 1 秒**再点屏：验证"上电等待不够"这个假设 */
  {
    HAL_Delay(1000U);

    Oled_Pins_Init();
    Oled_Init();
    Oled_Fill(0xFFU);
    Oled_Flush();

    while (1)
    {
    }
  }
#endif

#if (HANDSET_OLED_FIRST_TEST == 3)
  /* 跑在"时钟配置之后、外设初始化之前"（72 MHz 或 HSI 兜底后的频率）。
   * 判断：换到高主频后，OLED 还点不点得亮。 */
  {
    volatile uint32_t dly;

    Oled_Pins_Init();

    for (dly = 0U; dly < 2000000U; dly++)
    {
      __NOP();
    }

    Oled_Init();
    Oled_Fill(0xFFU);
    Oled_Flush();

    while (1)
    {
    }
  }
#endif

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();


  /* USER CODE BEGIN 2 */

#if (HANDSET_BRINGUP_BLINK != 0)
  /* 最小启动自检：只闪 PC13，不碰任何外设（用来分辨"没跑起来"和"屏没接对"） */
  Handset_Bringup_Blink();     /* 不返回 */
#endif

#if (HANDSET_USE_OLED != 0)
  /* 【必须最先做】MX_GPIO_Init() 把 PA4 / PB0 / PB11 都配成了推挽输出并拉低：
   *   PA4  = 字库的 FSO（模块的输出）→ MCU 输出拉低会和它直接对顶
   *   PB0  = 字库 CS2、PB11 = OLED CS1 → 同时拉低 = 两颗芯片一起被选中
   * 所以上电第一件事就是接管这批引脚：PA4 改回输入，两个片选释放。
   * 放在 Joy_Init 之前，避免那 200 ms 静置标定期间一直对拉。 */
  StatusView_Start();
#endif

#if (HANDSET_OLED_DEMO != 0)
  /* 状态页轮播演示：模拟按键，循环展示所有状态 */
  Handset_OledDemo_Run();      /* 不返回 */
#endif

#if (HANDSET_OLED_TEST != 0)
  /* 台架自检固件：只跑 OLED / 字库测试，不初始化手柄外设（免得抢同一批引脚） */
  Handset_OledTest_Run();      /* 不返回 */
#endif

#if (HANDSET_USE_KEY != 0)
  Handset_Key_Init();
#endif

#if (HANDSET_USE_OLED == 0)
  /* 纯 LED 版本：照原样初始化 10 颗灯 */
  Handset_Led_Init();
#endif

  /* 急停：PA8 双边沿中断 + 上拉（CubeMX 配的 RISING + NOPULL 在这里被纠正） */
  Handset_EmergencyStop_Init();

  /* LoRa：M0/M1 拉低进透传模式 */
  Handset_Lora_Init();

  /* 摇杆初始化：内部会阻塞约 200 ms 做静置校准 */
#if (HANDSET_USE_JOY != 0)
  Handset_Joy_Init();
#endif

  /* 面板状态清零 */
  Handset_Panel_Control_Init();

  /* B 线：状态→灯、状态→30 Hz 帧
   * OLED 版不初始化 LED：那批引脚已经被屏和字库占了（OLED 的初始化在前面 USER CODE 2 开头） */
#if (HANDSET_USE_OLED == 0)
  Handset_LedMap_Init();
#endif
#if (HANDSET_USE_FRAMETX != 0)
  Handset_FrameTx_Init();
#endif

#if (HANDSET_USE_OLED != 0)
  /* 【重新初始化一次】前面的按键/摇杆/急停/LoRa 初始化会动到同一批引脚，
   * 实测：不再初始化一次的话，后面画什么都出不来（屏一直黑）。
   * 这里把 OLED + 字库重新初始化并画首帧。 */
  StatusView_Start();
  StatusView_BootAnimation();
  StatusView_DrawNow();
#endif

#if (HANDSET_USE_LOG != 0)
  printf("\r\nhandset boot  proto V2.1 (16B, VER 0x03)\r\n");
#endif

  /* 看门狗最后启动：前面 Handset_Joy_Init() 会阻塞约 200 ms 做标定，
   * 先开狗会在标定期间被咬（复位）。 */
  Handset_Watchdog_Init();

  uint32_t last_tick = 0U;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    Handset_Watchdog_Feed();

    uint32_t now = Handset_GetTickMs();

    /* 把 1 ms 节拍补成实际的执行次数，避免主循环偶尔慢一拍丢键 */
    if (now != last_tick)
    {
      uint32_t n = now - last_tick;
      last_tick = now;

      /* 主循环若被长时间阻塞（如调试打印），补齐次数封顶，避免一口气推进太多拍 */
      if (n > 5U)
      {
        n = 5U;
      }

      while (n > 0U)
      {
#if (HANDSET_LOOP_STEP >= 1)
        Handset_Key_Scan1ms();
#endif
#if (HANDSET_LOOP_STEP >= 2)
        Handset_Joy_Update();
#endif
#if (HANDSET_LOOP_STEP >= 3)
        Handset_EmergencyStop_Update();
        Handset_Panel_Control_Update();
#endif
#if (HANDSET_LOOP_STEP >= 4)
        StatusView_Update1ms();
#endif
#if (HANDSET_LOOP_STEP >= 5)
        Handset_FrameTx_Update();
#endif
        n--;
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    /* 【兜底】HSE（外部 8 MHz 晶振）没起振：退回内部 HSI 按 64 MHz 跑。
     * 目的：晶振坏/没焊/被改坏的板子上程序也能继续跑，屏能亮、能继续排查；
     * 代价：主频 64 MHz 而非 72 MHz，串口/ADC 时钟由 HAL 按新 PCLK 重新算。
     * 2026-12-14：手柄板换过芯片后 OLED 不亮，怀疑晶振未起振，加这条兜底。 */
    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSEState            = RCC_HSE_OFF;
    RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI_DIV2;
    RCC_OscInitStruct.PLL.PLLMUL          = RCC_PLL_MUL16;   /* 8 MHz / 2 * 16 = 64 MHz */

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
      Error_Handler();
    }
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
