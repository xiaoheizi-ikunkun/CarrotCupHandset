/**
 * @file    led_map.h
 * @brief   B 线：把遥控状态翻译成灯光显示。
 * @owner   硬件（B 线）
 *
 * 依赖现状（不新增、不改动 A 侧文件）：
 *   - handset_state.h : g_handset_state（A 写、B 只读）
 *   - led.h           : Handset_Led_SetMode() / HandsetLedMode_t
 *   - board.h         : HANDSET_LED_xxx 枚举、HANDSET_LED_NUM
 *   - config.h        : CandidateSource_t、HANDSET_MODE/TERRAIN/LEVEL_NUM
 *
 * 调用约定：
 *   Handset_LedMap_Init()   上电调一次（放在 Handset_Led_Init() 之后）
 *   Handset_LedMap_Update() 主循环 1 ms 调一次
 */
#ifndef HANDSET_LED_MAP_H
#define HANDSET_LED_MAP_H

#include <stdint.h>

/**
 * @brief 【待 A 线补 5 行】取候选槽的"来源 + 值"。
 *
 * @param source 输出，CandidateSource_t：0=NONE 1=MODE 2=TERRAIN 3=LEVEL 4=LOAD
 * @param value  输出，候选值（source 为 0 时无意义）
 * @return 1 = 有候选，0 = 无候选
 *
 * 【为什么 IsCandidate() 不够】
 *   Handset_State_IsCandidate() 只回答"有没有候选"，回答不了
 *   "是模式还是地形、候选值是几"——没有这两项，灯不知道该点亮哪一颗。
 *   s_candidate_source / s_candidate_value 在 panel_control.c 里是 static。
 *
 * 【A 线补法（panel_control.h 加 1 行声明，panel_control.c 加 5 行实现）】
 *     uint8_t Handset_Panel_GetCandidate(uint8_t *source, uint8_t *value)
 *     {
 *         if (s_candidate_source == CANDIDATE_SOURCE_NONE) { return 0U; }
 *         *source = (uint8_t)s_candidate_source;
 *         *value  = s_candidate_value;
 *         return 1U;
 *     }
 *
 * 本文件里有一个**弱符号**默认实现（恒返回 0 = 无候选）。
 * A 线补上同名强符号后自动覆盖，B 线一行都不用改。
 */
uint8_t Handset_Panel_GetCandidate(uint8_t *source, uint8_t *value);

/** @brief 初始化：全部熄灭，预留灯做 200 ms 上电自检 */
void Handset_LedMap_Init(void);

/**
 * @brief 1 ms 调一次：状态 → 灯
 *
 * @note 反馈灯（PC13）本函数**完全不碰**。
 *       协议 V1.7 §7 只定义"快闪 3 次 = 按键被拒"，由 panel_control.c 在拒发时
 *       直接 Handset_Led_SetMode(FEEDBACK, FLASH3)，B 线不参与、也不复位它。
 */
void Handset_LedMap_Update(void);

#endif /* HANDSET_LED_MAP_H */
