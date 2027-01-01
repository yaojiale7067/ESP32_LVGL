#ifndef UI_CLOCK_SCREEN_H
#define UI_CLOCK_SCREEN_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t * ui_clock;
void ui_clock_screen_init(void);
void ui_clock_screen_destroy(void);

// 由 LVGL_Demos.cpp 提供的时间能力（C 文件不能碰 Arduino/WiFi API）：
//   clock_time_synced  年号 >= 2020 视为已校时
//   clock_kick_sync    幂等：设 UTC+8 时区 + 启动 SNTP（没连 WiFi 也不会报错）
//   clock_wifi_up      WiFi 是否已连接
bool clock_time_synced(void);
void clock_kick_sync(void);
bool clock_wifi_up(void);

#ifdef __cplusplus
}
#endif

#endif
