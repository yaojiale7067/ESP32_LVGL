// ============================================================================
//  ui_keys.c - 键盘 / 从机 GPIO 屏
//
//  布局（320x240，沿用 ui_kit 规范）：
//      0..37     顶栏：[← Back]  Keypad / GPIO
//      38..96    按键状态卡：K0..K7 八个格子，按下变绿
//      100..152  输出控制卡：OUT0..OUT7 八个按钮，ENTER 翻转当前光标
//      156..208  按键说明：UP/DOWN/LEFT/RIGHT/ENTER/ESC
//      212..239  状态条：级联链路状态 + 最近一次按键
//
//  这块屏的作用：屏幕没有触摸时，用 STM32 上的六个键操作界面；
//  同时可以直接驱动 STM32 的 8 路输出。
// ============================================================================

#include "../ui.h"
#include "../ui_kit.h"
#include "../ui_keys.h"
#include "../../../../../src/stm32_link.h"   // 级联串口（platformio 的 src/ 目录）

lv_obj_t * ui_keys = NULL;
lv_obj_t * ui_keys_back_btn = NULL;

static lv_obj_t * keys_cell[8];
static lv_obj_t * out_btn[8];
static lv_obj_t * keys_status = NULL;
static bool out_state[8];
static int cursor = 0;
static uint8_t last_key = 0xFF;

#define KEY_CARD_Y   UIK_CONTENT_Y                  // 38
#define KEY_CARD_H   86      // 竖屏：8 格改成 2 行 × 4 列
#define OUT_CARD_Y   (KEY_CARD_Y + KEY_CARD_H + 4)  // 100
#define OUT_CARD_H   86
#define HELP_Y       (OUT_CARD_Y + OUT_CARD_H + 4)  // 156
#define HELP_H       (UIK_STATUS_Y - HELP_Y - 4)

#define CELL_W       ((UIK_CONTENT_W - 10 - 3 * 4) / 4)   // 约 52
#define CELL_H       26
#define CELL_ROW0    24
#define CELL_ROW1    54

// ---------------------------------------------------------------------------
static void back_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_Screen1_screen_init);
}

// 输出按钮：点一下翻转
static void out_toggle(int idx)
{
    if (idx < 0 || idx >= 8) return;

    out_state[idx] = !out_state[idx];
    bool ok = stm32_gpio_out(idx, out_state[idx] ? 1 : 0);

    lv_obj_set_style_bg_color(out_btn[idx],
        lv_color_hex(out_state[idx] ? UIK_C_SUCCESS : UIK_C_NEUTRAL), LV_STATE_DEFAULT);

    if (!ok && keys_status) {
        lv_label_set_text(keys_status, "STM32 无响应");
        lv_obj_set_style_text_color(keys_status, lv_color_hex(UIK_C_ERR_TEXT), LV_STATE_DEFAULT);
    }
}

static void out_btn_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    cursor = idx;
    out_toggle(idx);
}

// 按键状态格子刷新
static void refresh_cells(void)
{
    uint8_t mask = stm32_key_mask();

    for (int i = 0; i < 8; i++) {
        bool on = (mask >> i) & 1;
        lv_obj_set_style_bg_color(keys_cell[i],
            lv_color_hex(on ? UIK_C_SUCCESS : UIK_C_SURFACE), LV_STATE_DEFAULT);
    }
}

// 按键处理：左右移光标、ENTER 翻转输出、ESC 返回
static void keys_key_cb(ui_key_t key)
{
    // 不在本屏时交给通用导航
    if (lv_scr_act() != ui_keys) {
        ui_keys_auto_nav(key);
        return;
    }

    switch (key) {
    case UI_KEY_LEFT:
        if (cursor > 0) cursor--;
        break;
    case UI_KEY_RIGHT:
        if (cursor < 7) cursor++;
        break;
    case UI_KEY_ENTER:
        out_toggle(cursor);
        break;
    case UI_KEY_ESC:
        _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_Screen1_screen_init);
        break;
    default:
        break;
    }
}

// 状态条：链路 + 最近按键
static void timer_cb(lv_timer_t * t)
{
    refresh_cells();

    if (last_key != 0xFF && keys_status) {
        lv_label_set_text_fmt(keys_status, "last: KEY%u  " LV_SYMBOL_BULLET "  cursor OUT%d",
                              (unsigned)last_key, cursor);
    }
    (void)t;
}

// 供外部（main.cpp 的 stm32 回调）通知最近按键
void ui_keys_screen_note_key(uint8_t idx)
{
    last_key = idx;
}

// ---------------------------------------------------------------------------
void ui_keys_screen_init(void)
{
    ui_keys = uik_screen_init();

    uik_topbar(ui_keys, "", NULL, back_cb, NULL, &ui_keys_back_btn, NULL);

    // ---- 按键状态卡 ----
    lv_obj_t * card = uik_panel(ui_keys, UIK_LEFT, KEY_CARD_Y, UIK_CONTENT_W, KEY_CARD_H);
    uik_accent_bar(card, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_SERIAL);

    lv_obj_t * cap = uik_label(card, "STM32 KEYS (PA0..PA5, active low)", 0, 0,
                               UIK_C_TEXT_DIM, UIK_FONT_HINT, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 2, 6);

    for (int i = 0; i < 8; i++) {
        lv_obj_t * cell = lv_obj_create(card);
        lv_obj_remove_style_all(cell);
        lv_obj_set_size(cell, CELL_W, CELL_H);
        lv_obj_align(cell, LV_ALIGN_TOP_LEFT, 2 + (i % 4) * (CELL_W + 4), (i < 4) ? CELL_ROW0 : CELL_ROW1);
        lv_obj_set_style_bg_color(cell, lv_color_hex(UIK_C_SURFACE), LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_set_style_radius(cell, UIK_RADIUS_SM, LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(cell, 1, LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(cell, lv_color_hex(UIK_C_BORDER), LV_STATE_DEFAULT);
        lv_obj_clear_flag(cell, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t * lbl = lv_label_create(cell);
        lv_obj_set_style_text_font(lbl, UIK_FONT_HINT, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
        lv_label_set_text_fmt(lbl, "K%d", i);
        lv_obj_center(lbl);

        keys_cell[i] = cell;
    }

    // ---- 输出控制卡 ----
    lv_obj_t * info = uik_panel(ui_keys, UIK_LEFT, OUT_CARD_Y, UIK_CONTENT_W, OUT_CARD_H);
    uik_accent_bar(info, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_CHIP);

    lv_obj_t * cap2 = uik_label(info, "STM32 OUTPUTS (OUT 0..7)", 0, 0,
                                UIK_C_TEXT_DIM, UIK_FONT_HINT, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap2, LV_ALIGN_TOP_LEFT, 2, 6);

    for (int i = 0; i < 8; i++) {
        lv_obj_t * b = lv_btn_create(info);
        lv_obj_set_size(b, CELL_W, CELL_H);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 2 + (i % 4) * (CELL_W + 4), (i < 4) ? CELL_ROW0 : CELL_ROW1);
        lv_obj_set_style_radius(b, UIK_RADIUS_SM, LV_STATE_DEFAULT);
        uik_btn_states(b, UIK_C_NEUTRAL);

        lv_obj_t * lbl = lv_label_create(b);
        lv_obj_set_style_text_font(lbl, UIK_FONT_HINT, LV_STATE_DEFAULT);
        lv_label_set_text_fmt(lbl, "%d", i);
        lv_obj_center(lbl);

        lv_obj_add_event_cb(b, out_btn_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        out_btn[i] = b;
        out_state[i] = false;
    }

    // ---- 说明 ----
    lv_obj_t * help = uik_panel(ui_keys, UIK_LEFT, HELP_Y, UIK_CONTENT_W, HELP_H);
    lv_obj_t * l1 = uik_label(help, "UP/DOWN move focus   LEFT/RIGHT move cursor", 0, 0,
                              UIK_C_TEXT, UIK_FONT_HINT, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(l1, LV_ALIGN_TOP_LEFT, 2, 4);
    lv_obj_t * l2 = uik_label(help, "ENTER toggle output   ESC back", 0, 0,
                              UIK_C_TEXT_DIM, UIK_FONT_HINT, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(l2, LV_ALIGN_TOP_LEFT, 2, 20);

    // ---- 状态条 ----
    keys_status = uik_status_bar(ui_keys);
    lv_label_set_text(keys_status, "link " LV_SYMBOL_BULLET " KEYSCAN on");
    lv_obj_set_style_text_color(keys_status, lv_color_hex(UIK_C_TEXT_DIM), LV_STATE_DEFAULT);

    lv_timer_create(timer_cb, 100, NULL);

    // 接管按键
    ui_keys_set_handler(keys_key_cb);
    stm32_key_report(true);

    refresh_cells();
}
