/**
 * @file    protocol.h
 * @brief   遥控帧组帧与 CRC8（纯逻辑，不依赖 HAL）。
 * @owner   电控B
 */

#ifndef HANDSET_PROTO_H
#define HANDSET_PROTO_H

#include <stdint.h>
#include "config.h"

/** 一帧的应用层数据 */
typedef struct
{
    int8_t  vx;         ///< -100~100，+ 为前
    int8_t  vy;         ///< -100~100，+ 为左
    uint8_t btn_low;    ///< 动作/旋转键位图
    uint8_t btn_high;   ///< 精细/急停/预留
    uint8_t mode;       ///< 已生效模式
    uint8_t terrain;    ///< 已生效地形
    uint8_t level;      ///< 已生效高度
    uint8_t load;       ///< 已生效载荷
    uint8_t seq;        ///< 帧序号，每帧 +1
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
 * @brief 组一帧
 * @param frame 数据
 * @param out   输出缓冲，至少 HANDSET_FRAME_LEN 字节
 * @return 写入字节数（恒为 HANDSET_FRAME_LEN）
 */
uint8_t Handset_BuildFrame(const HsFrame_t *frame, uint8_t *out);

#endif /* HANDSET_PROTO_H */
