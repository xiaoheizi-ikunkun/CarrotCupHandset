/**
 * @file    panel_control.h
 * @brief   面板操作逻辑：按键怎么变成"模式/地形/高度/载荷 + 动作位"。
 * @owner   电控B（A 侧）
 */

#ifndef HANDSET_PANEL_CONTROL_H
#define HANDSET_PANEL_CONTROL_H

#include <stdint.h>

/** 初始化面板状态：模式/地形/高度/载荷清零，候选槽清空 */
void Handset_Panel_Control_Init(void);

/**
 * @brief 1 ms 调一次
 * @note  处理按键事件、OK 长按提交、生成 btn_low / btn_high。
 *        摇杆值由 joy.c 负责，这里不碰 vx / vy。
 */
void Handset_Panel_Control_Update(void);

/**
 * @brief 取候选槽的"来源 + 值"（B 侧 led_map 用来决定哪颗灯快闪）
 * @param source 输出，CandidateSource_t：0=NONE 1=MODE 2=TERRAIN 3=LEVEL 4=LOAD
 * @param value  输出，候选值（source 为 0 时无意义）
 * @return 1 = 有候选，0 = 无候选
 */
uint8_t Handset_Panel_GetCandidate(uint8_t *source, uint8_t *value);

#endif /* HANDSET_PANEL_CONTROL_H */
