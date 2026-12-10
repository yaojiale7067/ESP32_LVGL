#ifndef STM32_LINK_H
#define STM32_LINK_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
#include <Arduino.h>
extern "C" {
#endif

/*
 * stm32_link - ESP32-S3 与 STM32F103C8T6 的级联串口（Arduino / PlatformIO 版）
 *
 * 接线：
 *   ESP32-S3 GPIO40 (TX) → STM32 PB11 (USART3_RX)
 *   ESP32-S3 GPIO3  (RX) ← STM32 PB10 (USART3_TX)
 *   GND 共地
 *
 * 协议（ASCII 行）：
 *   PING → PONG <ver>           OUT <pin> <0|1> → OK OUT ...
 *   IN <pin> → VAL <pin> <0|1>  KEYS → KEYS <hex>   KEYSCAN <0|1> → OK ...
 *   主动上报：KEY <idx> <0|1>    READY <ver>
 */

#define STM32_LINK_RX_PIN   3
#define STM32_LINK_TX_PIN   40
#define STM32_LINK_BAUD     115200

void stm32_link_begin(void);

/* 在 loop() 里周期调用：收行、更新按键位图、触发按键回调 */
void stm32_link_poll(void);

/* 按键回调（idx 0..5 = UP/DOWN/LEFT/RIGHT/ENTER/ESC） */
void stm32_set_key_handler(void (*cb)(uint8_t idx, bool pressed));
uint8_t stm32_key_mask(void);

/* 指令封装 */
bool stm32_ping(char * out, size_t out_len);   // out 可为 NULL
bool stm32_gpio_out(int pin, int value);
bool stm32_gpio_in(int pin, int * value);
bool stm32_key_report(bool on);
int  stm32_key_poll(void);                     // 返回位图，失败 -1

/* "sio ..." 命令入口（C 版本，返回 true 表示已消费） */
bool stm32_handle_command_c(const char * cmd);

#ifdef __cplusplus
}   /* extern "C" */

/* C++ 重载：直接吃 String，供 process_serial_command() 使用 */
bool stm32_handle_command(const String & cmd);

#endif

#endif
