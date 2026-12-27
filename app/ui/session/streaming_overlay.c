#include "streaming_overlay.h"
#include <limits.h>
#include <string.h>

#include "lvgl/ext/lv_dir_focus.h"
#include "lvgl/fonts/bootstrap-icons/symbols.h"

#include "app.h"
#include "ui/app_ui.h"
#include "backend/stream_manager.h"
#include "session.h"

// Keep the legends and SDL scancodes in the same order. The host interprets
// the scancodes using its own keyboard layout (these legends are US QWERTY).
#define KEYBOARD_KEYS(KEY, ROW) \
    KEY("`", "~", GRAVE, 1) KEY("1", "!", 1, 1) KEY("2", "@", 2, 1) KEY("3", "#", 3, 1) \
    KEY("4", "$", 4, 1) KEY("5", "%", 5, 1) KEY("6", "^", 6, 1) KEY("7", "&", 7, 1) \
    KEY("8", "*", 8, 1) KEY("9", "(", 9, 1) KEY("0", ")", 0, 1) KEY("-", "_", MINUS, 1) \
    KEY("=", "+", EQUALS, 1) KEY("Backspace", "Backspace", BACKSPACE, 3) ROW() \
    KEY("Tab", "Tab", TAB, 2) KEY("q", "Q", Q, 1) KEY("w", "W", W, 1) KEY("e", "E", E, 1) KEY("r", "R", R, 1) \
    KEY("t", "T", T, 1) KEY("y", "Y", Y, 1) KEY("u", "U", U, 1) KEY("i", "I", I, 1) KEY("o", "O", O, 1) KEY("p", "P", P, 1) \
    KEY("[", "{", LEFTBRACKET, 1) KEY("]", "}", RIGHTBRACKET, 1) KEY("\\", "|", BACKSLASH, 2) ROW() \
    KEY("Esc", "Esc", ESCAPE, 2) KEY("a", "A", A, 1) KEY("s", "S", S, 1) KEY("d", "D", D, 1) KEY("f", "F", F, 1) \
    KEY("g", "G", G, 1) KEY("h", "H", H, 1) KEY("j", "J", J, 1) KEY("k", "K", K, 1) KEY("l", "L", L, 1) \
    KEY(";", ":", SEMICOLON, 1) KEY("'", "\"", APOSTROPHE, 1) KEY("Enter", "Enter", RETURN, 3) ROW() \
    KEY("Shift", "Shift", LSHIFT, 3) KEY("z", "Z", Z, 1) KEY("x", "X", X, 1) KEY("c", "C", C, 1) KEY("v", "V", V, 1) \
    KEY("b", "B", B, 1) KEY("n", "N", N, 1) KEY("m", "M", M, 1) KEY(",", "<", COMMA, 1) \
    KEY(".", ">", PERIOD, 1) KEY("/", "?", SLASH, 2) ROW() \
    KEY("Done", "Done", UNKNOWN, 3) KEY("123", "123", MODE, 2) KEY("Space", "Space", SPACE, 7) KEY("Left", "Left", LEFT, 2) \
    KEY("Up", "Up", UP, 2) KEY("Down", "Down", DOWN, 2) KEY("Right", "Right", RIGHT, 2)

#define PLAIN_KEY(plain, shifted, code, width) plain,
#define SHIFTED_KEY(plain, shifted, code, width) shifted,
#define KEY_INDEX(plain, shifted, code, width) OSK_KEY_##code,
#define SCANCODE_KEY(plain, shifted, code, width) SDL_SCANCODE_##code,
#define CAPS_KEY(plain, shifted, code, width) \
    SDL_SCANCODE_##code == SDL_SCANCODE_LSHIFT ? "CAPS" : \
    (SDL_SCANCODE_##code >= SDL_SCANCODE_A && SDL_SCANCODE_##code <= SDL_SCANCODE_Z ? shifted : plain),
#define KEY_CTRL(plain, shifted, code, width) width | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT,
#define MAP_ROW() "\n",
#define NO_ROW()
enum { KEYBOARD_KEYS(KEY_INDEX, NO_ROW) OSK_KEY_COUNT };
static const char *plain_map[] = { KEYBOARD_KEYS(PLAIN_KEY, MAP_ROW) "" };
static const char *shifted_map[] = { KEYBOARD_KEYS(SHIFTED_KEY, MAP_ROW) "" };
static const char *caps_map[] = { KEYBOARD_KEYS(CAPS_KEY, MAP_ROW) "" };
static const SDL_Scancode scancodes[OSK_KEY_COUNT] = { KEYBOARD_KEYS(SCANCODE_KEY, NO_ROW) };
static const lv_btnmatrix_ctrl_t key_controls[OSK_KEY_COUNT] = { KEYBOARD_KEYS(KEY_CTRL, NO_ROW) };
#undef KEYBOARD_KEYS
#undef PLAIN_KEY
#undef SHIFTED_KEY
#undef KEY_INDEX
#undef SCANCODE_KEY
#undef CAPS_KEY
#undef KEY_CTRL
#undef MAP_ROW
#undef NO_ROW

#define SYMBOL_KEYS(KEY, ROW) \
    KEY("1", 1, false, 1) KEY("2", 2, false, 1) KEY("3", 3, false, 1) KEY("4", 4, false, 1) \
    KEY("5", 5, false, 1) KEY("6", 6, false, 1) KEY("7", 7, false, 1) KEY("8", 8, false, 1) \
    KEY("9", 9, false, 1) KEY("0", 0, false, 1) KEY("Backspace", BACKSPACE, false, 2) ROW() \
    KEY("!", 1, true, 1) KEY("@", 2, true, 1) KEY("#", 3, true, 1) KEY("$", 4, true, 1) \
    KEY("%", 5, true, 1) KEY("^", 6, true, 1) KEY("&", 7, true, 1) KEY("*", 8, true, 1) \
    KEY("(", 9, true, 1) KEY(")", 0, true, 1) KEY("Enter", RETURN, false, 2) ROW() \
    KEY("~", GRAVE, true, 1) KEY("_", MINUS, true, 1) KEY("+", EQUALS, true, 1) \
    KEY("{", LEFTBRACKET, true, 1) KEY("}", RIGHTBRACKET, true, 1) KEY("|", BACKSLASH, true, 1) \
    KEY(":", SEMICOLON, true, 1) KEY("\"", APOSTROPHE, true, 1) KEY("<", COMMA, true, 1) \
    KEY(">", PERIOD, true, 1) KEY("?", SLASH, true, 2) ROW() \
    KEY("ABC", UNKNOWN, false, 2) KEY("Space", SPACE, false, 7) KEY("Done", ESCAPE, false, 2)
#define SYMBOL_LABEL(label, code, shift, width) label,
#define SYMBOL_ROW() "\n",
#define SYMBOL_NO_ROW()
#define SYMBOL_CODE(label, code, shift, width) {SDL_SCANCODE_##code, shift},
#define SYMBOL_CTRL(label, code, shift, width) width | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT,
static const char *symbols_map[] = { SYMBOL_KEYS(SYMBOL_LABEL, SYMBOL_ROW) "" };
static const struct { SDL_Scancode code; bool shift; } symbols[] = { SYMBOL_KEYS(SYMBOL_CODE, SYMBOL_NO_ROW) };
static const lv_btnmatrix_ctrl_t symbols_controls[] = { SYMBOL_KEYS(SYMBOL_CTRL, SYMBOL_NO_ROW) };
#undef SYMBOL_KEYS
#undef SYMBOL_LABEL
#undef SYMBOL_ROW
#undef SYMBOL_NO_ROW
#undef SYMBOL_CODE
#undef SYMBOL_CTRL

typedef enum { OSK_LOWER, OSK_SHIFT_ONCE, OSK_CAPS } osk_case_t;

typedef struct streaming_overlay_fragment_t {
    lv_fragment_t base;
    app_t *app;
    lv_obj_t *open_keyboard;
    lv_obj_t *quit;
    lv_obj_t *keys;
    lv_obj_t *shortcuts, *ps_hints, *xbox_hints;
    osk_case_t letter_case;
    bool symbols;
    bool trigger_shift;
    // The held trigger has already typed something, so releasing it isn't a tap.
    bool shift_used;
    Uint32 shift_pressed_at;
    bool playstation;
    bool have_controller;
    SDL_JoystickID left_trigger_pad, right_trigger_pad, touch_pad, nav_pad;
    lv_timer_t *nav_timer;
    uint32_t nav_key;
    int nav_x, nav_y;
    int touch_finger;
    uint16_t touch_key;
    lv_timer_t *repeat_timer;
    SDL_JoystickID repeat_pad;
    Uint8 repeat_button;
    SDL_Scancode repeat_code;
} streaming_overlay_fragment_t;

enum { TRIGGER_PRESS = 16384, TRIGGER_RELEASE = 8192 };
enum { STICK_PRESS = 18000, STICK_RELEASE = 11000, STICK_DELAY = 350, STICK_REPEAT = 85 };
enum { SHIFT_TAP_MS = 300, KEY_REPEAT_DELAY = 450, KEY_REPEAT = 70 };

static void constructor_cb(lv_fragment_t *self, void *args);
static lv_obj_t *create_obj_cb(lv_fragment_t *self, lv_obj_t *container);
static void obj_created_cb(lv_fragment_t *self, lv_obj_t *obj);
static void obj_will_delete_cb(lv_fragment_t *self, lv_obj_t *obj);
static void quit_clicked_cb(lv_event_t *e);
static void open_keyboard_cb(lv_event_t *e);
static void key_selected_cb(lv_event_t *e);
static void menu_nav_cb(lv_event_t *e);
static void resize_overlay_cb(lv_event_t *e);
static void set_keyboard_map(streaming_overlay_fragment_t *fragment, uint16_t selected);
static void activate_key(streaming_overlay_fragment_t *fragment, uint16_t selected);
static void stop_stick_navigation(streaming_overlay_fragment_t *fragment);
static void stop_key_repeat(streaming_overlay_fragment_t *fragment);
static void show_controller_shortcuts(streaming_overlay_fragment_t *fragment, bool playstation);

const lv_fragment_class_t streaming_overlay_class = {
        .constructor_cb = constructor_cb,
        .create_obj_cb = create_obj_cb,
        .obj_created_cb = obj_created_cb,
        .obj_will_delete_cb = obj_will_delete_cb,
        .instance_size = sizeof(streaming_overlay_fragment_t),
};

static void constructor_cb(lv_fragment_t *self, void *args) {
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    fragment->app = args;
    fragment->left_trigger_pad = fragment->right_trigger_pad = fragment->touch_pad = fragment->nav_pad = -1;
    fragment->repeat_pad = -1;
}

static void fill_rect(lv_draw_ctx_t *ctx, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    rect.bg_color = lv_color_white();
    lv_area_t area = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(ctx, &rect, &area);
}

// Don't use lv_draw_line (or lv_line, or underlined text) with LVGL 8.3's SDL backend: its implementation
// takes an extra bool pointer that callers never pass, so it writes through a garbage address and crashes.
static void draw_face_symbol(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target(e), &a);
    lv_coord_t d = (a.y2 - a.y1) / 4, size = 2 * d + 1;
    lv_coord_t x = (a.x1 + a.x2) / 2, left = x - d, top = (a.y1 + a.y2) / 2 - d;
    lv_coord_t stroke = LV_MAX(1, LV_DPX(2));
    bool triangle = lv_event_get_user_data(e) != NULL;
    if (triangle) {
        for (lv_coord_t row = 0; row < size; ++row) {
            lv_coord_t half = row / 2, w = LV_MIN(stroke, 2 * half + 1);
            fill_rect(ctx, x - half, top + row, w, 1);
            fill_rect(ctx, x + half - w + 1, top + row, w, 1);
        }
    } else {
        fill_rect(ctx, left, top, size, stroke);
        fill_rect(ctx, left, top, stroke, size);
        fill_rect(ctx, left + size - stroke, top, stroke, size);
    }
    fill_rect(ctx, left, top + size - stroke, size, stroke);
}

static lv_obj_t *hint_row(lv_obj_t *parent, lv_coord_t gap) {
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, gap, 0);
    return row;
}

// Draw PlayStation shapes directly, so they don't depend on the TV's fonts.
// Xbox face buttons and numbered triggers/sticks get compact keycap badges.
static void add_hint(lv_obj_t *row, const char *button, const char *action, bool face, bool triangle) {
    lv_obj_t *hint = hint_row(row, LV_DPX(4));
    lv_obj_t *badge = lv_obj_create(hint);
    lv_obj_remove_style_all(badge);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_coord_t width = LV_DPX(22);
    if (button && !face) {
        const lv_font_t *font = lv_obj_get_style_text_font(row, 0);
        width = LV_MAX(width, lv_txt_get_width(button, strlen(button), font, 0, LV_TEXT_FLAG_NONE) + LV_DPX(10));
    }
    lv_obj_set_size(badge, width, LV_DPX(22));
    lv_obj_set_style_radius(badge, face ? LV_RADIUS_CIRCLE : LV_DPX(4), 0);
    lv_obj_set_style_border_width(badge, LV_MAX(1, LV_DPX(1)), 0);
    lv_obj_set_style_border_color(badge, lv_color_white(), 0);
    lv_obj_set_style_bg_color(badge, lv_color_hex(0x243241), 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    if (button) {
        lv_obj_t *text = lv_label_create(badge);
        lv_label_set_text_static(text, button);
        lv_obj_center(text);
    } else {
        lv_obj_add_event_cb(badge, draw_face_symbol, LV_EVENT_DRAW_MAIN_END, triangle ? badge : NULL);
    }
    if (action) {
        lv_label_set_text_static(lv_label_create(hint), action);
    }
}

static void create_shortcut_hints(streaming_overlay_fragment_t *fragment, lv_obj_t *content) {
    lv_obj_t *shortcuts = fragment->shortcuts = lv_obj_create(content);
    lv_obj_remove_style_all(shortcuts);
    lv_obj_clear_flag(shortcuts, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(shortcuts, LV_PCT(100), LV_DPX(26));
    lv_obj_align(shortcuts, LV_ALIGN_BOTTOM_MID, 0, 0);
    if (fragment->app->ui->font.small) lv_obj_set_style_text_font(shortcuts, fragment->app->ui->font.small, 0);
    lv_obj_set_style_text_color(shortcuts, lv_color_white(), 0);
    lv_obj_t *ps = fragment->ps_hints = hint_row(shortcuts, LV_DPX(10));
    lv_obj_center(ps);
    add_hint(ps, NULL, "Delete", true, false);
    add_hint(ps, NULL, "Space", true, true);
    add_hint(ps, "L1/R1", "Cursor", false, false);
    add_hint(ps, "L2", "Shift", false, false);
    add_hint(ps, "R2", "Done", false, false);
    add_hint(ps, "L3", "Symbols", false, false);
    lv_obj_t *xbox = fragment->xbox_hints = hint_row(shortcuts, LV_DPX(10));
    lv_obj_center(xbox);
    add_hint(xbox, "X", "Delete", true, false);
    add_hint(xbox, "Y", "Space", true, false);
    add_hint(xbox, "LB/RB", "Cursor", false, false);
    add_hint(xbox, "LS", "Shift", false, false);
    add_hint(xbox, "LT", "Symbols", false, false);
    add_hint(xbox, "Menu", "Done", false, false);
    lv_obj_add_flag(shortcuts, LV_OBJ_FLAG_HIDDEN);
}

static void style_keys(lv_obj_t *keys, const lv_font_t *font) {
    const lv_style_selector_t item = LV_PART_ITEMS, checked = LV_PART_ITEMS | LV_STATE_CHECKED,
            focused = LV_PART_ITEMS | LV_STATE_FOCUS_KEY, pressed = LV_PART_ITEMS | LV_STATE_PRESSED;
    lv_obj_set_style_pad_ver(keys, LV_DPX(4), 0);
    lv_obj_set_style_pad_gap(keys, LV_DPX(5), 0);
    lv_obj_set_style_text_font(keys, font, item);
    lv_obj_set_style_text_color(keys, lv_color_white(), item);
    lv_obj_set_style_radius(keys, LV_DPX(4), item);
    lv_obj_set_style_bg_color(keys, lv_color_hex(0x2b3a4a), item);
    lv_obj_set_style_bg_opa(keys, LV_OPA_COVER, item);
    lv_obj_set_style_border_width(keys, LV_MAX(1, LV_DPX(1)), item);
    lv_obj_set_style_border_color(keys, lv_color_hex(0x6b7f94), item);
    // Shift and Caps Lock
    lv_obj_set_style_bg_color(keys, lv_color_hex(0x0f5f86), checked);
    lv_obj_set_style_border_color(keys, lv_color_hex(0x5cc4f2), checked);
    // The highlighted key
    lv_obj_set_style_bg_color(keys, lv_color_hex(0x1387b8), focused);
    lv_obj_set_style_border_color(keys, lv_color_white(), focused);
    lv_obj_set_style_border_width(keys, LV_DPX(2), focused);
    lv_obj_set_style_bg_color(keys, lv_color_hex(0x0c5c7f), pressed);
}

static lv_obj_t *create_obj_cb(lv_fragment_t *self, lv_obj_t *container) {
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    lv_fragment_t *session_fragment = lv_fragment_get_parent(self);
    lv_obj_t *content = lv_obj_create(container);
    lv_obj_remove_style_all(content);
    lv_obj_add_style(content, session_fragment_get_overlay_style(session_fragment), 0);
    lv_obj_set_style_pad_hor(content, LV_DPX(30), 0);
    lv_obj_add_flag(content, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *quit = fragment->quit = lv_btn_create(content);
    lv_obj_set_style_radius(quit, LV_DPX(4), 0);
    lv_obj_add_event_cb(quit, quit_clicked_cb, LV_EVENT_CLICKED, self);
    lv_obj_add_event_cb(quit, menu_nav_cb, LV_EVENT_KEY, NULL);
    lv_obj_t *quit_label = lv_label_create(quit);
    lv_obj_add_style(quit_label, &fragment->app->ui->styles.action_btn_label, 0);
    lv_label_set_text(quit_label, BS_SYMBOL_POWER);
    lv_obj_align(quit, LV_ALIGN_LEFT_MID, 0, 0);

    if (fragment->app->settings->enable_input) {
        lv_obj_t *open = fragment->open_keyboard = lv_btn_create(content);
        lv_obj_set_style_radius(open, LV_DPX(4), 0);
        lv_obj_t *label = lv_label_create(open);
        lv_label_set_text_static(label, "Keyboard");
        lv_obj_align_to(open, quit, LV_ALIGN_OUT_RIGHT_MID, LV_DPX(16), 0);
        lv_obj_add_event_cb(open, open_keyboard_cb, LV_EVENT_CLICKED, self);
        lv_obj_add_event_cb(open, menu_nav_cb, LV_EVENT_KEY, NULL);
        lv_obj_set_dir_focus_obj(quit, LV_DIR_RIGHT, open);
        lv_obj_set_dir_focus_obj(open, LV_DIR_LEFT, quit);

        lv_obj_t *keys = fragment->keys = lv_btnmatrix_create(content);
        lv_obj_set_size(keys, LV_PCT(100), LV_PCT(87));
        lv_obj_align(keys, LV_ALIGN_TOP_MID, 0, 0);
        style_keys(keys, fragment->app->ui->font.body);
        lv_obj_add_flag(keys, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(keys, key_selected_cb, LV_EVENT_VALUE_CHANGED, self);

        create_shortcut_hints(fragment, content);
    }

    lv_obj_add_event_cb(content, resize_overlay_cb, LV_EVENT_SIZE_CHANGED, self);
    return content;
}

static void obj_created_cb(lv_fragment_t *self, lv_obj_t *obj) {
    (void) obj;
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    lv_group_focus_obj(fragment->open_keyboard ? fragment->open_keyboard : fragment->quit);
}

static void obj_will_delete_cb(lv_fragment_t *self, lv_obj_t *obj) {
    (void) obj;
    stop_stick_navigation((streaming_overlay_fragment_t *) self);
    stop_key_repeat((streaming_overlay_fragment_t *) self);
}

static void quit_clicked_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    stream_manager_stop_active(fragment->app->stream_manager);
}

static void menu_nav_cb(lv_event_t *e) {
    lv_obj_focus_dir_by_key(lv_event_get_current_target(e), lv_event_get_key(e));
}

static void resize_overlay_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    stream_manager_set_overlay_height(fragment->app->stream_manager,
                                      lv_obj_get_height(lv_event_get_current_target(e)));
}

static void open_keyboard_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    lv_obj_add_flag(fragment->quit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(fragment->open_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_height(fragment->base.obj, LV_PCT(42));
    lv_obj_set_style_bg_color(fragment->base.obj, lv_color_hex(0x111a24), 0);
    lv_obj_set_style_bg_opa(fragment->base.obj, LV_OPA_COVER, 0);
    set_keyboard_map(fragment, OSK_KEY_Q);
    lv_obj_clear_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN);
    if (fragment->have_controller) {
        show_controller_shortcuts(fragment, fragment->playstation);
    }
    lv_group_focus_obj(fragment->keys);
}

bool streaming_overlay_close_keyboard(lv_fragment_t *self) {
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    if (!fragment->keys || lv_obj_has_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN)) {
        return false;
    }
    stop_stick_navigation(fragment);
    stop_key_repeat(fragment);
    fragment->letter_case = OSK_LOWER;
    fragment->trigger_shift = false;
    fragment->shift_used = true;
    fragment->symbols = false;
    fragment->touch_pad = -1;
    lv_obj_add_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(fragment->shortcuts, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->quit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->open_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_local_style_prop(fragment->base.obj, LV_STYLE_HEIGHT, 0);
    lv_obj_remove_local_style_prop(fragment->base.obj, LV_STYLE_BG_COLOR, 0);
    lv_obj_remove_local_style_prop(fragment->base.obj, LV_STYLE_BG_OPA, 0);
    lv_group_focus_obj(fragment->open_keyboard);
    return true;
}

static void set_keyboard_map(streaming_overlay_fragment_t *fragment, uint16_t selected) {
    lv_obj_t *keys = fragment->keys;
    if (fragment->symbols) {
        lv_btnmatrix_set_map(keys, symbols_map);
        lv_btnmatrix_set_ctrl_map(keys, symbols_controls);
        lv_btnmatrix_set_selected_btn(keys, selected);
        return;
    }
    bool shift = fragment->trigger_shift || fragment->letter_case == OSK_SHIFT_ONCE;
    const char **map = shift ? shifted_map : fragment->letter_case == OSK_CAPS ? caps_map : plain_map;
    lv_btnmatrix_set_map(keys, map);
    lv_btnmatrix_set_ctrl_map(keys, key_controls);
    if (shift || fragment->letter_case == OSK_CAPS) {
        lv_btnmatrix_set_btn_ctrl(keys, OSK_KEY_LSHIFT, LV_BTNMATRIX_CTRL_CHECKED);
    }
    lv_btnmatrix_set_selected_btn(keys, selected);
}

static void toggle_symbols(streaming_overlay_fragment_t *fragment) {
    fragment->symbols = !fragment->symbols;
    fragment->shift_used = true;
    fragment->letter_case = OSK_LOWER;
    fragment->touch_pad = -1;
    set_keyboard_map(fragment, fragment->symbols ? 0 : OSK_KEY_Q);
}

static void cycle_case(streaming_overlay_fragment_t *fragment, uint16_t selected) {
    fragment->letter_case = fragment->letter_case == OSK_CAPS ? OSK_LOWER : fragment->letter_case + 1;
    set_keyboard_map(fragment, selected);
}

static void key_selected_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    const uint32_t *button = lv_event_get_param(e);
    if (button && *button < OSK_KEY_COUNT) {
        activate_key(fragment, (uint16_t) *button);
    }
}

static void send_key(streaming_overlay_fragment_t *fragment, SDL_Scancode code, bool shifted) {
    fragment->shift_used = true;
    IHS_Session *session = stream_manager_active_session(fragment->app->stream_manager);
    if (!session || (shifted && !IHS_SessionSendKeyDown(session, SDL_SCANCODE_LSHIFT))) {
        return;
    }
    if (IHS_SessionSendKeyDown(session, code)) {
        IHS_SessionSendKeyUp(session, code);
    }
    if (shifted) {
        IHS_SessionSendKeyUp(session, SDL_SCANCODE_LSHIFT);
    }
}

static void activate_key(streaming_overlay_fragment_t *fragment, uint16_t selected) {
    if (!stream_manager_is_overlay_opened(fragment->app->stream_manager)) {
        return;
    }
    fragment->shift_used = true;
    if (fragment->symbols) {
        if (selected >= sizeof(symbols) / sizeof(*symbols)) {
            return;
        }
        SDL_Scancode code = symbols[selected].code;
        if (code == SDL_SCANCODE_UNKNOWN) {
            toggle_symbols(fragment);
        } else if (code == SDL_SCANCODE_ESCAPE) {
            streaming_overlay_close_keyboard(&fragment->base);
        } else {
            send_key(fragment, code, symbols[selected].shift);
        }
        return;
    }
    if (selected >= OSK_KEY_COUNT) {
        return;
    }
    SDL_Scancode code = scancodes[selected];
    if (code == SDL_SCANCODE_UNKNOWN) {
        streaming_overlay_close_keyboard(&fragment->base);
    } else if (selected == OSK_KEY_MODE) {
        toggle_symbols(fragment);
    } else if (code == SDL_SCANCODE_LSHIFT) {
        cycle_case(fragment, selected);
    } else {
        bool letter = code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z;
        bool shifted = fragment->trigger_shift || fragment->letter_case == OSK_SHIFT_ONCE ||
                       (fragment->letter_case == OSK_CAPS && letter);
        send_key(fragment, code, shifted);
        if (fragment->letter_case == OSK_SHIFT_ONCE) {
            fragment->letter_case = OSK_LOWER;
            set_keyboard_map(fragment, selected);
        }
    }
}

#if SDL_VERSION_ATLEAST(2, 0, 14)
static uint16_t key_at_touch(lv_obj_t *keys, float x, float y) {
    if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1)) {
        return LV_BTNMATRIX_BTN_NONE;
    }
    lv_obj_update_layout(keys);
    const lv_btnmatrix_t *matrix = (const lv_btnmatrix_t *) keys;
    lv_coord_t px = (lv_coord_t) (x * (lv_obj_get_width(keys) - 1));
    lv_coord_t py = (lv_coord_t) (y * (lv_obj_get_height(keys) - 1));
    uint16_t nearest = LV_BTNMATRIX_BTN_NONE;
    int best = INT_MAX;
    // The pinned LVGL exposes its laid-out rectangles in object-relative coordinates.
    // Use their edges so the wide Space key and narrow letter keys all feel natural.
    for (uint16_t i = 0; i < matrix->btn_cnt; ++i) {
        const lv_area_t *area = &matrix->button_areas[i];
        int dx = LV_MAX(0, LV_MAX(area->x1 - px, px - area->x2));
        int dy = LV_MAX(0, LV_MAX(area->y1 - py, py - area->y2));
        int distance = dx + dy;
        if (distance < best) {
            nearest = i;
            best = distance;
        }
    }
    return nearest;
}
#endif

static bool is_playstation(SDL_JoystickID id) {
    SDL_GameController *controller = SDL_GameControllerFromInstanceID(id);
    if (!controller) {
        return false;
    }
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (SDL_GameControllerGetType(controller) == SDL_CONTROLLER_TYPE_PS5) {
        return true;
    }
#endif
    // Also covers DualSense variants whose SDL controller type is generic.
    return SDL_GameControllerGetVendor(controller) == 0x054c;
}

static void show_controller_shortcuts(streaming_overlay_fragment_t *fragment, bool playstation) {
    fragment->have_controller = true;
    fragment->playstation = playstation;
    lv_obj_add_flag(playstation ? fragment->xbox_hints : fragment->ps_hints, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(playstation ? fragment->ps_hints : fragment->xbox_hints, LV_OBJ_FLAG_HIDDEN);
    if (!lv_obj_has_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(fragment->shortcuts, LV_OBJ_FLAG_HIDDEN);
    }
}

static void stop_stick_navigation(streaming_overlay_fragment_t *fragment) {
    if (fragment->nav_timer) {
        lv_timer_del(fragment->nav_timer);
        fragment->nav_timer = NULL;
    }
    fragment->nav_pad = -1;
    fragment->nav_key = 0;
    fragment->nav_x = fragment->nav_y = 0;
}

static void stop_key_repeat(streaming_overlay_fragment_t *fragment) {
    if (fragment->repeat_timer) {
        lv_timer_del(fragment->repeat_timer);
        fragment->repeat_timer = NULL;
    }
    fragment->repeat_pad = -1;
}

static void key_repeat_cb(lv_timer_t *timer) {
    streaming_overlay_fragment_t *fragment = timer->user_data;
    lv_timer_set_period(timer, KEY_REPEAT);
    send_key(fragment, fragment->repeat_code, false);
}

static void start_key_repeat(streaming_overlay_fragment_t *fragment, const SDL_ControllerButtonEvent *button,
                             SDL_Scancode code) {
    stop_key_repeat(fragment);
    fragment->repeat_pad = button->which;
    fragment->repeat_button = button->button;
    fragment->repeat_code = code;
    send_key(fragment, code, false);
    fragment->repeat_timer = lv_timer_create(key_repeat_cb, KEY_REPEAT_DELAY, fragment);
}

// Hold the trigger for temporary Shift. A quick tap instead acts like the on-screen
// Shift key: next letter only, then Caps Lock, then lowercase.
static void set_trigger_shift(streaming_overlay_fragment_t *fragment, bool down) {
    if (down) {
        if (fragment->symbols) toggle_symbols(fragment);
        fragment->shift_used = false;
        fragment->shift_pressed_at = SDL_GetTicks();
    }
    fragment->trigger_shift = down;
    if (!down && !fragment->shift_used && SDL_GetTicks() - fragment->shift_pressed_at < SHIFT_TAP_MS) {
        cycle_case(fragment, lv_btnmatrix_get_selected_btn(fragment->keys));
    } else if (!fragment->symbols) {
        set_keyboard_map(fragment, lv_btnmatrix_get_selected_btn(fragment->keys));
    }
}

static void move_highlight(streaming_overlay_fragment_t *fragment) {
    lv_group_focus_obj(fragment->keys);
    lv_obj_add_state(fragment->keys, LV_STATE_FOCUS_KEY);
    lv_event_send(fragment->keys, LV_EVENT_KEY, &fragment->nav_key);
}

static void stick_repeat_cb(lv_timer_t *timer) {
    streaming_overlay_fragment_t *fragment = timer->user_data;
    lv_timer_set_period(timer, STICK_REPEAT);
    move_highlight(fragment);
}

static bool handle_stick(streaming_overlay_fragment_t *fragment, const SDL_ControllerAxisEvent *axis) {
    if (fragment->nav_pad >= 0 && fragment->nav_pad != axis->which) {
        return true;
    }
    int step = fragment->nav_pad < 0 ? STICK_PRESS : STICK_RELEASE;
    if (abs(axis->value) < step && fragment->nav_pad < 0) {
        return true;
    }
    fragment->nav_pad = axis->which;
    if (axis->axis == SDL_CONTROLLER_AXIS_LEFTX) fragment->nav_x = axis->value;
    else fragment->nav_y = axis->value;
    int x = abs(fragment->nav_x), y = abs(fragment->nav_y);
    if (LV_MAX(x, y) <= STICK_RELEASE) {
        stop_stick_navigation(fragment);
    } else if (LV_MAX(x, y) >= STICK_PRESS) {
        uint32_t key = x >= y ? (fragment->nav_x < 0 ? LV_KEY_LEFT : LV_KEY_RIGHT) :
                               (fragment->nav_y < 0 ? LV_KEY_UP : LV_KEY_DOWN);
        if (key != fragment->nav_key) {
            fragment->nav_key = key;
            move_highlight(fragment);
            if (fragment->nav_timer) {
                lv_timer_set_period(fragment->nav_timer, STICK_DELAY);
                lv_timer_reset(fragment->nav_timer);
            } else {
                fragment->nav_timer = lv_timer_create(stick_repeat_cb, STICK_DELAY, fragment);
            }
        }
    }
    return true;
}

bool streaming_overlay_handle_controller(lv_fragment_t *self, const SDL_Event *event) {
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    lv_obj_t *keys = fragment->keys;
    if (!keys || lv_obj_has_flag(keys, LV_OBJ_FLAG_HIDDEN)) {
        if (keys && event->type == SDL_CONTROLLERBUTTONDOWN) {
            show_controller_shortcuts(fragment, is_playstation(event->cbutton.which));
        }
        // A trigger may still be down after Done; don't re-arm it until it
        // actually comes back up, even if the keyboard closes in between.
        if (event->type == SDL_CONTROLLERAXISMOTION && event->caxis.value <= TRIGGER_RELEASE) {
            if (event->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT && fragment->left_trigger_pad == event->caxis.which) {
                fragment->left_trigger_pad = -1;
            }
            if (event->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT && fragment->right_trigger_pad == event->caxis.which) {
                fragment->right_trigger_pad = -1;
            }
        } else if (event->type == SDL_CONTROLLERDEVICEREMOVED) {
            if (fragment->left_trigger_pad == event->cdevice.which) fragment->left_trigger_pad = -1;
            if (fragment->right_trigger_pad == event->cdevice.which) fragment->right_trigger_pad = -1;
        }
        return false;
    }
    switch (event->type) {
        case SDL_CONTROLLERAXISMOTION: {
            const SDL_ControllerAxisEvent *axis = &event->caxis;
            if (axis->axis == SDL_CONTROLLER_AXIS_LEFTX || axis->axis == SDL_CONTROLLER_AXIS_LEFTY) {
                return handle_stick(fragment, axis);
            }
            bool left = axis->axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT;
            if (!left && axis->axis != SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                return false;
            }
            // PlayStation: L2 is Shift and R2 submits. Xbox: LT toggles symbols and RT is unused.
            bool playstation = is_playstation(axis->which);
            if (!left && !playstation) {
                return false;
            }
            SDL_JoystickID *owner = left ? &fragment->left_trigger_pad : &fragment->right_trigger_pad;
            if (*owner < 0 && axis->value >= TRIGGER_PRESS) {
                *owner = axis->which;
                show_controller_shortcuts(fragment, playstation);
                if (!left) {
                    send_key(fragment, SDL_SCANCODE_RETURN, false);
                    streaming_overlay_close_keyboard(self);
                } else if (playstation) {
                    set_trigger_shift(fragment, true);
                } else {
                    toggle_symbols(fragment);
                }
            } else if (*owner == axis->which && axis->value <= TRIGGER_RELEASE) {
                *owner = -1;
                // Not set if the keyboard was closed and reopened with the trigger still held.
                if (left && fragment->trigger_shift) {
                    set_trigger_shift(fragment, false);
                }
            }
            return true;
        }
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            bool down = event->type == SDL_CONTROLLERBUTTONDOWN;
            bool playstation = is_playstation(event->cbutton.which);
            if (down) {
                show_controller_shortcuts(fragment, playstation);
            }
            SDL_Scancode shortcut;
            switch (event->cbutton.button) {
                case SDL_CONTROLLER_BUTTON_X:
                    shortcut = SDL_SCANCODE_BACKSPACE;
                    break;
                case SDL_CONTROLLER_BUTTON_Y:
                    shortcut = SDL_SCANCODE_SPACE;
                    break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    shortcut = SDL_SCANCODE_LEFT;
                    break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                    shortcut = SDL_SCANCODE_RIGHT;
                    break;
                case SDL_CONTROLLER_BUTTON_START:
                    if (down) {
                        send_key(fragment, SDL_SCANCODE_RETURN, false);
                        streaming_overlay_close_keyboard(self);
                    }
                    return true;
                case SDL_CONTROLLER_BUTTON_LEFTSTICK:
                    if (down && playstation) {
                        toggle_symbols(fragment);
                    } else if (down) {
                        if (fragment->symbols) toggle_symbols(fragment);
                        cycle_case(fragment, lv_btnmatrix_get_selected_btn(keys));
                    }
                    return true;
                case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
                    if (!playstation) return false;
                    if (down) toggle_symbols(fragment);
                    return true;
#if SDL_VERSION_ATLEAST(2, 0, 14)
                case SDL_CONTROLLER_BUTTON_TOUCHPAD:
                    if (down && fragment->touch_pad == event->cbutton.which) {
                        activate_key(fragment, fragment->touch_key);
                    }
                    return true;
#endif
                default:
                    return false;
            }
            if (down) {
                start_key_repeat(fragment, &event->cbutton, shortcut);
            } else if (fragment->repeat_pad == event->cbutton.which &&
                       fragment->repeat_button == event->cbutton.button) {
                stop_key_repeat(fragment);
            }
            return true;
        }
#if SDL_VERSION_ATLEAST(2, 0, 14)
        case SDL_CONTROLLERTOUCHPADDOWN:
        case SDL_CONTROLLERTOUCHPADMOTION:
        case SDL_CONTROLLERTOUCHPADUP: {
            const SDL_ControllerTouchpadEvent *touch = &event->ctouchpad;
            if (touch->touchpad != 0) {
                return false;
            }
            if (event->type == SDL_CONTROLLERTOUCHPADDOWN && fragment->touch_pad < 0) {
                fragment->touch_pad = touch->which;
                fragment->touch_finger = touch->finger;
            }
            if (fragment->touch_pad != touch->which || fragment->touch_finger != touch->finger) {
                return true;
            }
            if (event->type == SDL_CONTROLLERTOUCHPADUP) {
                fragment->touch_pad = -1;
            } else {
                fragment->touch_key = key_at_touch(keys, touch->x, touch->y);
                if (fragment->touch_key != LV_BTNMATRIX_BTN_NONE) {
                    lv_group_focus_obj(keys);
                    lv_obj_add_state(keys, LV_STATE_FOCUS_KEY);
                    lv_btnmatrix_set_selected_btn(keys, fragment->touch_key);
                }
            }
            return true;
        }
#endif
        case SDL_CONTROLLERDEVICEREMOVED: {
            SDL_JoystickID id = event->cdevice.which;
            if (fragment->left_trigger_pad == id) {
                fragment->left_trigger_pad = -1;
                fragment->trigger_shift = false;
                if (!fragment->symbols) set_keyboard_map(fragment, lv_btnmatrix_get_selected_btn(keys));
            }
            if (fragment->right_trigger_pad == id) fragment->right_trigger_pad = -1;
            if (fragment->touch_pad == id) fragment->touch_pad = -1;
            if (fragment->nav_pad == id) stop_stick_navigation(fragment);
            if (fragment->repeat_pad == id) stop_key_repeat(fragment);
            return false;
        }
    }
    return false;
}