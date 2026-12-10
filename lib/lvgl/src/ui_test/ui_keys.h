// ui_keys.h - 物理按键 → 语义键 + 通用焦点导航
//
// STM32 通过级联串口上报 "KEY <idx> <0|1>"，语义在 ESP32 这边定：
//   idx 0 → UP      PA0        idx 3 → RIGHT   PA3
//   idx 1 → DOWN    PA1        idx 4 → ENTER   PA4
//   idx 2 → LEFT    PA2        idx 5 → ESC     PA5
//
// 两种使用方式：
//   1) 屏幕自己写处理函数：ui_keys_set_handler(cb)
//   2) 什么都不做：默认走 ui_keys_auto_nav()，自动在当前屏上选可点控件

#ifndef UI_KEYS_H
#define UI_KEYS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    UI_KEY_UP = 0,
    UI_KEY_DOWN,
    UI_KEY_LEFT,
    UI_KEY_RIGHT,
    UI_KEY_ENTER,
    UI_KEY_ESC,
    UI_KEY_NONE = 0xFF,
} ui_key_t;

typedef void (*ui_key_handler_t)(ui_key_t key);

ui_key_t ui_key_from_index(uint8_t idx);
void ui_keys_set_handler(ui_key_handler_t h);      // NULL = 用通用导航
void ui_keys_dispatch(uint8_t idx, bool pressed);  // 只响应按下沿

/* 通用焦点导航：收集当前屏的可点按钮，上下移动、ENTER 触发 */
void ui_keys_auto_nav(ui_key_t key);
void ui_keys_focus_reset(void);                    // 切屏后调用，重建焦点表

#ifdef __cplusplus
}   /* extern "C" */
#endif

#endif
