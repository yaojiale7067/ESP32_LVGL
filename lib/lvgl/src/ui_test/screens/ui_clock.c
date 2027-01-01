// ============================================================================
//  ui_clock.c - 时钟屏（NTP 校时后的本地时间）
//
//  布局（240x320 竖屏，沿用 ui_kit 规范）：
//      0..37     顶栏：[← Back]
//      38..186   时间卡：大字 HH:MM:SS + 日期
//      190..254  状态卡：NTP 状态 / WiFi 状态 / 提示
//      292..320  状态条
//
//  时间来源：ESP32 的 SNTP（LVGL_Demos.cpp 的 clock_kick_sync 启动，幂等）。
//  未校时时显示 "--:--:--" 占位，不用 1970 年的假时间。
//  进屏即 kick 一次：顺带把 UTC+8 时区设好（tz_apply_utc8 在里面）。
// ============================================================================

#include <time.h>
#include <string.h>

#include "../ui.h"
#include "../ui_kit.h"
#include "../ui_keys.h"     // ui_keys_set_handler / ui_keys_auto_nav / ui_key_t
#include "ui_clock.h"

lv_obj_t * ui_clock = NULL;
lv_obj_t * ui_clock_back_btn = NULL;

static lv_obj_t * clk_time_lbl = NULL;
static lv_obj_t * clk_date_lbl = NULL;
static lv_obj_t * clk_ntp_lbl = NULL;
static lv_obj_t * clk_wifi_lbl = NULL;
static lv_obj_t * clk_hint_lbl = NULL;
static lv_timer_t * clk_timer = NULL;

// 只在文本真正变化时才 set_text：500ms 的 tick 每次都重绘会白费失效标记
static char last_time_str[16];
static char last_date_str[24];
static bool  last_synced = false;
static bool  last_wifi = false;

#define CLK_CARD_Y   UIK_CONTENT_Y                  // 38
#define CLK_CARD_H   148
#define CLK_INFO_Y   (CLK_CARD_Y + CLK_CARD_H + 4)  // 190
#define CLK_INFO_H   64

// ---------------------------------------------------------------------------
static void back_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_Screen1_screen_init);
}

// 本屏没有可聚焦控件：ESC / ENTER 直接回主菜单，其它键交给通用导航
static void clock_key_cb(ui_key_t key)
{
    if (lv_scr_act() != ui_clock) {
        ui_keys_auto_nav(key);
        return;
    }
    if (key == UI_KEY_ESC || key == UI_KEY_ENTER) {
        _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_Screen1_screen_init);
    }
}

// 只在变化时更新，避免每 500ms 无谓重绘
static void set_text_once(lv_obj_t * lbl, char * cache, size_t cache_len,
                          const char * text)
{
    if (lbl == NULL) return;
    if (strcmp(cache, text) != 0) {
        lv_label_set_text(lbl, text);
        strncpy(cache, text, cache_len - 1);
        cache[cache_len - 1] = '\0';
    }
}

static void clock_refresh(void)
{
    bool synced = clock_time_synced();
    bool wifi = clock_wifi_up();

    if (synced) {
        time_t now = time(NULL);
        struct tm t;
        if (localtime_r(&now, &t) != NULL) {
            char buf[16];
            strftime(buf, sizeof(buf), "%H:%M:%S", &t);
            set_text_once(clk_time_lbl, last_time_str, sizeof(last_time_str), buf);

            char dbuf[24];
            strftime(dbuf, sizeof(dbuf), "%a %Y-%m-%d", &t);
            set_text_once(clk_date_lbl, last_date_str, sizeof(last_date_str), dbuf);
        }
    } else {
        set_text_once(clk_time_lbl, last_time_str, sizeof(last_time_str), "--:--:--");
        set_text_once(clk_date_lbl, last_date_str, sizeof(last_date_str),
                      "waiting for NTP");
    }

    // NTP / WiFi 状态行：只有变化才动（颜色也一并只在变化时设）
    if (synced != last_synced) {
        last_synced = synced;
        if (clk_ntp_lbl) {
            lv_label_set_text(clk_ntp_lbl,
                              synced ? "NTP  " LV_SYMBOL_OK "  synced"
                                     : "NTP  " LV_SYMBOL_WARNING "  waiting");
            lv_obj_set_style_text_color(clk_ntp_lbl,
                lv_color_hex(synced ? UIK_C_OK_TEXT : UIK_C_WARN_TEXT),
                LV_STATE_DEFAULT);
        }
        if (clk_hint_lbl) {
            // 同步完成后把"去连 WiFi"的提示收起来
            if (synced) lv_obj_add_flag(clk_hint_lbl, LV_OBJ_FLAG_HIDDEN);
            else        lv_obj_clear_flag(clk_hint_lbl, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (wifi != last_wifi) {
        last_wifi = wifi;
        if (clk_wifi_lbl) {
            lv_label_set_text(clk_wifi_lbl,
                              wifi ? "WiFi  up" : "WiFi  down");
            lv_obj_set_style_text_color(clk_wifi_lbl,
                lv_color_hex(wifi ? UIK_C_TEXT : UIK_C_TEXT_FAINT),
                LV_STATE_DEFAULT);
        }
    }
}

static void timer_cb(lv_timer_t * t)
{
    (void)t;
    clock_refresh();
}

// ---------------------------------------------------------------------------
void ui_clock_screen_init(void)
{
    ui_clock = uik_screen_init();

    uik_topbar(ui_clock, "", NULL, back_cb, NULL, &ui_clock_back_btn, NULL);

    // ---- 时间卡：大字时间 + 日期 ----
    lv_obj_t * card = uik_panel(ui_clock, UIK_LEFT, CLK_CARD_Y, UIK_CONTENT_W, CLK_CARD_H);
    uik_accent_bar(card, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_CLOCK);

    lv_obj_t * cap = uik_label(card, "LOCAL TIME  " LV_SYMBOL_BULLET "  UTC+8", 0, 0,
                               UIK_C_TEXT_DIM, UIK_FONT_HINT, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 2, 6);

    clk_time_lbl = lv_label_create(card);
    lv_label_set_text(clk_time_lbl, "--:--:--");
    lv_obj_set_style_text_font(clk_time_lbl, UIK_FONT_NUM, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(clk_time_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(clk_time_lbl, LV_OBJ_FLAG_CLICKABLE);
    // 大字略偏上、日期在下方，视觉重心给时间
    lv_obj_align(clk_time_lbl, LV_ALIGN_CENTER, 0, -8);

    clk_date_lbl = lv_label_create(card);
    lv_label_set_text(clk_date_lbl, "");
    lv_obj_set_style_text_font(clk_date_lbl, UIK_FONT_BIG, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(clk_date_lbl, lv_color_hex(UIK_C_TEXT_DIM), LV_STATE_DEFAULT);
    lv_obj_clear_flag(clk_date_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(clk_date_lbl, LV_ALIGN_CENTER, 0, 34);

    // ---- 状态卡：NTP / WiFi / 提示 ----
    lv_obj_t * info = uik_panel(ui_clock, UIK_LEFT, CLK_INFO_Y, UIK_CONTENT_W, CLK_INFO_H);

    clk_ntp_lbl = uik_label(info, "NTP  --", 0, 0,
                            UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(clk_ntp_lbl, LV_ALIGN_TOP_LEFT, 2, 6);

    clk_wifi_lbl = uik_label(info, "WiFi  --", 0, 0,
                             UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_RIGHT);
    lv_obj_align(clk_wifi_lbl, LV_ALIGN_TOP_RIGHT, -2, 6);

    clk_hint_lbl = uik_label(info, "connect WiFi in the WiFi screen to sync",
                             0, 0, UIK_C_TEXT_FAINT, UIK_FONT_HINT, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(clk_hint_lbl, LV_ALIGN_TOP_LEFT, 2, 32);

    // ---- 状态条 ----
    lv_obj_t * sb = uik_status_bar(ui_clock);
    lv_label_set_text(sb, "Clock  " LV_SYMBOL_BULLET "  SNTP pool.ntp.org");
    lv_obj_set_style_text_color(sb, lv_color_hex(UIK_C_TEXT_DIM), LV_STATE_DEFAULT);

    // 幂等：设时区 + 启动 SNTP（没连 WiFi 也安全，连上后自动校时）
    clock_kick_sync();

    // 立即画一次，再挂 500ms 定时器（屏幕常驻，只建一次）
    last_synced = !clock_time_synced();   // 强制第一次走状态刷新分支
    last_wifi = !clock_wifi_up();
    clock_refresh();
    if (clk_timer == NULL) {
        clk_timer = lv_timer_create(timer_cb, 500, NULL);
    }

    // 接管按键：ESC/ENTER 回主菜单
    ui_keys_set_handler(clock_key_cb);
}

void ui_clock_screen_destroy(void)
{
    if (clk_timer != NULL) {
        lv_timer_del(clk_timer);
        clk_timer = NULL;
    }
    if (ui_clock) lv_obj_del(ui_clock);
    ui_clock = NULL;
    ui_clock_back_btn = NULL;
    clk_time_lbl = NULL;
    clk_date_lbl = NULL;
    clk_ntp_lbl = NULL;
    clk_wifi_lbl = NULL;
    clk_hint_lbl = NULL;
    last_time_str[0] = '\0';
    last_date_str[0] = '\0';
    last_synced = false;
    last_wifi = false;
}
