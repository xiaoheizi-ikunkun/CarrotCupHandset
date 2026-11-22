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

/* ===================== 键号 = 矩阵位 =====================
 * 依据硬件 2026-11-22 引脚表：行 R1~R4 = PB12~PB15，列 C1~C4 = PB3~PB6
 * 键号 = 行*4 + 列，所以键号直接就是扫描出的位序号，不需要映射表。
 *
 *   位0  PB12/PB3  MODE        位1  PB12/PB4  OK
 *   位2  PB12/PB5  快左        位3  PB12/PB6  快右
 *   位4  PB13/PB3  精左        位5  PB13/PB4  精右
 *   位6  PB13/PB5  A 伸臂      位7  PB13/PB6  B 夹紧
 *   位8  PB14/PB3  地形键      位9  PB14/PB4  高度键
 *   位10 PB14/PB5  载荷键      位11 PB14/PB6  方向回正
 *   位12 PB15/PB3  放置        位13 PB15/PB4  收回
 *   位14 空（摇杆按压改成 PA15 独立输入，见 board.h）
 *   位15 空
 *
 * 注意：硬件这张表用的是协议字母（C 放置 / D 收回），而板子丝印是
 *       C 收回 / D 放置。这里按"功能"接：PB15/PB3 = 放置、PB15/PB4 = 收回。
 *       上板验证：按丝印"C 收回"那个键，看打印的是 12 还是 13，反了就换过来。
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
    KID_TERRAIN,
    KID_LEVEL,
    KID_LOAD,
    KID_FINE,               ///< 方向回正
    KID_ARM_PLACE,          ///< 放置（丝印为 D）
    KID_ARM_HOME,           ///< 收回（丝印为 C）
    KID_JOY_BTN,            ///< 摇杆按压
    KID_SPARE,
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
