/**
 * @file    config.h
 * @brief   手柄固件集中配置：协议常量、键号、时间参数。
 * @owner   电控B
 *
 * 依据《萝卜杯 遥控帧协议 V2.1》（2026-12-02 定版，16 字节，帧格式与 V2.0 相同）。
 * V2.0 那一版留在 git 历史里；V1.7 的 15 字节版在更早的提交 6aa32c6。
 * 本文件不依赖任何 HAL，便于在 PC 上单测。
 */

#ifndef HANDSET_CFG_H
#define HANDSET_CFG_H

#include <stdint.h>

/* ===================== 协议常量（V2.1，与 V2.0 相同） ===================== */
#define HANDSET_FRAME_LEN            16U     ///< 整帧长度
#define HANDSET_HEAD0                0xAAU
#define HANDSET_HEAD1                0x55U
#define HANDSET_VER                  0x03U   ///< V2.1 沿用 0x03（只改按键分配，帧格式不变）
#define HANDSET_TYPE                 0x20U   ///< 遥控帧类型
#define HANDSET_DATA_LEN             10U     ///< 数据段长度
#define HANDSET_CRC_START             2U     ///< CRC 覆盖起点（VER）
#define HANDSET_CRC_END              14U     ///< CRC 覆盖终点（seq）

/* ===================== 时基 ===================== */
/* LoRa 空口 18.2 kbps（LEVEL=5）时，一帧 16 字节连前导/收发切换约占 20~30 ms，
 * 30 Hz（33 ms）会撞上限丢帧（实测主控收到间隔 421 ms 的整段丢失）。
 * 降到 20 Hz（50 ms）留出余量。2026-12-11 按电控要求调整。 */
#define HANDSET_FRAME_HZ             20U     ///< 发送频率
#define HANDSET_TICK_HZ              1000U   ///< SysTick 1 ms
#define HANDSET_MILLISECONDS_PER_SECOND 1000U  ///< 一秒有多少毫秒（毫秒↔节拍换算用）

/* ===================== 模式取值（与主控一致） ===================== */
#define HANDSET_MODE_NUM             5U      ///< 0 INIT / 1 自动 / 2 手动 / 3 臂调试 / 4 底盘调试
#define HANDSET_TERRAIN_NUM          2U      ///< 平路 / 颠簸（隧道=平地，2026-11-23 取消）

/* 槽位总数：协议 V2.1 §六「槽位总数待机械确定，暂按 2」
 * 【待核】交接包 7.7，改这里即可。 */
#define HANDSET_SLOT_NUM             2U

/* 摇杆输出满量程：协议约定 vx/vy/vx2/vy2 取值 -100~100 */
#define HANDSET_JOY_OUTPUT_MAX       100

/* ===================== 时间参数 ===================== */
/* 调试口按键日志（两层开关）：
 *   1) 编译期：本宏 = 0 → printf 整段不参与编译（发布版省 FLASH）；
 *   2) 运行期：本宏 = 1 时还会跟着手柄模式走——
 *        待命(0) / 机械臂调试(3) / 底盘调试(4) → 打印
 *        比赛自动(1) / 比赛手动(2)               → 静默（每次 printf 约阻塞 1.7 ms）
 *      所以同一个固件既能调试又能比赛，赛前不用重新烧录。
 *   判断逻辑在 panel_control.c 的 Handset_Panel_LogOn()。 */
#define HANDSET_DEBUG_KEY_PRINT         1

#define HANDSET_OK_LONG_MS           300U    ///< OK 长按提交
#define HANDSET_KEY_DEBOUNCE_MS      10U     ///< 按键消抖（连续稳定 10 ms 才认）

/* ===================== OLED 状态页（正式版开关） =====================
 * 0 = 纯 LED 版本（默认，原样不动）
 * 1 = OLED 版本：不初始化 LED（引脚被屏占用），改画状态页
 * 命令行覆盖：-DHANDSET_USE_OLED=1
 */
#ifndef HANDSET_USE_OLED
#define HANDSET_USE_OLED             0
#endif

/* ===================== 硬件差异 ===================== */
#define HANDSET_MATRIX_HAS_DIODES    0U      ///< 1 = 矩阵已焊 1N4148W；0 = 未焊，按"3 键即丢"兜底

/* ===================== OLED 台架自检 =====================
 * 1 = 编译成「OLED 自检固件」：上电只跑屏 + 字库测试，不跑手柄逻辑（不初始化 LED/按键/LoRa）
 * 0 = 正常手柄固件（默认）
 * 台架上验证屏和字库时用 1；正式固件必须 0。
 * 可以在命令行覆盖：-DHANDSET_OLED_TEST=1
 */
#ifndef HANDSET_OLED_TEST
#define HANDSET_OLED_TEST            0
#endif

/* ===================== OLED 状态页轮播演示 =====================
 * 1 = 编译成「状态页轮播固件」：上电自动循环展示所有状态（模拟按键效果）
 * 0 = 正常固件
 * 命令行覆盖：-DHANDSET_OLED_DEMO=1
 */
#ifndef HANDSET_OLED_DEMO
#define HANDSET_OLED_DEMO            0
#endif

/* ===================== 看门狗 ===================== */
/* IWDG：LSI ≈ 40 kHz，预分频 /64 → 625 Hz，重装 625 → 约 1 s（LSI 精度差，实际 0.5~1.5 s）。
 * 一旦启动无法关闭，只能复位；调试时要靠 DBGMCU 的 IWDG freeze 才不会被断点复位，
 * 本工程的 Handset_Watchdog_Init() 已经写了这一位。
 * 台架调试嫌它碍事就把这个宏改 0。 */
#define HANDSET_USE_IWDG             1U
#define HANDSET_IWDG_RELOAD          625U    ///< 重装值（625 Hz 下 ≈ 1 s）

/* ===================== 键号 = 矩阵位 =====================
 * 依据 V2.1 §三/§四 + 改板方案 rev4 §3。
 * 行 R1~R4 = PB12~PB15（自然序），列 C1~C4 = PB3~PB6。
 *
 *          C1 PB3         C2 PB4       C3 PB5             C4 PB6
 *  R1 PB12  MODE           OK           快左               快右
 *  R2 PB13  精左           精右         夹取预备(原A伸臂)   收纳(原B夹紧)
 *  R3 PB14  地形键         单控1        单控2              精细/修正
 *  R4 PB15  移动到槽位(原D放置) 安全位(原C收回) 单控3      退出单控
 *
 * 矩阵 16 格已满；V2.1 新增的两个功能走独立脚（不在矩阵里）：
 *   PA15（U2 第 38 脚）→ 选下一个槽位   btn_high bit6
 *   PC15（U2 第 4 脚） → 快速松爪      btn_high bit7
 */
typedef enum
{
    KEY_ID_MODE = 0,
    KEY_ID_OK,
    KEY_ID_ROT_FAST_LEFT,
    KEY_ID_ROT_FAST_RIGHT,
    KEY_ID_ROT_SLOW_LEFT,
    KEY_ID_ROT_SLOW_RIGHT,
    KEY_ID_ARM_PICKUP,         ///< R2C3 夹取预备 -> btn_low bit0
    KEY_ID_ARM_STOW,           ///< R2C4 收纳     -> btn_low bit1
    KEY_ID_TERRAIN,
    KEY_ID_SINGLE_1,           ///< R3C2 单控1   -> btn_high bit2
    KEY_ID_SINGLE_2,           ///< R3C3 单控2   -> btn_high bit3
    KEY_ID_FINE,               ///< R3C4 精细 / 修正
    KEY_ID_SLOT_MOVE,          ///< R4C1 移动到槽位 -> btn_low bit3（只移动，不切换）
    KEY_ID_ARM_SAFE,           ///< R4C2 安全位   -> btn_low bit2
    KEY_ID_SINGLE_3,           ///< R4C3 单控3   -> btn_high bit4
    KEY_ID_SINGLE_EXIT,        ///< R4C4 退出单控 -> btn_high bit5
    KEY_ID_NUM,                ///< 矩阵键个数（16）

    KEY_ID_SLOT_NEXT = KEY_ID_NUM,  ///< 独立键 PA15：选下一个槽位 -> btn_high bit6
    KEY_ID_GRIP_RELEASE,            ///< 独立键 PC15：快速松爪     -> btn_high bit7
    KEY_ID_TOTAL
} KeyId_e;

/* ===================== 候选来源 =====================
 * 只剩模式与地形两路还需要"候选 + OK 提交"：
 *   - 槽位（slot）改由「选下一个槽位」键直接切换（V2.1 §五），不进候选
 *   - 载荷（load）字段已在 V2.0 删除
 */
typedef enum
{
    CANDIDATE_SOURCE_NONE = 0,
    CANDIDATE_SOURCE_MODE,
    CANDIDATE_SOURCE_TERRAIN
} CandidateSource_t;

/* ===================== 单控模式 M ===================== */
#define HANDSET_SINGLE_CTRL_NONE     0U   ///< 0 = 默认（上下=高度、左右=夹爪）
#define HANDSET_SINGLE_CTRL_1        1U   ///< 右杆上下只驱动底座 J1
#define HANDSET_SINGLE_CTRL_2        2U   ///< 右杆上下只驱动下臂 J2
#define HANDSET_SINGLE_CTRL_3        3U   ///< 右杆上下只驱动上臂 J3

#endif /* HANDSET_CFG_H */
