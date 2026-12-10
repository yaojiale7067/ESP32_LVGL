#ifndef UI_KEYS_SCREEN_H
#define UI_KEYS_SCREEN_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t * ui_keys;
void ui_keys_screen_init(void);
void ui_keys_screen_destroy(void);

// 由 main.cpp 的 STM32 按键回调调用，仅用于状态条显示
void ui_keys_screen_note_key(uint8_t idx);

#ifdef __cplusplus
}
#endif

#endif
