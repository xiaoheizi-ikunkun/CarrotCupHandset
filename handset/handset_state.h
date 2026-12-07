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

/* ===== btn_low 的位（协议 V1.7 §4.2） ===== */
#define HANDSET_BUTTON_LOW_ARM_READY          0x01U   /**< bit0 A 伸臂 */
#define HANDSET_BUTTON_LOW_ARM_PICK           0x02U   /**< bit1 B 夹紧 */
#define HANDSET_BUTTON_LOW_ARM_HOME           0x04U   /**< bit2 C 收回 */
#define HANDSET_BUTTON_LOW_ARM_PLACE          0x08U   /**< bit3 D 放置 */
#define HANDSET_BUTTON_LOW_ROTATE_FAST_LEFT   0x10U   /**< bit4 快左（按住） */
#define HANDSET_BUTTON_LOW_ROTATE_FAST_RIGHT  0x20U   /**< bit5 快右（按住） */
#define HANDSET_BUTTON_LOW_ROTATE_SLOW_LEFT   0x40U   /**< bit6 精左（按住） */
#define HANDSET_BUTTON_LOW_ROTATE_SLOW_RIGHT  0x80U   /**< bit7 精右（按住） */

/* ===== btn_high 的位（协议 V1.7 §4.3） ===== */
#define HANDSET_BUTTON_HIGH_FINE              0x01U   /**< bit0 精细/修正：按住=1，主控判上升沿切换 */
#define HANDSET_BUTTON_HIGH_EMERGENCY         0x02U   /**< bit1 急停：按下即置 1 */
#define HANDSET_BUTTON_HIGH_SLOT_NEXT         0x08U   /**< bit3 选下一个槽位：按住=1，主控判上升沿 */
/* bit2~7 保留，固定发 0 */

/** 一帧要发的全部内容（对应协议 V1.7 偏移 5~12） */
typedef struct
{
    int8_t  vx;         /**< -100~100，+ 为前 */
    int8_t  vy;         /**< -100~100，+ 为左 */
    uint8_t btn_low;    /**< 动作/旋转键，位见 HANDSET_BUTTON_LOW_xxx */
    uint8_t btn_high;   /**< bit0 精细/修正，bit1 急停，bit2~7 固定 0 */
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
