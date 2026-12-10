#ifndef KEYS_H
#define KEYS_H

#include <stdbool.h>
#include <stdint.h>

#define KEY_TOTAL 8

void keys_init(void);

/* 每 5ms 调用一次（主循环里） */
void keys_scan(void);

/* 当前稳定状态位图，bit0..bit7 = KEY0..KEY7，1 = 按下 */
uint8_t keys_state(void);

/* 原始电平（未去抖） */
uint8_t keys_raw(void);

/* 是否在状态变化时主动上报 KEY <idx> <0|1> */
void keys_set_auto_report(uint8_t on);

#endif
