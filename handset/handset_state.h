/**
 * @file    handset_state.h
 * @brief   A 侧（输入侧）算出来的遥控状态，B 侧（输出侧）只读。
 * @owner   电控B
 *
 * 划分：
 *   A 侧：joy.c（双摇杆）、panel_control.c（候选槽/槽位/动作键/单控）、emergency_stop.c（急停）
 *   B 侧：led_map.c（状态→灯）、frame_tx.c（组帧+30Hz发送）
 * 本文件是两边唯一的接口。
 *
 * 【2026-12-02 协议 V2.1】相对 V2.0 的变化（帧格式没变）：
 *   1. btn_low.bit3 由「循环切换槽位」改成「移动到槽位」（只移不动索引）
 *   2. btn_high.bit6 = 选下一个槽位（只切索引，不动）
 *   3. btn_high.bit7 = 快速松爪
 *   4. 字段 level 改名 slot（协议 §一 偏移 13），语义不变：槽位索引 0 起
 */

#ifndef HANDSET_STATE_H
#define HANDSET_STATE_H

#include <stdint.h>

/* ===== btn_low 的位（协议 V2.1 §三） ===== */
#define HANDSET_BUTTON_LOW_ARM_PICKUP         0x01U   /**< bit0 夹取预备（先安全位→伸臂态） */
#define HANDSET_BUTTON_LOW_ARM_STOW           0x02U   /**< bit1 收纳（任意态→收纳位） */
#define HANDSET_BUTTON_LOW_ARM_SAFE           0x04U   /**< bit2 安全位（任意态→垂直安全位） */
#define HANDSET_BUTTON_LOW_SLOT_MOVE          0x08U   /**< bit3 移动到槽位（只移动，不切换） */
#define HANDSET_BUTTON_LOW_ROTATE_FAST_LEFT   0x10U   /**< bit4 快左（按住） */
#define HANDSET_BUTTON_LOW_ROTATE_FAST_RIGHT  0x20U   /**< bit5 快右（按住） */
#define HANDSET_BUTTON_LOW_ROTATE_SLOW_LEFT   0x40U   /**< bit6 精左（按住） */
#define HANDSET_BUTTON_LOW_ROTATE_SLOW_RIGHT  0x80U   /**< bit7 精右（按住） */

/* ===== btn_high 的位（协议 V2.1 §四） ===== */
#define HANDSET_BUTTON_HIGH_FINE              0x01U   /**< bit0 精细/修正：按住=1 */
#define HANDSET_BUTTON_HIGH_EMERGENCY         0x02U   /**< bit1 急停：锁存，每帧持续上报 */
#define HANDSET_BUTTON_HIGH_SINGLE_1          0x04U   /**< bit2 单控 1 号（底座 J1） */
#define HANDSET_BUTTON_HIGH_SINGLE_2          0x08U   /**< bit3 单控 2 号（下臂 J2） */
#define HANDSET_BUTTON_HIGH_SINGLE_3          0x10U   /**< bit4 单控 3 号（上臂 J3） */
#define HANDSET_BUTTON_HIGH_SINGLE_EXIT       0x20U   /**< bit5 退出单控（按下那一帧为 1） */
#define HANDSET_BUTTON_HIGH_SLOT_NEXT         0x40U   /**< bit6 选下一个槽位（只切索引） */
#define HANDSET_BUTTON_HIGH_GRIP_RELEASE      0x80U   /**< bit7 快速松爪（夹具开到全开位） */

/** 三个单控位的掩码（每帧全量刷新用） */
#define HANDSET_BUTTON_HIGH_SINGLE_MASK       ((uint8_t)(HANDSET_BUTTON_HIGH_SINGLE_1 | \
                                                         HANDSET_BUTTON_HIGH_SINGLE_2 | \
                                                         HANDSET_BUTTON_HIGH_SINGLE_3))

/** 一帧要发的全部内容（对应协议 V2.1 偏移 5~13） */
typedef struct
{
    int8_t  vx;         /**< 偏移 5：左杆前后，-100~100，+ 为前 */
    int8_t  vy;         /**< 偏移 6：左杆左右，-100~100，+ 为左 */
    int8_t  vx2;        /**< 偏移 7：右杆上下，+ 为高度上升（默认）/ 脉宽增大（单控） */
    int8_t  vy2;        /**< 偏移 8：右杆左右，+ 为夹爪闭合（仅默认模式） */
    uint8_t btn_low;    /**< 偏移 9：动作/旋转键位图 */
    uint8_t mode;       /**< 偏移 11：已生效模式 0~4 */
    uint8_t terrain;    /**< 偏移 12：已生效地形 0~1 */
    uint8_t slot;       /**< 偏移 13：槽位索引，0 起 */
} HandsetState_t;

/* 注意：这里**没有** btn_high。
 * btn_high 是"派生数据"（面板位 + 急停 + 退出脉冲），统一由 frame_tx.c 在组帧时合成，
 * 避免多个模块对同一个字节做读-改-写（2026-12-03 重构，修急停位竞态）。
 *   - 面板位：Handset_Panel_GetHighMask()（panel_control.c）
 *   - 急停位：Handset_State_IsEstop()（本文件，中断里写、主循环读）
 *   - 退出脉冲：Handset_State_TakeExitPulse()（本文件）
 */

/** A 侧写，B 侧读 */
extern HandsetState_t g_handset_state;

/** 候选槽里是否有未提交的改动（B 侧据此决定灯快闪还是常亮） */
uint8_t Handset_State_IsCandidate(void);

/* ============ 急停锁存（单一写者） ============
 * 只有 emergency_stop.c 调 SetEstop()，而且可以在 EXTI 中断里调；
 * 其它模块（frame_tx / led_map）只用 IsEstop() 读。
 * 单字节写在 Cortex-M3 上是原子的，因此不需要临界区。
 */
void    Handset_State_SetEstop(uint8_t on);
uint8_t Handset_State_IsEstop(void);

/* ============ 单控「退出」一次性脉冲 ============
 * 协议 V2.1 §四 bit5：「退出单控」在按下的那一帧为 1。
 * 谁按的（panel_control）只管 Request；谁发帧（frame_tx）只管 Take，
 * 取走即清，保证不会连发两帧。
 */
void    Handset_State_RequestExitPulse(void);
uint8_t Handset_State_TakeExitPulse(void);

/** 上次请求退出脉冲的时刻（ms） */
uint32_t Handset_State_GetExitTick(void);

#endif /* HANDSET_STATE_H */
