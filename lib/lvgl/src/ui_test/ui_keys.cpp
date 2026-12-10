// ui_keys.cpp - 物理按键 → 语义键分发 + 通用焦点导航

#include "ui_keys.h"

#include "lvgl.h"

static ui_key_handler_t s_handler = nullptr;

/* ---------------- 通用焦点导航 ----------------
 * 目标：任何屏幕都能用按键选中/触发可点控件，不需要每个屏单独写代码。
 * 做法：遍历当前活动屏幕，收集所有带 CLICKABLE 的按钮类对象（lv_btn 派生：
 *       普通按钮、列表行、开关），按上下左右移动焦点，ENTER 触发 CLICKED。
 */

#define AUTO_MAX 32

static lv_obj_t * s_focus_scr = nullptr;   // 焦点列表对应的屏幕
static lv_obj_t * s_focus_obj = nullptr;   // 当前聚焦控件
static lv_obj_t * s_focus_list[AUTO_MAX];
static int s_focus_count = 0;
static int s_focus_index = 0;

static void focus_clear(void)
{
    if (s_focus_obj == nullptr) return;

    if (lv_obj_is_valid(s_focus_obj)) {
        lv_obj_set_style_border_width(s_focus_obj, 0, LV_STATE_DEFAULT);
    }
    s_focus_obj = nullptr;
}

static void focus_apply(int index)
{
    if (index < 0 || index >= s_focus_count) return;

    focus_clear();
    s_focus_obj = s_focus_list[index];
    if (s_focus_obj == nullptr || !lv_obj_is_valid(s_focus_obj)) {
        s_focus_obj = nullptr;
        return;
    }

    lv_obj_set_style_border_width(s_focus_obj, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(s_focus_obj, lv_color_hex(0x2D6CB5), LV_STATE_DEFAULT);
    lv_obj_scroll_to_view(s_focus_obj, LV_ANIM_ON);
}

/* 递归收集可点控件 */
static void collect(lv_obj_t * obj, int depth)
{
    if (obj == nullptr || depth > 4 || s_focus_count >= AUTO_MAX) return;

    uint32_t cnt = lv_obj_get_child_cnt(obj);

    for (uint32_t i = 0; i < cnt && s_focus_count < AUTO_MAX; i++) {
        lv_obj_t * child = lv_obj_get_child(obj, i);
        if (child == nullptr) continue;
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN)) continue;

        if (lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE) &&
            lv_obj_check_type(child, &lv_btn_class)) {
            s_focus_list[s_focus_count++] = child;
            continue;                 // 按钮内部不再往下找
        }

        collect(child, depth + 1);
    }
}

/* 屏幕变了就重建焦点表 */
static void ensure_focus_table(void)
{
    lv_obj_t * scr = lv_scr_act();

    if (scr == nullptr || !lv_obj_is_valid(scr)) {
        ui_keys_focus_reset();
        return;
    }

    if (scr == s_focus_scr && s_focus_count > 0) {
        // 屏幕上控件可能已被删除，抽查第一个，失效就重建
        if (s_focus_list[0] != nullptr && lv_obj_is_valid(s_focus_list[0])) return;
    }

    focus_clear();
    s_focus_scr = scr;
    s_focus_count = 0;
    s_focus_index = 0;

    collect(scr, 0);

    if (s_focus_count > 0) {
        focus_apply(0);
    }
}

void ui_keys_focus_reset(void)
{
    s_focus_scr = nullptr;
    s_focus_count = 0;
    s_focus_index = 0;
    s_focus_obj = nullptr;
}

/* 默认按键处理：焦点导航 */
void ui_keys_auto_nav(ui_key_t key)
{
    ensure_focus_table();

    if (s_focus_count == 0) return;

    switch (key) {
    case UI_KEY_UP:
        if (s_focus_index > 0) {
            s_focus_index--;
            focus_apply(s_focus_index);
        }
        break;

    case UI_KEY_DOWN:
        if (s_focus_index + 1 < s_focus_count) {
            s_focus_index++;
            focus_apply(s_focus_index);
        }
        break;

    case UI_KEY_ENTER:
    case UI_KEY_RIGHT: {
        lv_obj_t * obj = s_focus_list[s_focus_index];
        if (obj) lv_event_send(obj, LV_EVENT_CLICKED, nullptr);
        // 点击可能切屏，焦点表需要重建
        ui_keys_focus_reset();
        break;
    }

    case UI_KEY_LEFT:
        if (s_focus_index > 0) {
            s_focus_index--;
            focus_apply(s_focus_index);
        }
        break;

    default:
        break;
    }
}

/* ---------------- 分发 ---------------- */

ui_key_t ui_key_from_index(uint8_t idx)
{
    switch (idx) {
    case 0: return UI_KEY_UP;
    case 1: return UI_KEY_DOWN;
    case 2: return UI_KEY_LEFT;
    case 3: return UI_KEY_RIGHT;
    case 4: return UI_KEY_ENTER;
    case 5: return UI_KEY_ESC;
    default: return UI_KEY_NONE;
    }
}

void ui_keys_set_handler(ui_key_handler_t h)
{
    s_handler = h;
}

void ui_keys_dispatch(uint8_t idx, bool pressed)
{
    if (!pressed) return;                 // 只在按下沿动作

    ui_key_t key = ui_key_from_index(idx);
    if (key == UI_KEY_NONE) return;

    if (s_handler) s_handler(key);        // 屏幕自定义处理
    else ui_keys_auto_nav(key);           // 没人接管就用通用焦点导航
}
