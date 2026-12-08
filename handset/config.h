/**
 * @file    config.h
 * @brief   手柄固件集中配置：协议常量、键号、时间参数。
 * @owner   电控B
 *
 * 依据《遥控帧协议 V1.3》+ V1.4（地形新增"隧道"）。
 * 本文件不依赖任何 HAL，便于在 PC 上单测。
 */

#ifndef HANDSET_CFG_H
#define HANDSET_CFG_H

#include <stdint.h>

/* ===================== 协议常量 ===================== */
#define HANDSET_FRAME_LEN            15U     ///< 整帧长度
#define HANDSET_HEAD0                0xAAU
#define HANDSET_HEAD1                0x55U
#define HANDSET_VER                  0x02U   ///< V1.3 起未变（V1.6 作废）
#define HANDSET_TYPE                 0x20U   ///< 遥控帧类型
#define HANDSET_DATA_LEN             9U      ///< 数据段长度
#define HANDSET_CRC_START             2U      ///< CRC 覆盖起点（VER）
#define HANDSET_CRC_END               13U     ///< CRC 覆盖终点（seq）

/* ===================== 时基 ===================== */
/* LoRa 空口 18.2 kbps（LEVEL=5），一帧 15 字节占用约 20~30 ms（含前导/切换），
 * 30 Hz 会撞上模块忙 -> 丢帧（实测主控看到 421 ms 间隔）。降到 20 Hz 留出余量。 */
#define HANDSET_FRAME_HZ             20U     ///< 发送频率（LoRa 空口限制，原 30）
#define HANDSET_TICK_HZ              1000U   ///< SysTick 1 ms
#define HANDSET_MILLISECONDS_PER_SECOND 1000U  ///< 一秒有多少毫秒（毫秒↔节拍换算用）

/* ===================== 模式取值（与主控一致） ===================== */
#define HANDSET_MODE_NUM             5U      ///< 0 INIT / 1 自动 / 2 手动 / 3 臂调试 / 4 底盘调试
#define HANDSET_TERRAIN_NUM          2U      ///< 平路 / 颠簸（隧道=平地，2026-11-23 取消）
#define HANDSET_LEVEL_NUM            5U      ///< 高度 1~5

/* 摇杆输出满量程：协议约定 vx/vy 取值 -100~100 */
#define HANDSET_JOY_OUTPUT_MAX       100

/* ===================== 时间参数 ===================== */
/* 调试期按键打印：1=每次按键打一行（约阻塞 1.7ms），0=关（比赛固件置 0） */
#define HANDSET_DEBUG_KEY_PRINT         1

#define HANDSET_OK_LONG_MS           300U    ///< OK 长按提交
#define HANDSET_KEY_DEBOUNCE_MS      10U     ///< 按键消抖（连续稳定 10 ms 才认）

/* ===================== 硬件差异 ===================== */
#define HANDSET_MATRIX_HAS_DIODES    0U      ///< 1 = 矩阵已焊 1N4148W；0 = 未焊，按"3 键即丢"兜底

/* ===================== 键号 = 矩阵位 =====================
 * 依据《遥控器引脚总表 v1.2》。行 R1~R4 = PB12~PB15（自然序）。
 *
 *   位0  R1C1 MODE        位1  R1C2 OK
 *   位2  R1C3 快左        位3  R1C4 快右
 *   位4  R2C1 精左        位5  R2C2 精右
 *   位6  R2C3 A 伸臂      位7  R2C4 B 夹紧
 *   位8  R3C1 地形键      位9  R3C2 高度键
 *   位10 R3C3 载荷键      位11 R3C4 精细修正
 *   位12 R4C1 D 放置      位13 R4C2 C 收回
 *   位14 空              位15 空
 *
 * 摇杆按压不在矩阵里（PA15 独立输入），用 KEY_ID_JOYBTN 单独上报。
 */
typedef enum
{
    KEY_ID_MODE = 0,
    KEY_ID_OK,
    KEY_ID_ROT_FAST_LEFT,
    KEY_ID_ROT_FAST_RIGHT,
    KEY_ID_ROT_SLOW_LEFT,
    KEY_ID_ROT_SLOW_RIGHT,
    KEY_ID_ARM_READY,          ///< A 伸臂
    KEY_ID_ARM_PICK,           ///< B 夹紧
    KEY_ID_TERRAIN,
    KEY_ID_LEVEL,
    KEY_ID_LOAD,
    KEY_ID_FINE,               ///< 精细 / 修正
    KEY_ID_ARM_PLACE,          ///< D 放置
    KEY_ID_ARM_HOME,           ///< C 收回
    KEY_ID_UNUSED_14,
    KEY_ID_UNUSED_15,
    KEY_ID_NUM,
    KEY_ID_JOYBTN = KEY_ID_NUM,   ///< 摇杆按压（PA15，矩阵外）
    KEY_ID_TOTAL
} KeyId_e;

/* ===================== 候选来源 ===================== */
typedef enum
{
    CANDIDATE_SOURCE_NONE = 0,
    CANDIDATE_SOURCE_MODE,
    CANDIDATE_SOURCE_TERRAIN,
    CANDIDATE_SOURCE_LEVEL,
    CANDIDATE_SOURCE_LOAD
} CandidateSource_t;

#endif /* HANDSET_CFG_H */
