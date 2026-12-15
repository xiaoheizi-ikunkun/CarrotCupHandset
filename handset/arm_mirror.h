/**
 * @file    arm_mirror.h
 * @brief   机械臂脉宽"本地镜像"：按主控同样的解算规则与分段表，推算 4 个关节脉宽
 * @owner   B 线
 *
 * 【只用于显示】镜像值不回传、不参与控制，绝不要拿它去驱动任何东西。
 *
 * 数据来源：主控仓库 b-branch-v2 分支 application/app_arm.c（2026-12-10 抄录）
 *   - 摇杆积分：ARM_JOG_STEP_COARSE/FINE、s_jog_direction、限位表
 *   - 动作分段表：13 张（其它态/收纳态/槽位态 → 目标姿态）
 *   - 姿态推进：按"刚走完的动作"推断，只动夹具的动作不改姿态
 *
 * 已知误差：
 *   1. 两侧 10 ms 节拍各自抖动，长时间会慢漂；
 *   2. 主控收到急停/释力/模式切换时本镜像不知道（可调 ArmMirror_Resync 手动回 1500）。
 */

#ifndef HANDSET_ARM_MIRROR_H
#define HANDSET_ARM_MIRROR_H

#include <stdint.h>

/** 关节编号，与主控 ArmJoint_t 一致 */
#define ARM_MIRROR_BASE      0U  /**< J1 底座 */
#define ARM_MIRROR_ARM1      1U  /**< J2 下臂 */
#define ARM_MIRROR_ARM2      2U  /**< J3 上臂 */
#define ARM_MIRROR_GRIP      3U  /**< J4 夹具 */
#define ARM_MIRROR_JOINT_NUM 4U

/** 单控"无"（默认模式：上下=高度、左右=夹爪） */
#define ARM_MIRROR_SINGLE_NONE  ARM_MIRROR_JOINT_NUM

/** 复位：四个关节回到 1500，姿态置"其它"，动作清空 */
void ArmMirror_Reset(void);

/**
 * @brief 告诉镜像当前模式（只有 2 比赛手动 / 3 臂调试 才响应动作键，与主控一致）
 */
void ArmMirror_SetMode(uint8_t mode);

/**
 * @brief 处理按键（按下沿生效）
 * @param btn_low  本帧低 8 键（bit0 夹取预备 / bit1 收纳 / bit2 安全位 / bit3 槽位）
 * @param btn_high 本帧高 8 键（bit2~4 单控1~3 / bit5 退出 / bit6 选槽位 / bit7 松爪）
 */
void ArmMirror_HandleButtons(uint8_t btn_low, uint8_t btn_high);

/** 同步当前槽位（0 起，与 g_handset_state.slot 一致） */
void ArmMirror_SetSlot(uint8_t slot);

/**
 * @brief 10 ms 推进一次（必须严格 10 ms 调用一次，与主控节拍一致）
 * @param up_down    右杆上下 vx2（-100~100，就是发出去的那个值）
 * @param left_right 右杆左右 vy2（-100~100）
 * @param fine       1 = 精细（btn_high bit0）
 * @note 动作执行中不响应摇杆（与主控一致）
 */
void ArmMirror_Update10ms(int8_t up_down, int8_t left_right, uint8_t fine);

/** 当前单控关节（0~3，或 ARM_MIRROR_SINGLE_NONE） */
uint8_t ArmMirror_GetSingle(void);

/** 是否正在执行动作 */
uint8_t ArmMirror_IsBusy(void);

/** 当前动作（0 空闲 / 1 夹取预备 / 2 安全位 / 3 收纳 / 4 槽位 / 5 松爪） */
uint8_t ArmMirror_GetAction(void);
/** 当前动作走到第几段（1 起；空闲 0） */
uint8_t ArmMirror_GetStage(void);
/** 当前动作总段数（空闲 0） */
uint8_t ArmMirror_GetStageCount(void);

/** 取某关节的估算脉宽 */
uint16_t ArmMirror_GetPulse(uint8_t joint);

#endif /* HANDSET_ARM_MIRROR_H */
