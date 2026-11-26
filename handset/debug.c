/**
 * @file    debug.c
 * @brief   printf 重定向到 USART2（PA2/PA3，115200）。
 * @owner   电控B
 *
 * printf 最终调用 _write，一次给一整串字符；这里一次 HAL 发送完，
 * 不逐字符发（逐字符每条 printf 要调用 8~20 次 HAL，慢且容易被中断切碎）。
 */

#include "main.h"

extern UART_HandleTypeDef huart2;

/**
 * @brief newlib 的底层输出
 * @param file 文件描述符（未用）
 * @param ptr  数据
 * @param len  长度
 * @return 实际写入长度
 * @note  阻塞发送；115200 下 20 字符约 1.7 ms
 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)ptr, (uint16_t)len, 100U);

    return len;
}
