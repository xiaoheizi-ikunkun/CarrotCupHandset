/**
 * @file    key.h
 * @brief   4x4 按键矩阵：扫描、消抖、事件队列。
 * @owner   电控B
 */

#ifndef HANDSET_KEY_H
#define HANDSET_KEY_H

#include <stdint.h>

/** 初始化行线（开漏输出，空闲释放） */
extern volatile uint8_t g_key_debug_last;
extern volatile uint16_t g_key_debug_bits;

void Handset_Key_Init(void);

/** 1 ms 调一次：扫描 + 消抖 + 产生按键事件 */
void Handset_Key_Scan1ms(void);

/**
 * @brief 取一个按键事件
 * @param kid  键号
 * @param down 1 = 按下，0 = 松开
 * @return 1 = 取到，0 = 队列空
 */
uint8_t Handset_Key_PopEvent(uint8_t *kid, uint8_t *down);

/** 查询某个键当前是否按下（旋转键"按住持续"用这个，事件队列只有边沿） */
uint8_t Handset_Key_IsDown(uint8_t kid);

#endif /* HANDSET_KEY_H */
