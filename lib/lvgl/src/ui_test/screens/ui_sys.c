// ============================================================================
//  ui_sys.c - 服务器系统指标子屏（LAN / Server 下一级，紧凑版）
//
//  布局（240x320 竖屏，元素整体缩小：主数字 20pt 进标题行，条 6px）：
//      0..37     顶栏：[← back to LAN]          [Refresh]
//      38..98    CPU 卡 (60)：CPU + 20pt 数字 + load 右，条 + 值
//      102..158  内存卡 (56)：数字 + 已用/总量 右，条 + 值
//      162..218  磁盘卡 (56)
//      222..282  系统卡 (60)：uptime / procs / 内核版本
//      292..320  状态条
//
//  数据来自 src/lan_status.cpp 的 g_lan_sys（HTTP 拉 Debian 上的
//  tools/status_server.py），500ms 轮询 seq 变化重绘。
// ============================================================================

#include <stdio.h>
#include <string.h>

#include "../ui.h"
#include "../ui_kit.h"
#include "../ui_keys.h"
#include "ui_sys.h"
#include "ui_lan.h"
#include "../../../../../src/lan_status.h"

lv_obj_t * ui_sys = NULL;

static lv_obj_t * cpu_pct_lbl = NULL;
static lv_obj_t * cpu_bar = NULL;
static lv_obj_t * cpu_val_lbl = NULL;
static lv_obj_t * load_lbl = NULL;
static lv_obj_t * mem_pct_lbl = NULL;
static lv_obj_t * mem_bar = NULL;
static lv_obj_t * mem_val_lbl = NULL;
static lv_obj_t * mem_detail_lbl = NULL;
static lv_obj_t * disk_pct_lbl = NULL;
static lv_obj_t * disk_bar = NULL;
static lv_obj_t * disk_val_lbl = NULL;
static lv_obj_t * up_lbl = NULL;
static lv_obj_t * kernel_lbl = NULL;
static lv_obj_t * procs_lbl = NULL;
static lv_obj_t * status_lbl = NULL;
static lv_timer_t * sys_timer = NULL;

static uint8_t last_seq = 0xFF;
static bool    last_fetching = false;
static bool    last_ok = false;

#define SYS_CPU_Y   UIK_CONTENT_Y                 // 38
#define SYS_CPU_H   60
#define SYS_MEM_Y   (SYS_CPU_Y + SYS_CPU_H + 4)   // 102
#define SYS_MEM_H   56
#define SYS_DSK_Y   (SYS_MEM_Y + SYS_MEM_H + 4)   // 162
#define SYS_DSK_H   56
#define SYS_OTH_Y   (SYS_DSK_Y + SYS_DSK_H + 4)   // 222
#define SYS_OTH_H   (UIK_STATUS_Y - 4 - SYS_OTH_Y) // 66（吃到状态条上沿）

// 细进度条（6px）+ 右端数值
static lv_obj_t * make_bar(lv_obj_t * parent, uint32_t color, int y)
{
    lv_obj_t * bar = lv_bar_create(parent);
    lv_obj_set_size(bar, UIK_CONTENT_W - 44, 6);
    lv_obj_align(bar, LV_ALIGN_TOP_LEFT, 2, y);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, lv_color_hex(UIK_C_SURFACE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(color), LV_PART_INDICATOR);
    return bar;
}

static lv_obj_t * make_val(lv_obj_t * parent, int y)
{
    lv_obj_t * lbl = lv_label_create(parent);
    lv_label_set_text(lbl, "--%");
    lv_obj_set_style_text_font(lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lbl, lv_color_hex(UIK_C_TEXT_DIM), LV_STATE_DEFAULT);
    lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(lbl, LV_ALIGN_TOP_RIGHT, -4, y);
    return lbl;
}

static void bar_set(lv_obj_t * bar, float pct, uint32_t color)
{
    if (bar == NULL) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    lv_bar_set_value(bar, (int32_t)(pct + 0.5f), LV_ANIM_ON);
    lv_obj_set_style_bg_color(bar, lv_color_hex(color), LV_PART_INDICATOR);
}

// ---------------------------------------------------------------------------
static void back_cb(lv_event_t * e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    // 回 LAN 屏（对象常驻，不重建）
    _ui_screen_change(&ui_lan, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_lan_screen_init);
}

// ESC / ENTER 回上一级（LAN 屏）
static void sys_key_cb(ui_key_t key)
{
    if (lv_scr_act() != ui_sys) {
        ui_keys_auto_nav(key);
        return;
    }
    if (key == UI_KEY_ESC || key == UI_KEY_ENTER) {
        _ui_screen_change(&ui_lan, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_lan_screen_init);
    }
}

// "3d 12h 05m"
static void fmt_uptime(uint32_t s, char* out, size_t n)
{
    uint32_t d = s / 86400; s %= 86400;
    uint32_t h = s / 3600;  s %= 3600;
    uint32_t m = s / 60;
    snprintf(out, n, "%lud %luh %02lum",
             (unsigned long)d, (unsigned long)h, (unsigned long)m);
}

static void sys_refresh(void)
{
    bool fetching = (g_lan_sys.state == 1);

    if (fetching != last_fetching) {
        last_fetching = fetching;
        if (status_lbl && fetching) {
            lv_label_set_text(status_lbl, "fetching ...");
            lv_obj_set_style_text_color(status_lbl, lv_color_hex(UIK_C_TEXT_DIM),
                                        LV_STATE_DEFAULT);
        }
    }

    if (g_lan_sys.seq == last_seq) return;
    last_seq = g_lan_sys.seq;

    if (!g_lan_sys.ok) {
        if (status_lbl) {
            lv_label_set_text(status_lbl,
                "no data - is status_server.py running?");
            lv_obj_set_style_text_color(status_lbl, lv_color_hex(UIK_C_ERR_TEXT),
                                        LV_STATE_DEFAULT);
        }
        return;
    }

    char buf[48];

    // ---- CPU（数字进标题行右侧，20pt 在下方……见布局：数字独占第二行左端）----
    if (g_lan_sys.cpu_pct >= 0) {
        snprintf(buf, sizeof(buf), "%.1f%%", (double)g_lan_sys.cpu_pct);
        lv_label_set_text(cpu_pct_lbl, buf);
        bar_set(cpu_bar, g_lan_sys.cpu_pct, UIK_ACCENT_TEMP);
        snprintf(buf, sizeof(buf), "%.0f%%", (double)g_lan_sys.cpu_pct);
        lv_label_set_text(cpu_val_lbl, buf);
    }
    if (g_lan_sys.load1 >= 0) {
        snprintf(buf, sizeof(buf), "load %.2f / %.2f / %.2f",
                 (double)g_lan_sys.load1, (double)g_lan_sys.load5,
                 (double)g_lan_sys.load15);
        lv_label_set_text(load_lbl, buf);
    }

    // ---- 内存 ----
    if (g_lan_sys.mem_pct >= 0) {
        snprintf(buf, sizeof(buf), "%.1f%%", (double)g_lan_sys.mem_pct);
        lv_label_set_text(mem_pct_lbl, buf);
        bar_set(mem_bar, g_lan_sys.mem_pct, UIK_ACCENT_LAN);
        snprintf(buf, sizeof(buf), "%.0f%%", (double)g_lan_sys.mem_pct);
        lv_label_set_text(mem_val_lbl, buf);
        snprintf(buf, sizeof(buf), "%lu / %lu MB",
                 (unsigned long)g_lan_sys.mem_used_mb,
                 (unsigned long)g_lan_sys.mem_total_mb);
        lv_label_set_text(mem_detail_lbl, buf);
    }

    // ---- 磁盘 ----
    if (g_lan_sys.disk_pct >= 0) {
        snprintf(buf, sizeof(buf), "%.1f%%", (double)g_lan_sys.disk_pct);
        lv_label_set_text(disk_pct_lbl, buf);
        bar_set(disk_bar, g_lan_sys.disk_pct, UIK_ACCENT_CHIP);
        snprintf(buf, sizeof(buf), "%.0f%%", (double)g_lan_sys.disk_pct);
        lv_label_set_text(disk_val_lbl, buf);
    }

    // ---- 系统 ----
    if (g_lan_sys.uptime_s > 0) {
        char up[24];
        fmt_uptime(g_lan_sys.uptime_s, up, sizeof(up));
        snprintf(buf, sizeof(buf), "up %s", up);
        lv_label_set_text(up_lbl, buf);
    }
    if (g_lan_sys.procs > 0) {
        snprintf(buf, sizeof(buf), "procs %lu", (unsigned long)g_lan_sys.procs);
        lv_label_set_text(procs_lbl, buf);
    }

    if (status_lbl) {
        lv_label_set_text(status_lbl, "server " LAN_SERVER_IP "  " LV_SYMBOL_OK);
        lv_obj_set_style_text_color(status_lbl, lv_color_hex(UIK_C_TEXT_DIM),
                                    LV_STATE_DEFAULT);
    }
}

static void timer_cb(lv_timer_t * t)
{
    (void)t;
    sys_refresh();

    // 自动刷新：每 2s 拉一次（服务端 1s 采样，拉太频繁没意义）
    static uint32_t last_fetch_ms = 0;
    uint32_t now = millis();
    if (now - last_fetch_ms >= 2000) {
        last_fetch_ms = now;
        lan_sys_start();
    }
}

// ---------------------------------------------------------------------------
void ui_sys_screen_init(void)
{
    ui_sys = uik_screen_init();

    // 无右侧按钮：数据每 2s 自动拉（见 timer_cb）
    uik_topbar(ui_sys, "", NULL, back_cb, NULL, NULL, NULL);

    // ---- CPU 卡（60）：标题行 + 20pt 数字行 + 细条 ----
    lv_obj_t * cpu = uik_panel(ui_sys, UIK_LEFT, SYS_CPU_Y, UIK_CONTENT_W, SYS_CPU_H);
    uik_accent_bar(cpu, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_TEMP);

    lv_obj_t * cap1 = uik_label(cpu, "CPU", 0, 0,
                                UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap1, LV_ALIGN_TOP_LEFT, 2, 5);
    load_lbl = uik_label(cpu, "load -- / -- / --", 0, 0,
                         UIK_C_TEXT_FAINT, UIK_FONT_BODY, LV_TEXT_ALIGN_RIGHT);
    lv_obj_align(load_lbl, LV_ALIGN_TOP_RIGHT, -4, 5);

    cpu_pct_lbl = lv_label_create(cpu);
    lv_label_set_text(cpu_pct_lbl, "--%");
    lv_obj_set_style_text_font(cpu_pct_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(cpu_pct_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(cpu_pct_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(cpu_pct_lbl, LV_ALIGN_TOP_LEFT, 2, 18);

    cpu_bar = make_bar(cpu, UIK_ACCENT_TEMP, 40);
    cpu_val_lbl = make_val(cpu, 36);

    // ---- 内存卡（56）----
    lv_obj_t * mem = uik_panel(ui_sys, UIK_LEFT, SYS_MEM_Y, UIK_CONTENT_W, SYS_MEM_H);
    uik_accent_bar(mem, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_LAN);

    lv_obj_t * cap2 = uik_label(mem, "MEMORY", 0, 0,
                                UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap2, LV_ALIGN_TOP_LEFT, 2, 5);
    mem_detail_lbl = uik_label(mem, "-- / -- MB", 0, 0,
                               UIK_C_TEXT_FAINT, UIK_FONT_BODY, LV_TEXT_ALIGN_RIGHT);
    lv_obj_align(mem_detail_lbl, LV_ALIGN_TOP_RIGHT, -4, 5);

    mem_pct_lbl = lv_label_create(mem);
    lv_label_set_text(mem_pct_lbl, "--%");
    lv_obj_set_style_text_font(mem_pct_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(mem_pct_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(mem_pct_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(mem_pct_lbl, LV_ALIGN_TOP_LEFT, 2, 18);

    mem_bar = make_bar(mem, UIK_ACCENT_LAN, 38);
    mem_val_lbl = make_val(mem, 34);

    // ---- 磁盘卡（56）----
    lv_obj_t * dsk = uik_panel(ui_sys, UIK_LEFT, SYS_DSK_Y, UIK_CONTENT_W, SYS_DSK_H);
    uik_accent_bar(dsk, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_CHIP);

    lv_obj_t * cap3 = uik_label(dsk, "DISK  " LV_SYMBOL_BULLET "  /", 0, 0,
                                UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap3, LV_ALIGN_TOP_LEFT, 2, 5);

    disk_pct_lbl = lv_label_create(dsk);
    lv_label_set_text(disk_pct_lbl, "--%");
    lv_obj_set_style_text_font(disk_pct_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(disk_pct_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(disk_pct_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(disk_pct_lbl, LV_ALIGN_TOP_LEFT, 2, 18);

    disk_bar = make_bar(dsk, UIK_ACCENT_CHIP, 38);
    disk_val_lbl = make_val(dsk, 34);

    // ---- 系统卡（66，吃到状态条上沿）----
    lv_obj_t * oth = uik_panel(ui_sys, UIK_LEFT, SYS_OTH_Y, UIK_CONTENT_W, SYS_OTH_H);
    uik_accent_bar(oth, 0, 0, UIK_CONTENT_W - 10, UIK_ACCENT_HUM);

    lv_obj_t * cap4 = uik_label(oth, "SYSTEM", 0, 0,
                                UIK_C_TEXT_DIM, UIK_FONT_BODY, LV_TEXT_ALIGN_LEFT);
    lv_obj_align(cap4, LV_ALIGN_TOP_LEFT, 2, 5);
    procs_lbl = uik_label(oth, "procs --", 0, 0,
                          UIK_C_TEXT_FAINT, UIK_FONT_BODY, LV_TEXT_ALIGN_RIGHT);
    lv_obj_align(procs_lbl, LV_ALIGN_TOP_RIGHT, -4, 5);

    up_lbl = lv_label_create(oth);
    lv_label_set_text(up_lbl, "up --");
    lv_obj_set_style_text_font(up_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(up_lbl, lv_color_hex(UIK_C_TEXT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(up_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(up_lbl, LV_ALIGN_TOP_LEFT, 2, 22);

    kernel_lbl = lv_label_create(oth);
    lv_label_set_text(kernel_lbl, "Debian 12 (kernel 6.12)");
    lv_obj_set_style_text_font(kernel_lbl, UIK_FONT_BODY, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(kernel_lbl, lv_color_hex(UIK_C_TEXT_FAINT), LV_STATE_DEFAULT);
    lv_obj_clear_flag(kernel_lbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(kernel_lbl, LV_ALIGN_TOP_LEFT, 2, 44);

    // ---- 状态条 ----
    status_lbl = uik_status_bar(ui_sys);
    lv_label_set_text(status_lbl, "server " LAN_SERVER_IP);
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(UIK_C_TEXT_DIM), LV_STATE_DEFAULT);

    // 进屏自动拉一次
    last_seq = g_lan_sys.seq;
    lan_sys_start();

    if (sys_timer == NULL) {
        sys_timer = lv_timer_create(timer_cb, 500, NULL);
    }
    sys_refresh();

    ui_keys_set_handler(sys_key_cb);
}

void ui_sys_screen_destroy(void)
{
    if (sys_timer != NULL) {
        lv_timer_del(sys_timer);
        sys_timer = NULL;
    }
    if (ui_sys) lv_obj_del(ui_sys);
    ui_sys = NULL;
    cpu_pct_lbl = NULL;
    cpu_bar = NULL;
    cpu_val_lbl = NULL;
    load_lbl = NULL;
    mem_pct_lbl = NULL;
    mem_bar = NULL;
    mem_val_lbl = NULL;
    mem_detail_lbl = NULL;
    disk_pct_lbl = NULL;
    disk_bar = NULL;
    disk_val_lbl = NULL;
    up_lbl = NULL;
    kernel_lbl = NULL;
    procs_lbl = NULL;
    status_lbl = NULL;
    last_seq = 0xFF;
    last_fetching = false;
    last_ok = false;
}
