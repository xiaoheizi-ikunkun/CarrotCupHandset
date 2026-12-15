/**
 * @file    status_view.h
 * @brief   手柄状态页：把当前状态画到 128x64 OLED 上
 * @owner   B 线
 *
 * 版面（4 行，每行 16 像素）：
 *   第 1 行：模式 xxx
 *   第 2 行：地形 xxx   槽位 n/2
 *   第 3 行：单控 xxx   Jn
 *   第 4 行：链路 OK/断  帧 xxxx
 * 急停锁存时**整屏反白**（SSD1306 0xA7），一眼就能看见。
 */

#ifndef HANDSET_STATUS_VIEW_H
#define HANDSET_STATUS_VIEW_H

#include <stdint.h>

typedef struct
{
    uint8_t  mode;        /**< 0 待命 / 1 自动 / 2 手动 / 3 臂调试 / 4 底盘调试 */
    uint8_t  terrain;     /**< 0 平路 / 1 颠簸 */
    uint8_t  slot;        /**< 当前槽位，1 起 */
    uint8_t  slot_num;    /**< 槽位总数 */
    uint8_t  single;      /**< 0 无 / 1 底座 J1 / 2 下臂 J2 / 3 上臂 J3 */
    uint8_t  estop;       /**< 0 正常 / 1 锁存 */
    uint8_t  arm_busy;    /**< 1 = 机械臂镜像动作进行中 */
    uint8_t  arm_action;  /**< 0 空闲 / 1 夹取预备 / 2 安全位 / 3 收纳 / 4 槽位 / 5 松爪 */
    uint8_t  arm_stage;   /**< 当前段 1..arm_total；空闲 0 */
    uint8_t  arm_total;   /**< 当前动作总段数 */
    uint8_t  arm_done;    /**< 1 = 最近一次动作刚完成（短时显示 完成） */
    uint8_t  link_ok;     /**< 1 = LoRa 就绪 */
    uint32_t frame_cnt;   /**< 上电以来发出的总帧数（预留） */
    uint16_t arm_pulse[4];/**< 调试模式显示：4 个关节的估算脉宽（arm_mirror） */
} StatusView_State_t;

/** 把状态画到屏上（内部会 Clear + Flush） */
void StatusView_Draw(const StatusView_State_t *st);

/**
 * @brief 正式版启动：初始化 OLED + 机械臂镜像，并画首屏
 * @note  只能在按键/摇杆/面板初始化之后调用
 */
void StatusView_Start(void);

/** 开机动画：反相满屏 悍妇，从上往下揭开（在最后一次 StatusView_Start 之后调一次） */
void StatusView_BootAnimation(void);

/**
 * @brief 正式版 1 ms 回调：内部 10 分频喂镜像，每 250 ms 刷一次屏
 * @note  由 main 的主循环调用
 */
void StatusView_Update1ms(void);

/**
 * @brief 立刻按当前状态画一帧（不等 250 ms 周期）
 * @note  2026-12-14：正式固件必须在初始化完成后主动画一帧，
 *        否则要等主循环第一次刷新，实测那一次常常画不出来（屏幕一直空）。
 *        只能在按键/摇杆/面板初始化之后调用。
 */
void StatusView_DrawNow(void);

#endif /* HANDSET_STATUS_VIEW_H */
