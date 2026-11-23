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
#define HS_VER                  0x03U   ///< V1.6 起（0x02 = 旧手柄）
#define HS_TYPE                 0x20U   ///< 遥控帧类型
#define HS_DATA_LEN             9U      ///< 数据段长度
#define HS_CRC_START             2U      ///< CRC 覆盖起点（VER）
#define HS_CRC_END               13U     ///< CRC 覆盖终点（seq）

/* ===================== 时基 ===================== */
#define HS_FRAME_HZ             30U     ///< 发送频率
#define HS_TICK_HZ              1000U   ///< SysTick 1 ms

/* ===================== 模式取值（与主控一致） ===================== */
#define HS_MODE_NUM             5U      ///< 0 INIT / 1 自动 / 2 手动 / 3 臂调试 / 4 底盘调试
#define HS_TERRAIN_NUM          2U      ///< 平路 / 颠簸（隧道=平地，2026-11-23 取消）
#define HS_LEVEL_NUM            5U      ///< 高度 1~5

/* ===================== 时间参数 ===================== */
#define HS_OK_LONG_MS           300U    ///< OK 长按提交
#define HS_KEY_DEBOUNCE_MS      10U     ///< 按键消抖（连续稳定 10 ms 才认）

/* ===================== 硬件差异 ===================== */
#define HS_MATRIX_HAS_DIODES    0U      ///< 1 = 矩阵已焊 1N4148W；0 = 未焊，按"3 键即丢"兜底

/* ===================== 键号 = 矩阵位 =====================
 * 依据协议 V1.6 §6.1。行序照图：R1=PB12, R2=PB13, R3=PB15, R4=PB14。
 * 键号 = 行*4 + 列，与扫描出的位序号一致。
 *
 *   位0  R1C1 MODE        位1  R1C2 OK
 *   位2  R1C3 快左        位3  R1C4 快右
 *   位4  R2C1 精左        位5  R2C2 精右
 *   位6  R2C3 A 伸臂      位7  R2C4 B 夹紧
 *   位8  R3C1 D 放置      位9  R3C2 C 收回
 *   位10 R3C3 未用        位11 R3C4 未用
 *   位12 R4C1 地形键      位13 R4C2 高度键
 *   位14 R4C3 载荷键      位15 R4C4 方向回正
 *
 * 摇杆按压不在矩阵里（PA15 独立输入），用 KID_JOYBTN 单独上报。
 */
typedef enum
{
    KID_MODE = 0,
    KID_OK,
    KID_ROT_FAST_LEFT,
    KID_ROT_FAST_RIGHT,
    KID_ROT_SLOW_LEFT,
    KID_ROT_SLOW_RIGHT,
    KID_ARM_READY,          ///< A 伸臂
    KID_ARM_PICK,           ///< B 夹紧
    KID_ARM_PLACE,          ///< D 放置（bit3）
    KID_ARM_HOME,           ///< C 收回（bit2）
    KID_UNUSED_10,
    KID_UNUSED_11,
    KID_TERRAIN,
    KID_LEVEL,
    KID_LOAD,
    KID_FINE,               ///< 方向回正（btn_high.bit0）
    KID_NUM,
    KID_JOYBTN = KID_NUM,   ///< 摇杆按压（PA15，矩阵外）
    KID_TOTAL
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
