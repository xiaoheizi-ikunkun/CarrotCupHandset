/**
 * @file    lora.c
 * @brief   LoRa 透传模块驱动（M0/M1/AUX）。
 * @owner   硬件（B 线）
 *
 * 依据：《DX-LR32-433T22D 模组技术手册》V2.0、《串口 UART 应用指导》
 *       逐条页码见 lora.h 文件头。
 *
 * 数据流：
 *   frame_tx 组好 15 字节 -> Handset_Lora_Send() -> USART1 -> 模块 -> 空中
 *
 * ============ 三个设计选择，以及为什么 ============
 *
 * 【1】忙就丢，不等待
 *     主循环是 1 ms 节拍驱动的，任何一次阻塞都会让扫键、点灯、急停检测一起迟到。
 *     30 Hz 下一帧 33 ms 就到，丢一帧的代价远小于卡一次循环。
 *
 * 【2】丢帧会让接收端看到 seq 跳变
 *     frame_tx 每"发一次"就 seq+1（不管 LoRa 有没有送出去），
 *     所以丢帧在接收端表现为序号不连续——这正好可以用来观察链路质量。
 *
 * 【3】AUX 每帧只采样 1 次（不是连续 2 次）
 *     最初写成"连续 2 次读到高才算就绪"，但那两次采样相隔 33 ms，
 *     一旦 AUX 抖一下就要连丢 2 帧（66 ms），代价反而更大。
 *     AUX 本身是模块的稳定输出，单次采样足够。
 *
 * ============ 与"急停插帧"的关系（重要） ============
 *   急停那一帧如果正好赶上模块忙，会被丢弃。
 *   但急停是【锁存】的：btn_high.bit1 会一直保持 1，
 *   之后每一帧都带着它，所以最坏情况只是延迟 33 ms，不会丢事件。
 */
#include "lora.h"

#include "main.h"

#include "config.h"
#include "tick.h"
#include "usart.h"

/* ---------- 板级引脚（引脚总表 v1.2） ---------- */
#define HANDSET_LORA_M0_PORT        GPIOA
#define HANDSET_LORA_M0_PIN         GPIO_PIN_11
#define HANDSET_LORA_M1_PORT        GPIOA
#define HANDSET_LORA_M1_PIN         GPIO_PIN_12
#define HANDSET_LORA_AUX_PORT       GPIOB
#define HANDSET_LORA_AUX_PIN        GPIO_PIN_10

/** 台架调试旁路：没接模块时 AUX 会被内部上拉拉高 -> 永远判忙 -> 一帧都不发，
 *  台架上会误以为"固件没跑"。设为 1 可跳过 AUX 判断（只看预热期）。
 *  上板必须为 0。 */
#ifndef HANDSET_LORA_BYPASS_AUX
#define HANDSET_LORA_BYPASS_AUX     0
#endif

/** 上电后多久内认为"模块还没起来"，这段时间一律判忙【待实测调整】 */
#define LORA_WARMUP_MS          300U

/** 发送超时（ms）：15 字节 @115200 约 1.3 ms，给 3 ms */
#define LORA_UART_TIMEOUT_MS    3U

static uint8_t  s_warmed;
static uint32_t s_boot_ms;
static uint32_t s_drop_count;

void Handset_Lora_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    /* 【手册 p11 §2.3.4】M0/M1 的含义取决于模块的 AT+SWITCH：
     *   SWITCH=0（出厂默认）：M0/M1 是【模块的输出脚】，默认输出低；
     *                         MCU 也输出低，两个低电平相连，无电流、安全。
     *   SWITCH=1：           M0/M1 变【输入且内部弱上拉】，
     *                         悬空会被拉高 -> M0=1,M1=1 = 休眠，链路直接死。
     *                         必须由 MCU 明确拉低 = 高时效模式。
     * 因此：一律配成【推挽输出低】，两种设置下都正确，且不怕不知道电控设的是哪个。 */
    gpio.Pin   = HANDSET_LORA_M0_PIN | HANDSET_LORA_M1_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HANDSET_LORA_M0_PORT, &gpio);

    HAL_GPIO_WritePin(HANDSET_LORA_M0_PORT, HANDSET_LORA_M0_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(HANDSET_LORA_M1_PORT, HANDSET_LORA_M1_PIN, GPIO_PIN_RESET);

    s_warmed     = 0U;
    s_drop_count = 0U;
    s_boot_ms    = Handset_GetTickMs();
}

uint8_t Handset_Lora_IsWarmingUp(void)
{
    /* 预热期：模块还没起来。这段时间"链路断"是正常现象，
     * 界面应显示"未知"而不是"断"，否则每次上电都像故障。 */
    return ((s_warmed == 0U) &&
            ((Handset_GetTickMs() - s_boot_ms) < LORA_WARMUP_MS)) ? 1U : 0U;
}

uint8_t Handset_Lora_IsReady(void)
{
    /* 1. 预热期：模块还没起来，直接判忙 */
    if (s_warmed == 0U)
    {
        if ((Handset_GetTickMs() - s_boot_ms) < LORA_WARMUP_MS)
        {
            return 0U;
        }

        s_warmed = 1U;
    }

#if HANDSET_LORA_BYPASS_AUX
    /* 台架调试：不看 AUX，直接放行 */
    return 1U;
#else
    /* 2. AUX 电平【手册 p10 表6】
     *      高 = 发送中 / 接收中 / 切换中 -> 忙
     *      低 = 发送完成 / 接收完成 / 切换完成 -> 空闲
     *    注意：模块收到数据时会提前 2~3 ms 拉高 AUX。 */
    return (HAL_GPIO_ReadPin(HANDSET_LORA_AUX_PORT, HANDSET_LORA_AUX_PIN) == GPIO_PIN_RESET) ? 1U : 0U;
#endif
}

uint8_t Handset_Lora_Send(const uint8_t *buf, uint16_t len)
{
    if ((buf == 0) || (len == 0U))
    {
        return 0U;
    }

    if (Handset_Lora_IsReady() == 0U)
    {
        /* 预热期丢的不算"链路丢包"，免得调试时被误判 */
        if (s_warmed != 0U)
        {
            s_drop_count++;
        }

        return 0U;
    }

    if (HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, LORA_UART_TIMEOUT_MS) != HAL_OK)
    {
        s_drop_count++;
        return 0U;
    }

    return 1U;
}

uint32_t Handset_Lora_GetDropCount(void)
{
    return s_drop_count;
}
