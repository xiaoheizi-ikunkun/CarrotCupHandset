/**
 * @file    protocol.h
 * @brief   遥控帧组帧与 CRC8（纯逻辑，不依赖 HAL）。
 * @owner   电控B
 *
 * 依据：协议 V2.1（2026-12-02）§一 帧结构 / §七 CRC / §八 样例帧
 *       帧格式与 V2.0 相同，只改按键分配（偏移 13 字段名 level → slot）
 */

#ifndef HANDSET_PROTO_H
#define HANDSET_PROTO_H

#include <stdint.h>
#include "config.h"

/** 一帧的应用层数据（对应协议 V2.0 偏移 5~14） */
typedef struct
{
    int8_t  vx;         ///< 偏移 5：左杆前后，-100~100，+ 为前
    int8_t  vy;         ///< 偏移 6：左杆左右，-100~100，+ 为左
    int8_t  vx2;        ///< 偏移 7：右杆上下，+ 为高度上升 / 单控时 + 为脉宽增大
    int8_t  vy2;        ///< 偏移 8：右杆左右，+ 为夹爪闭合（仅默认模式有效）
    uint8_t btn_low;    ///< 偏移 9：动作/旋转键位图
    uint8_t btn_high;   ///< 偏移 10：精细/急停/单控
    uint8_t mode;       ///< 偏移 11：已生效模式 0~4
    uint8_t terrain;    ///< 偏移 12：已生效地形 0~1
    uint8_t slot;       ///< 偏移 13：槽位索引，0 起
    uint8_t seq;        ///< 偏移 14：帧序号，每帧 +1
} HsFrame_t;

/**
 * @brief CRC-8/ATM：poly 0x07，init 0x00，不反射，不异或
 * @param data 数据
 * @param len  长度
 * @return CRC
 * @note  "123456789" → 0xF4
 */
uint8_t Handset_Crc8_Calc(const uint8_t *data, uint8_t len);

/**
 * @brief 组一帧（V2.0：16 字节，CRC 覆盖偏移 2~14，写偏移 15）
 * @param frame 数据
 * @param out   输出缓冲，至少 HANDSET_FRAME_LEN 字节
 * @return 写入字节数（恒为 HANDSET_FRAME_LEN）
 */
uint8_t Handset_BuildFrame(const HsFrame_t *frame, uint8_t *out);

#endif /* HANDSET_PROTO_H */
