/**
 * @file    panel_control.h
 * @brief   面板操作逻辑：按键怎么变成"模式/地形/槽位 + 动作位 + 单控状态"。
 * @owner   电控B（A 侧）
 */

#ifndef HANDSET_PANEL_CONTROL_H
#define HANDSET_PANEL_CONTROL_H

#include <stdint.h>

/** 初始化面板状态：模式/地形/槽位清零，候选槽清空，单控回默认 M=0 */
void Handset_Panel_Control_Init(void);

/**
 * @brief 1 ms 调一次
 * @note  处理按键事件、OK 长按提交、生成 btn_low。
 *        btn_high 不在这里拼：组帧时由 frame_tx 调 Handset_Panel_GetHighMask() 合成。
 *        摇杆值由 joy.c 负责，这里不碰 vx / vy / vx2 / vy2。
 */
void Handset_Panel_Control_Update(void);

/**
 * @brief 取「面板位」：btn_high 的 bit0 精细 / bit2~4 单控 / bit6 选槽位 / bit7 快速松爪
 * @return 位掩码（不含 bit1 急停、bit5 退出脉冲 —— 那两个由 frame_tx 另行合并）
 * @note  btn_high 整个字节只有一个写者（frame_tx），本函数只"回答"，不写状态。
 */
uint8_t Handset_Panel_GetHighMask(void);

/**
 * @brief 取候选槽的"来源 + 值"（B 侧 led_map 用来决定哪颗灯快闪）
 * @param source 输出，CandidateSource_t：0=NONE 1=MODE 2=TERRAIN
 * @param value  输出，候选值（source 为 0 时无意义）
 * @return 1 = 有候选，0 = 无候选
 */
uint8_t Handset_Panel_GetCandidate(uint8_t *source, uint8_t *value);

/**
 * @brief 当前单控模式 M（协议 V2.0 §四 bit2~bit4 的来源）
 * @return 0 默认 / 1 单控1（底座 J1）/ 2 单控2（下臂 J2）/ 3 单控3（上臂 J3）
 * @note  三颗单控灯直接镜像这个值；M=0 全灭。
 */
uint8_t Handset_Panel_GetSingleControl(void);

#endif /* HANDSET_PANEL_CONTROL_H */
