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
#include "oled_test.h"
#include "oled_demo.h"
#include "status_view.h"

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

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */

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

  Handset_Key_Init();

#if (HANDSET_USE_OLED == 0)
  /* 纯 LED 版本：照原样初始化 10 颗灯 */
  Handset_Led_Init();
#endif

  /* 急停：PA8 双边沿中断 + 上拉（CubeMX 配的 RISING + NOPULL 在这里被纠正） */
  Handset_EmergencyStop_Init();

  /* LoRa：M0/M1 拉低进透传模式 */
  Handset_Lora_Init();

  /* 摇杆初始化：内部会阻塞约 200 ms 做静置校准 */
  Handset_Joy_Init();

  /* 面板状态清零 */
  Handset_Panel_Control_Init();

  /* B 线：状态→灯、状态→30 Hz 帧
   * OLED 版不初始化 LED：那批引脚已经被屏和字库占了（OLED 的初始化在前面 USER CODE 2 开头） */
#if (HANDSET_USE_OLED == 0)
  Handset_LedMap_Init();
#endif
  Handset_FrameTx_Init();

  printf("\r\nhandset boot  proto V2.1 (16B, VER 0x03)\r\n");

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
        Handset_Key_Scan1ms();
#if (HANDSET_USE_OLED == 0)
        Handset_Led_Tick1ms_Update();
#endif
        Handset_Joy_Update();
        Handset_EmergencyStop_Update();
        Handset_Panel_Control_Update();
#if (HANDSET_USE_OLED != 0)
        StatusView_Update1ms();
#else
        Handset_LedMap_Update();
#endif
        Handset_FrameTx_Update();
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
    Error_Handler();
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
