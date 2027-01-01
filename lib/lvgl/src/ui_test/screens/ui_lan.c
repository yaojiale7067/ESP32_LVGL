// ============================================================================
//  ui_lan.c - 服务器状态屏（紧凑版）
//
//  布局（240x320 竖屏，12pt 单一字号）：
//      0..37     顶栏：[← Back]
//      38..170   服务器卡：IP 标题 + [Refresh]，PING + 端口胶囊，
//                分隔线，SSH banner，上次检查时间
//      174..209  入口行：System Metrics →（进 CPU/内存/磁盘 子屏）
//      292..320  状态条
//
//  网络 IO 全在 src/lan_status.cpp 的 core1 任务，这里只轮询共享状态。
// ============================================================================

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "../ui.h"
#include "../ui_kit.h"
#include "../ui_keys.h"
#include "ui_lan.h"
#include "../../../../../src/lan_status.h"

lv_obj_t * ui_lan = NULL;
lv_obj_t * ui_lan_back_btn = NULL;

static lv_obj_t * srv_rtt_lbl = NULL;      // ping RTT
static lv_obj_t * srv_chip[3];             // 端口胶囊 22/80/443
static lv_obj_t * srv_banner_lbl = NULL;
static lv_obj_t * srv_checked_lbl = NULL;  // 上次检查时间
static lv_obj_t * srv_btn = NULL;          // Refresh（标题行）
static lv_obj_t * status_lbl = NULL;
static lv_timer_t * lan_timer = NULL;

static uint8_t last_srv_seq = 0xFF;
static char    last_banner[40];
static char    last_check[24];
static int     last_sec = -1;

#define LAN_CARD_SRV_Y  UIK_CONTENT_Y     // 38
#define LAN_CARD_SRV_H  132
#define LAN_ROW_Y       (LAN_CARD_SRV_Y + LAN_CARD_SRV_H + 4)  // 174
#define LAN_ROW_H       35

// ---------------------------------------------------------------------------
static void back_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_Screen1_screen_init);
}

static void lan_key_cb(ui_key_t key)
{
    if (lv_scr_act() != ui_lan) {
        ui_keys_auto_nav(key);
        return;
    }
    if (key == UI_KEY_ESC || key == UI_KEY_ENTER) {
        _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_Screen1_screen_init);
    }
}

static void refresh_btn_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lan_server_check_start();
}

// 进入系统指标子屏（CPU / 内存 / 磁盘）
static void metrics_row_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    _ui_screen_change(&ui_sys, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_sys_screen_init);
}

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

// 端口胶囊：开=绿底深字，关=灰底暗字
static void chip_set(lv_obj_t * chip, bool open)
{
    if (chip == NULL) return;
    lv_obj_set_style_bg_color(chip,
        lv_color_hex(open ? UIK_C_OK_TEXT : UIK_C_NEUTRAL), LV_STATE_DEFAULT);
    lv_obj_t * lbl = lv_obj_get_child(chip, 0);
    if (lbl) {
        lv_obj_set_style_text_color(lbl,
            lv_color_hex(open ? 0x102010 : UIK_C_TEXT_FAINT), LV_STATE_DEFAULT);
    }
}

static void lan_refresh(void)
{
    // ---- 服务器卡：seq 变了说明一轮检查完成 ----
    if (g_lan_server.seq != last_srv_seq) {
        last_srv_seq = g_lan_server.seq;

        char buf[40];
        if (g_lan_server.ping_rtt > 0) {
            snprintf(buf, sizeof(buf), "%u ms", (unsigned)g_lan_server.ping_rtt);
        } else {
            snprintf(buf, sizeof(buf), "down");
        }
        lv_label_set_text(srv_rtt_lbl, buf);
        lv_obj_set_style_text_color(srv_rtt_lbl,
            lv_color_hex(g_lan_server.ping_rtt > 0 ? UIK_C_TEXT : UIK_C_ERR_TEXT),
            LV_STATE_DEFAULT);

        chip_set(srv_chip[0], g_lan_server.ssh_open);
        chip_set(srv_chip[1], g_lan_server.http_open);
        chip_set(srv_chip[2], g_lan_server.https_open);

        // 剥掉 "SSH-2.0-" 协议前缀（服务软件版本才是重点），12pt 下才放得下
        const char* b = g_lan_server.ssh_banner;
        if (strncmp(b, "SSH-2.0-", 8) == 0) b += 8;
        set_text_once(srv_banner_lbl, last_banner, sizeof(last_banner),
                      b[0] ? b : "(no ssh banner)");

        // 上次检查时间
        time_t now = time(NULL);
        struct tm t;
        if (localtime_r(&now, &t) != NULL) {
            char b[24];
            strftime(b, sizeof(b), "checked %H:%M:%S", &t);
            set_text_once(srv_checked_lbl, last_check, sizeof(last_check), b);
        }
    }
    if (srv_btn) {
        lv_label_set_text(lv_obj_get_child(srv_btn, 0),
                          g_lan_server.state ? "Wait.." : "Refresh");
    }

    // ---- 状态条时间（秒变才重绘）----
    time_t now = time(NULL);
    struct tm t;
    if (localtime_r(&now, &t) != NULL && t.tm_sec != last_sec && status_lbl) {
        last_sec = t.tm_sec;
        char b[24];
        strftime(b, sizeof(b), "SERVER  " LV_SYMBOL_BULLET "  %H:%M:%S", &t);
        lv_label_set_text(status_lbl, b);
    }
}

static void timer_cb(lv_timer_t * t)
{
    (void)t;
    lan_refresh();
}

// ---------------------------------------------------------------------------
void ui_lan_screen_init(void)
{
    ui_lan = uik_screen_init();

    uik_topbar(ui_lan, "", NULL, back_cb, NULL, &ui_lan_back_btn, NULL);

    // ---- 服务器卡 ----
    lv_obj_t * srv = uik_panel(ui_lan, UIK_LEFT, LAN_CARD_SRV_Y,
                               UIK_CONTENT_W, LAN_CARD_SRV_H);
    uik_accent_bar(srv, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_LAN);

    // 标题行：IP 左，Refresh 右
    lv_obj_t * cap = uik_label(srv, LAN_SERVER_IP, 0, 0,
                               UIK_C_TEXT, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 2, 7);
    lv_obj_set_width(cap, 140);

    srv_btn = uik_btn(srv, "Refresh", 0, 0, 62, 24, UIK_C_PRIMARY);
    lv_obj_align(srv_btn, LV_ALIGN_TOP_RIGHT, -4, 4);
    lv_obj_add_event_cb(srv_btn, refresh_btn_cb, LV_EVENT_CLICKED, NULL);

    // PING 行：标签 + 值 + 端口胶囊（同一行）
    lv_obj_t * ping_cap = uik_label(srv, "PING", 0, 0,
                                    UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(ping_cap, LV_ALIGN_TOP_LEFT, 2, 44);

    srv_rtt_lbl = lv_label_create(srv);
    lv_label_set_text(srv_rtt_lbl, "--");
    lv_obj_set_style_text_font(srv_rtt_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(srv_rtt_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(srv_rtt_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(srv_rtt_lbl, LV_ALIGN_TOP_LEFT, 48, 44);

    // 端口胶囊 22 / 80 / 443（右端横排）
    for (int i = 0; i < 3; i++) {
        static const char* names[3] = { "22", "80", "443" };
        lv_obj_t * chip = lv_obj_create(srv);
        lv_obj_remove_style_all(chip);
        lv_obj_set_size(chip, 34, 18);
        lv_obj_align(chip, LV_ALIGN_TOP_RIGHT, -4 - (2 - i) * 38, 42);
        lv_obj_set_style_radius(chip, 9, LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(chip, lv_color_hex(UIK_C_NEUTRAL), LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, LV_STATE_DEFAULT);
        lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t * lbl = lv_label_create(chip);
        lv_label_set_text(lbl, names[i]);
        lv_obj_set_style_text_font(lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(lbl, lv_color_hex(UIK_C_TEXT_FAINT), LV_STATE_DEFAULT);
        lv_obj_center(lbl);
        srv_chip[i] = chip;
    }

    // 分隔线
    uik_separator(srv, 0, 76, UIK_CONTENT_W - 10);

    // SSH banner：全宽单行，超长自动省略号（绝不溢出卡片）
    srv_banner_lbl = lv_label_create(srv);
    lv_label_set_text(srv_banner_lbl, "(no ssh banner)");
    lv_obj_set_style_text_font(srv_banner_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(srv_banner_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(srv_banner_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_width(srv_banner_lbl, UIK_CONTENT_W - 6);
    lv_label_set_long_mode(srv_banner_lbl, LV_LABEL_LONG_DOT);
    lv_obj_align(srv_banner_lbl, LV_ALIGN_TOP_LEFT, 2, 88);

    // 上次检查时间
    srv_checked_lbl = lv_label_create(srv);
    lv_label_set_text(srv_checked_lbl, "");
    lv_obj_set_style_text_font(srv_checked_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(srv_checked_lbl, lv_color_hex(UIK_C_TEXT_FAINT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(srv_checked_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(srv_checked_lbl, LV_ALIGN_TOP_LEFT, 2, 112);

    // ---- 入口行：System Metrics ----
    uik_menu_row(ui_lan, UIK_LEFT, LAN_ROW_Y, UIK_CONTENT_W, LAN_ROW_H,
                 "System Metrics", UIK_C_SURFACE, metrics_row_cb, NULL);

    // ---- 状态条 ----
    status_lbl = uik_status_bar(ui_lan);
    lv_label_set_text(status_lbl, "SERVER  " LV_SYMBOL_BULLET);
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(UIK_C_TEXT_DIM), LV_STATE_DEFAULT);

    // 进屏自动查一次服务器
    last_srv_seq = g_lan_server.seq;
    lan_server_check_start();

    if (lan_timer == NULL) {
        lan_timer = lv_timer_create(timer_cb, 500, NULL);
    }
    lan_refresh();

    ui_keys_set_handler(lan_key_cb);
}

void ui_lan_screen_destroy(void)
{
    if (lan_timer != NULL) {
        lv_timer_del(lan_timer);
        lan_timer = NULL;
    }
    if (ui_lan) lv_obj_del(ui_lan);
    ui_lan = NULL;
    ui_lan_back_btn = NULL;
    srv_rtt_lbl = NULL;
    srv_chip[0] = srv_chip[1] = srv_chip[2] = NULL;
    srv_banner_lbl = NULL;
    srv_checked_lbl = NULL;
    srv_btn = NULL;
    status_lbl = NULL;
    last_srv_seq = 0xFF;
    last_banner[0] = '\0';
    last_check[0] = '\0';
    last_sec = -1;
}
