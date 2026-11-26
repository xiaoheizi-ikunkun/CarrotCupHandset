/**
 * @file    handset_state.h
 * @brief   A 侧（输入侧）算出来的遥控状态，B 侧（输出侧）只读。
 * @owner   电控B
 *
 * 划分：
 *   A 侧：joy.c（摇杆）、ui.c（候选槽/载荷/动作键）、estop.c（急停）
 *   B 侧：led_map.c（状态→灯）、frame_tx.c（组帧+30Hz发送）
 * 本文件是两边唯一的接口，定稿后不再改动。
 */

#ifndef HANDSET_STATE_H
#define HANDSET_STATE_H

#include <stdint.h>

/** 一帧要发的全部内容（对应协议 V1.7 偏移 5~12） */
typedef struct
{
    int8_t  vx;         /**< -100~100，+ 为前 */
    int8_t  vy;         /**< -100~100，+ 为左 */
    uint8_t btn_low;    /**< 动作/旋转键，位定义见 config.h */
    uint8_t btn_high;   /**< bit1 = 急停，其余 0 */
    uint8_t mode;       /**< 已生效模式 0~4 */
    uint8_t terrain;    /**< 已生效地形 0 平路 / 1 颠簸 */
    uint8_t level;      /**< 已生效高度 0~4 */
    uint8_t load;       /**< 0 空载 / 1 携块 */
} HandsetState_t;

/** A 侧写，B 侧读 */
extern HandsetState_t g_handset_state;

/** 候选槽里是否有未提交的改动（B 侧据此决定灯快闪还是常亮） */
uint8_t Handset_State_IsCandidate(void);

#endif /* HANDSET_STATE_H */
