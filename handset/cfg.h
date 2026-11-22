/**
 * @file    cfg.h
 * @brief   手柄固件集中配置：协议常量、键号、时间参数。
 * @owner   电控B
 *
 * 依据《遥控帧协议 V1.3》+ V1.4（地形新增"隧道"）。
 * 本文件不依赖任何 HAL，便于在 PC 上单测。
 */

#ifndef HS_CFG_H
#define HS_CFG_H

#include <stdint.h>

/* ===================== 协议常量 ===================== */
#define HS_FRAME_LEN            15U     ///< 整帧长度
#define HS_HEAD0                0xAAU
#define HS_HEAD1                0x55U
#define HS_VER                  0x02U   ///< V1.3 起
#define HS_TYPE                 0x20U   ///< 遥控帧类型
#define HS_DATA_LEN             9U      ///< 数据段长度
#define HS_CRC_START             2U      ///< CRC 覆盖起点（VER）
#define HS_CRC_END               13U     ///< CRC 覆盖终点（seq）

/* ===================== 时基 ===================== */
#define HS_FRAME_HZ             30U     ///< 发送频率
#define HS_TICK_HZ              1000U   ///< SysTick 1 ms

/* ===================== 模式取值（与主控一致） ===================== */
#define HS_MODE_NUM             5U      ///< 0 INIT / 1 自动 / 2 手动 / 3 臂调试 / 4 底盘调试
#define HS_TERRAIN_NUM          3U      ///< 平路 / 颠簸 / 隧道
#define HS_LEVEL_NUM            3U      ///< 高度 1~3

/* ===================== 时间参数 ===================== */
#define HS_OK_LONG_MS           300U    ///< OK 长按提交
#define HS_KEY_DEBOUNCE_MS      10U     ///< 按键消抖（连续稳定 10 ms 才认）

/* ===================== 硬件差异 ===================== */
#define HS_MATRIX_HAS_DIODES    0U      ///< 1 = 矩阵已焊 1N4148W；0 = 未焊，按"3 键即丢"兜底

/* ===================== 键号（矩阵位） ===================== */
typedef enum
{
    KID_MODE = 0,
    KID_OK,
    KID_ROT_FAST_LEFT,
    KID_ROT_FAST_RIGHT,
    KID_ROT_SLOW_LEFT,
    KID_ROT_SLOW_RIGHT,
    KID_ARM_READY,          ///< 丝印 "A 伸臂"  → btn_low.bit0
    KID_ARM_PICK,           ///< 丝印 "B 夹紧"  → btn_low.bit1
    KID_ARM_HOME,           ///< 丝印 "C 收回"  → btn_low.bit2
    KID_ARM_PLACE,          ///< 丝印 "D 放置"  → btn_low.bit3
    KID_LOAD,               ///< 载荷键
    KID_LEVEL,              ///< 高度键
    KID_TERRAIN,            ///< 地形键
    KID_FINE,               ///< 方向回正（原精细/修正）
    KID_JOY_BTN,            ///< 摇杆按压（矩阵 R4C3）
    KID_SPARE,              ///< 备用
    KID_NUM
} KeyId_e;

/* ===================== 候选来源 ===================== */
typedef enum
{
    CAND_SRC_NONE = 0,
    CAND_SRC_MODE,
    CAND_SRC_TERRAIN,
    CAND_SRC_LEVEL,
    CAND_SRC_LOAD
} CandSrc_e;

#endif /* HS_CFG_H */
