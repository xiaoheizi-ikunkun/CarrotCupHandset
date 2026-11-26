/**
 * @file    handset_state.c
 * @brief   遥控状态的唯一定义处（A 侧写、B 侧读）。
 * @owner   电控B
 */

#include "handset_state.h"

/** 全局状态，上电清零 */
HandsetState_t g_handset_state;
