/**
 * @file    arm_mirror.c
 * @brief   机械臂脉宽本地镜像（含动作分段表回放，只用于显示）
 * @owner   B 线
 *
 * 【只用于显示】不回传、不控制。
 *
 * 分段表与姿态推进全部抄自主控 b-branch-v2: application/app_arm.c
 * 段内 pulse = 0 表示"本段不动这个关节"。
 */

#include "arm_mirror.h"

#include "main.h"

#define ARM_MIRROR_HOME          1500U

#define ARM_JOG_STEP_COARSE      3
#define ARM_JOG_STEP_FINE        2
#define ARM_JOG_GRIP_SCALE       3

/** 主控动作键只在"比赛手动"和"臂调试"下生效 */
#define ARM_MIRROR_MODE_COMP_MANUAL  2U
#define ARM_MIRROR_MODE_ARM_DEBUG    3U

/* ---------------- 姿态与动作（与主控枚举同序） ---------------- */
typedef enum
{
    POSE_OTHER = 0,
    POSE_STOW,
    POSE_SAFE,
    POSE_EXTENDED,
    POSE_SLOT
} MirrorPose_t;

typedef enum
{
    ACT_FREE = 0,
    ACT_PREPARE,
    ACT_SAFE,
    ACT_STOW,
    ACT_SLOT,
    ACT_GRIP_OPEN
} MirrorAct_t;

typedef struct
{
    uint16_t pulse[ARM_MIRROR_JOINT_NUM];
    uint16_t time_ms;
} MirrorSeg_t;

typedef struct
{
    const MirrorSeg_t *seg;
    uint8_t            n;
} MirrorPlan_t;

/* ===================== 摇杆积分常量 ===================== */
static const uint16_t s_pulse_min[ARM_MIRROR_JOINT_NUM] = { 750U,  830U,  700U, 1300U };
static const uint16_t s_pulse_max[ARM_MIRROR_JOINT_NUM] = { 2200U, 2150U, 2150U, 1900U };
static const int8_t   s_jog_dir[ARM_MIRROR_JOINT_NUM]   = { 1, -1, -1, -1 };

/* ===================== 分段表（抄自主控 app_arm.c） ===================== */

/* 夹取预备（从其它态） */
static const MirrorSeg_t s_plan_other_to_extend[6] =
{
    { { 0U,    0U,    0U,    1900U }, 550U },
    { { 0U,    0U,    1000U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    0U    }, 700U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    2050U, 0U,    0U    }, 700U }
};

/* 夹取预备（从收纳态） */
static const MirrorSeg_t s_plan_stow_to_extend[7] =
{
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    1500U }, 700U },
    { { 0U,    0U,    1150U, 0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    2050U, 0U,    0U    }, 700U },
    { { 0U,    0U,    1000U, 0U    }, 550U }
};

/* 安全位（从伸臂态） */
static const MirrorSeg_t s_plan_extended_to_safe[4] =
{
    { { 0U,    0U,    1050U, 0U }, 550U },
    { { 0U,    1400U, 0U,    0U }, 700U },
    { { 1500U, 0U,    0U,    0U }, 550U },
    { { 1500U, 0U,    0U,    0U }, 550U }
};

/* 安全位（从其它态） */
static const MirrorSeg_t s_plan_other_to_safe[5] =
{
    { { 0U,    0U,    0U,    1500U }, 550U },
    { { 0U,    0U,    1050U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    0U    }, 700U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U }
};

/* 安全位（从收纳态） */
static const MirrorSeg_t s_plan_stow_to_safe[5] =
{
    { { 0U,    0U,    1700U, 0U }, 550U },
    { { 0U,    1400U, 0U,    0U }, 700U },
    { { 0U,    0U,    1150U, 0U }, 550U },
    { { 1500U, 0U,    0U,    0U }, 550U },
    { { 1500U, 0U,    0U,    0U }, 550U }
};

/* 收纳（从其它态） */
static const MirrorSeg_t s_plan_other_to_stow[8] =
{
    { { 0U,    0U,    0U,    1500U }, 550U },
    { { 0U,    0U,    1050U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    845U,  0U,    1500U }, 550U },
    { { 0U,    0U,    2100U, 0U    }, 550U }
};

/* 槽位态 → 安全位 */
static const MirrorSeg_t s_plan_slot_to_safe[4] =
{
    { { 0U,    1400U, 0U, 0U }, 550U },
    { { 0U,    0U,    1050U, 0U }, 550U },
    { { 0U,    1400U, 0U, 0U }, 550U },
    { { 1500U, 0U,    0U, 0U }, 300U }
};

/* 安全位 → 槽位 1 */
static const MirrorSeg_t s_plan_safe_to_slot_1[5] =
{
    { { 0U,    1450U, 0U,    0U    }, 550U },
    { { 0U,    0U,    1710U, 0U    }, 550U },
    { { 0U,    1600U, 0U,    0U    }, 550U },
    { { 1625U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    0U,    1850U }, 550U }
};

/* 安全位 → 槽位 2 */
static const MirrorSeg_t s_plan_safe_to_slot_2[5] =
{
    { { 0U,    1450U, 0U,    0U    }, 550U },
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    1610U, 0U,    0U    }, 550U },
    { { 1350U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    0U,    1850U }, 550U }
};

/* 其它态 → 槽位 1 */
static const MirrorSeg_t s_plan_other_to_slot_1[10] =
{
    { { 0U,    0U,    0U,    1500U }, 550U },
    { { 0U,    0U,    1050U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    0U    }, 700U },
    { { 0U,    1450U, 0U,    0U    }, 550U },
    { { 0U,    0U,    1710U, 0U    }, 550U },
    { { 0U,    1600U, 0U,    0U    }, 550U },
    { { 1625U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    0U,    1850U }, 550U }
};

/* 其它态 → 槽位 2 */
static const MirrorSeg_t s_plan_other_to_slot_2[10] =
{
    { { 0U,    0U,    0U,    1500U }, 550U },
    { { 0U,    0U,    1050U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    0U    }, 700U },
    { { 0U,    1450U, 0U,    0U    }, 550U },
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    1610U, 0U,    0U    }, 550U },
    { { 1350U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    0U,    1850U }, 550U }
};

/* 收纳态 → 槽位 1 */
static const MirrorSeg_t s_plan_stow_to_slot_1[10] =
{
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    1500U }, 700U },
    { { 0U,    0U,    1150U, 0U    }, 550U },
    { { 0U,    1450U, 0U,    0U    }, 550U },
    { { 0U,    0U,    1710U, 0U    }, 550U },
    { { 0U,    1600U, 0U,    0U    }, 550U },
    { { 1625U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    0U,    1850U }, 550U }
};

/* 收纳态 → 槽位 2 */
static const MirrorSeg_t s_plan_stow_to_slot_2[10] =
{
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    1400U, 0U,    1500U }, 700U },
    { { 0U,    0U,    1150U, 0U    }, 550U },
    { { 0U,    1450U, 0U,    0U    }, 550U },
    { { 0U,    0U,    1700U, 0U    }, 550U },
    { { 0U,    1610U, 0U,    0U    }, 550U },
    { { 1350U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 1500U, 0U,    0U,    0U    }, 550U },
    { { 0U,    0U,    0U,    1850U }, 550U }
};

/* 张开夹爪 */
static const MirrorSeg_t s_plan_grip_open[1] =
{
    { { 0U, 0U, 0U, 1900U }, 400U }
};

/* ===================== 运行状态 ===================== */
static const MirrorPlan_t plan_other_to_extend  = { s_plan_other_to_extend,  6U };
static const MirrorPlan_t plan_stow_to_extend   = { s_plan_stow_to_extend,   7U };
static const MirrorPlan_t plan_extended_to_safe = { s_plan_extended_to_safe, 4U };
static const MirrorPlan_t plan_other_to_safe    = { s_plan_other_to_safe,    5U };
static const MirrorPlan_t plan_stow_to_safe     = { s_plan_stow_to_safe,     5U };
static const MirrorPlan_t plan_slot_to_safe     = { s_plan_slot_to_safe,     4U };
static const MirrorPlan_t plan_other_to_stow    = { s_plan_other_to_stow,    8U };
static const MirrorPlan_t plan_other_to_slot_1  = { s_plan_other_to_slot_1, 10U };
static const MirrorPlan_t plan_other_to_slot_2  = { s_plan_other_to_slot_2, 10U };
static const MirrorPlan_t plan_safe_to_slot_1   = { s_plan_safe_to_slot_1,   5U };
static const MirrorPlan_t plan_safe_to_slot_2   = { s_plan_safe_to_slot_2,   5U };
static const MirrorPlan_t plan_stow_to_slot_1   = { s_plan_stow_to_slot_1,  10U };
static const MirrorPlan_t plan_stow_to_slot_2   = { s_plan_stow_to_slot_2,  10U };
static const MirrorPlan_t plan_grip_open        = { s_plan_grip_open,        1U };

static uint16_t          s_pulse[ARM_MIRROR_JOINT_NUM];
static int16_t           s_acc_ud;
static int16_t           s_acc_lr;
static uint8_t           s_single;
static uint8_t           s_prev_low;
static uint8_t           s_prev_high;

static uint8_t           s_pose;
static uint8_t           s_action;
static const MirrorPlan_t *s_plan;
static uint8_t           s_step;
static uint16_t          s_seg_ticks;
static uint8_t           s_slot;        /**< 与主控一致：0 起 */
static uint8_t           s_mode;

/* ===================== 内部函数 ===================== */

static void ArmMirror_ApplySeg(const MirrorSeg_t *seg)
{
    uint8_t j;

    for (j = 0U; j < ARM_MIRROR_JOINT_NUM; j++)
    {
        if (seg->pulse[j] != 0U)      /* 0 = 本段不动这个关节 */
        {
            s_pulse[j] = seg->pulse[j];
        }
    }
}

static const MirrorPlan_t *ArmMirror_Resolve(uint8_t act, uint8_t pose)
{
    switch (act)
    {
        case ACT_PREPARE:
            return (pose == POSE_STOW) ? &plan_stow_to_extend : &plan_other_to_extend;

        case ACT_SAFE:
            if (pose == POSE_STOW)
            {
                return &plan_stow_to_safe;
            }
            if (pose == POSE_SLOT)
            {
                return &plan_slot_to_safe;
            }
            if (pose == POSE_EXTENDED)
            {
                return &plan_extended_to_safe;
            }
            return &plan_other_to_safe;

        case ACT_SLOT:
            if (pose == POSE_SAFE)
            {
                return (s_slot >= 1U) ? &plan_safe_to_slot_2 : &plan_safe_to_slot_1;
            }
            if (pose == POSE_STOW)
            {
                return (s_slot >= 1U) ? &plan_stow_to_slot_2 : &plan_stow_to_slot_1;
            }
            if (pose == POSE_OTHER)
            {
                return (s_slot >= 1U) ? &plan_other_to_slot_2 : &plan_other_to_slot_1;
            }
            return 0;

        case ACT_STOW:
            return (pose == POSE_STOW) ? 0 : &plan_other_to_stow;

        case ACT_GRIP_OPEN:
            return &plan_grip_open;

        default:
            return 0;
    }
}

static void ArmMirror_StartAction(uint8_t act)
{
    const MirrorPlan_t *plan;

    if (s_action != ACT_FREE)
    {
        return;                 /* 动作中忽略新请求（与主控一致） */
    }

    if ((act == ACT_SLOT) && (s_pose == POSE_SLOT))
    {
        return;                 /* 已在槽位，换槽要先回安全位 */
    }

    plan = ArmMirror_Resolve(act, s_pose);

    if (plan == 0)
    {
        return;                 /* 已在目标姿态 */
    }

    s_action    = act;
    s_plan      = plan;
    s_step      = 0U;
    s_seg_ticks = 0U;

    ArmMirror_ApplySeg(&s_plan->seg[0]);
}

/** 动作走完：按"刚走完的动作"推断姿态 */
static void ArmMirror_RenewPose(void)
{
    if (s_action == ACT_STOW)
    {
        s_pose = POSE_STOW;
    }
    else if (s_action == ACT_SAFE)
    {
        s_pose = POSE_SAFE;
    }
    else if (s_action == ACT_SLOT)
    {
        s_pose = POSE_SLOT;
    }
    else if (s_action == ACT_PREPARE)
    {
        s_pose = POSE_EXTENDED;
    }
    else if (s_action == ACT_GRIP_OPEN)
    {
        /* 只动夹具，姿态不变 */
    }
    else
    {
        s_pose = POSE_OTHER;
    }

    s_action = ACT_FREE;
    s_plan   = 0;
    s_step   = 0U;
}

static void ArmMirror_Jog(uint8_t joint, int16_t delta)
{
    int16_t pulse;

    if ((joint >= ARM_MIRROR_JOINT_NUM) || (delta == 0))
    {
        return;
    }

    delta = (int16_t)(delta * s_jog_dir[joint]);

    if (joint == ARM_MIRROR_GRIP)
    {
        delta = (int16_t)(delta * ARM_JOG_GRIP_SCALE);
    }

    pulse = (int16_t)s_pulse[joint] + delta;

    if (pulse > (int16_t)s_pulse_max[joint])
    {
        pulse = (int16_t)s_pulse_max[joint];
    }
    else if (pulse < (int16_t)s_pulse_min[joint])
    {
        pulse = (int16_t)s_pulse_min[joint];
    }

    if (pulse < 0)
    {
        pulse = 0;
    }

    s_pulse[joint] = (uint16_t)pulse;
}

/* ===================== 对外接口 ===================== */

void ArmMirror_Reset(void)
{
    uint8_t i;

    for (i = 0U; i < ARM_MIRROR_JOINT_NUM; i++)
    {
        s_pulse[i] = (uint16_t)ARM_MIRROR_HOME;
    }

    s_acc_ud    = 0;
    s_acc_lr    = 0;
    s_single    = (uint8_t)ARM_MIRROR_SINGLE_NONE;
    s_prev_low  = 0U;
    s_prev_high = 0U;
    s_pose      = POSE_OTHER;
    s_action    = ACT_FREE;
    s_plan      = 0;
    s_step      = 0U;
    s_seg_ticks = 0U;
    s_slot      = 0U;
    s_mode      = 0U;
}

void ArmMirror_SetMode(uint8_t mode)
{
    s_mode = mode;
}

void ArmMirror_HandleButtons(uint8_t btn_low, uint8_t btn_high)
{
    uint8_t plow  = (uint8_t)(btn_low  & (uint8_t)(~s_prev_low));
    uint8_t phigh = (uint8_t)(btn_high & (uint8_t)(~s_prev_high));
    uint8_t key_enable;

    key_enable = ((s_mode == ARM_MIRROR_MODE_COMP_MANUAL) ||
                  (s_mode == ARM_MIRROR_MODE_ARM_DEBUG)) ? 1U : 0U;

    if (key_enable != 0U)
    {
        if ((plow & 0x01U) != 0U)       /* 夹取预备 */
        {
            ArmMirror_StartAction(ACT_PREPARE);
        }
        if ((plow & 0x02U) != 0U)       /* 收纳 */
        {
            ArmMirror_StartAction(ACT_STOW);
        }
        if ((plow & 0x04U) != 0U)       /* 安全位 */
        {
            ArmMirror_StartAction(ACT_SAFE);
        }
        if ((plow & 0x08U) != 0U)       /* 移动到槽位 */
        {
            ArmMirror_StartAction(ACT_SLOT);
        }

        if ((phigh & 0x04U) != 0U)      /* 单控 1：底座 */
        {
            s_single = ARM_MIRROR_BASE;
        }
        if ((phigh & 0x08U) != 0U)      /* 单控 2：下臂 */
        {
            s_single = ARM_MIRROR_ARM1;
        }
        if ((phigh & 0x10U) != 0U)      /* 单控 3：上臂 */
        {
            s_single = ARM_MIRROR_ARM2;
        }
        if ((phigh & 0x20U) != 0U)      /* 退出单控 */
        {
            s_single = (uint8_t)ARM_MIRROR_SINGLE_NONE;
        }

        if ((phigh & 0x40U) != 0U)      /* 选下一个槽位 */
        {
            s_slot = (uint8_t)((s_slot + 1U) % 2U);
        }

        if ((phigh & 0x80U) != 0U)      /* 快速松爪 */
        {
            ArmMirror_StartAction(ACT_GRIP_OPEN);
        }
    }

    s_prev_low  = btn_low;
    s_prev_high = btn_high;
}

void ArmMirror_Update10ms(int8_t up_down, int8_t left_right, uint8_t fine)
{
    int16_t rate;
    int16_t d_ud;
    int16_t d_lr;
    int16_t a_ud;
    int16_t a_lr;

    /* ---- 动作执行中：只推进分段，不响应摇杆 ---- */
    if (s_action != ACT_FREE)
    {
        s_seg_ticks = (uint16_t)(s_seg_ticks + 1U);

        if ((uint32_t)s_seg_ticks * 10UL >= (uint32_t)s_plan->seg[s_step].time_ms)
        {
            s_step = (uint8_t)(s_step + 1U);

            if (s_step >= s_plan->n)
            {
                ArmMirror_RenewPose();
            }
            else
            {
                s_seg_ticks = 0U;
                ArmMirror_ApplySeg(&s_plan->seg[s_step]);
            }
        }

        return;
    }

    /* ---- 轴互斥 ---- */
    a_ud = (up_down < 0) ? (int16_t)(-up_down) : (int16_t)up_down;
    a_lr = (left_right < 0) ? (int16_t)(-left_right) : (int16_t)left_right;

    if (a_ud >= a_lr)
    {
        left_right = 0;
    }
    else
    {
        up_down = 0;
    }

    /* ---- 累加器 ---- */
    rate = (fine != 0U) ? (int16_t)ARM_JOG_STEP_FINE : (int16_t)ARM_JOG_STEP_COARSE;

    s_acc_ud = (int16_t)(s_acc_ud + (int16_t)((int16_t)up_down * rate));
    d_ud = (int16_t)(s_acc_ud / 100);
    s_acc_ud = (int16_t)(s_acc_ud - (int16_t)(d_ud * 100));

    s_acc_lr = (int16_t)(s_acc_lr + (int16_t)((int16_t)left_right * rate));
    d_lr = (int16_t)(s_acc_lr / 100);
    s_acc_lr = (int16_t)(s_acc_lr - (int16_t)(d_lr * 100));

    /* ---- 单控：只动选中关节 ---- */
    if (s_single < ARM_MIRROR_JOINT_NUM)
    {
        ArmMirror_Jog(s_single, d_ud);
        return;
    }

    /* ---- 默认：上下 = 高度（J2 加、J3 减），左右 = 夹爪 ---- */
    if (d_ud != 0)
    {
        ArmMirror_Jog(ARM_MIRROR_ARM1, d_ud);
        ArmMirror_Jog(ARM_MIRROR_ARM2, (int16_t)(-d_ud));
    }

    ArmMirror_Jog(ARM_MIRROR_GRIP, d_lr);
}

uint8_t ArmMirror_GetSingle(void)
{
    return s_single;
}

uint8_t ArmMirror_IsBusy(void)
{
    return (s_action != ACT_FREE) ? 1U : 0U;
}

uint8_t ArmMirror_GetAction(void)
{
    return s_action;
}

uint8_t ArmMirror_GetStage(void)
{
    return (s_action != ACT_FREE) ? (uint8_t)(s_step + 1U) : 0U;
}

uint8_t ArmMirror_GetStageCount(void)
{
    return (s_plan != 0) ? s_plan->n : 0U;
}

uint16_t ArmMirror_GetPulse(uint8_t joint)
{
    if (joint >= ARM_MIRROR_JOINT_NUM)
    {
        return 0U;
    }

    return s_pulse[joint];
}
