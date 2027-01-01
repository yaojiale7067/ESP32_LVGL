#ifndef UI_LAN_SCREEN_H
#define UI_LAN_SCREEN_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t * ui_lan;
void ui_lan_screen_init(void);
void ui_lan_screen_destroy(void);

#ifdef __cplusplus
}
#endif

#endif
