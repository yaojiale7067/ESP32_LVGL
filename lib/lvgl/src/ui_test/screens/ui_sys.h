#ifndef UI_SYS_SCREEN_H
#define UI_SYS_SCREEN_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_obj_t * ui_sys;
void ui_sys_screen_init(void);
void ui_sys_screen_destroy(void);

#ifdef __cplusplus
}
#endif

#endif
