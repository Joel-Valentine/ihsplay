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
    KEY("Done", "Done", UNKNOWN, 3) KEY("123", "123", MODE, 2) KEY("Space", "Space", SPACE, 6) KEY("Left", "Left", LEFT, 3) \
    KEY("Up", "Up", UP, 2) KEY("Down", "Down", DOWN, 2) KEY("Right", "Right", RIGHT, 3)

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
    lv_obj_t *mouse;
    lv_obj_t *stats;
    lv_obj_t *menu_tip;
    lv_obj_t *quit;
    lv_obj_t *keys;
    lv_obj_t *touch_dot;
    osk_case_t letter_case;
    bool symbols;
    bool trigger_shift;
    // Something was typed or highlighted while the trigger was held, so releasing it isn't a tap.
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
enum { SHIFT_TAP_MS = 200, KEY_REPEAT_DELAY = 450, KEY_REPEAT = 70 };

static void constructor_cb(lv_fragment_t *self, void *args);
static lv_obj_t *create_obj_cb(lv_fragment_t *self, lv_obj_t *container);
static void obj_created_cb(lv_fragment_t *self, lv_obj_t *obj);
static void obj_will_delete_cb(lv_fragment_t *self, lv_obj_t *obj);
static void quit_clicked_cb(lv_event_t *e);
static void open_keyboard_cb(lv_event_t *e);
static void mouse_cb(lv_event_t *e);
static void stats_cb(lv_event_t *e);
static void key_selected_cb(lv_event_t *e);
static void menu_nav_cb(lv_event_t *e);
static void menu_tip_cb(lv_event_t *e);
static void resize_overlay_cb(lv_event_t *e);
static void set_keyboard_map(streaming_overlay_fragment_t *fragment, uint16_t selected);
static void activate_key(streaming_overlay_fragment_t *fragment, uint16_t selected);
static void stop_stick_navigation(streaming_overlay_fragment_t *fragment);
static void stop_key_repeat(streaming_overlay_fragment_t *fragment);
static void stop_touch(streaming_overlay_fragment_t *fragment);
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

typedef struct key_badge_t {
    const char *key, *ps, *xbox;
    bool face;
} key_badge_t;

// Controller buttons shown on the keys they trigger.
// Don't draw these with lv_draw_line: LVGL 8.3's SDL version of it writes through a pointer it is never given.
static const key_badge_t key_badges[] = {
    {"Backspace", BS_SYMBOL_SQUARE, "X", true}, {"Space", BS_SYMBOL_TRIANGLE, "Y", true},
    {"Done", BS_SYMBOL_CIRCLE, "B", true}, {"Enter", "R2", "Menu", false},
    {"Shift", "L2", "LS", false}, {"CAPS", "L2", "LS", false},
    {"123", "L3", "LT", false}, {"ABC", "L3", "LT", false},
    {"Left", "L1", "LB", false}, {"Right", "R1", "RB", false},
};

// Draws the badge to the left of the key's label, moving the label over so the pair stays centered.
static void draw_key_badge_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    lv_obj_t *keys = lv_event_get_target(e);
    lv_obj_draw_part_dsc_t *part = lv_event_get_param(e);
    if (!fragment->have_controller || part->part != LV_PART_ITEMS || !part->label_dsc) {
        return;
    }
    const char *key = lv_btnmatrix_get_btn_text(keys, part->id);
    const char *button = NULL;
    bool face = false;
    for (size_t i = 0; key && i < sizeof(key_badges) / sizeof(*key_badges); ++i) {
        if (strcmp(key, key_badges[i].key) == 0) {
            button = fragment->playstation ? key_badges[i].ps : key_badges[i].xbox;
            face = key_badges[i].face;
            break;
        }
    }
    if (!button) {
        return;
    }
    const app_ui_t *ui = fragment->app->ui;
    const lv_font_t *font = face && fragment->playstation ? ui->iconfont.small : ui->font.small;
    if (!font) font = part->label_dsc->font;
    lv_point_t text;
    lv_txt_get_size(&text, button, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_coord_t height = LV_DPX(22), gap = LV_DPX(5);
    lv_coord_t width = face ? height : LV_MAX(height, text.x + LV_DPX(8));
    if (lv_event_get_code(e) == LV_EVENT_DRAW_PART_BEGIN) {
        part->label_dsc->ofs_x = (width + gap) / 2;
        return;
    }
    // By now the draw area is the label's, before its offset.
    lv_coord_t x = part->draw_area->x1 + (width + gap) / 2 - gap - width;
    lv_coord_t y = (part->draw_area->y1 + part->draw_area->y2 - height) / 2;
    lv_area_t area = {x, y, x + width - 1, y + height - 1};
    lv_draw_rect_dsc_t badge;
    lv_draw_rect_dsc_init(&badge);
    badge.bg_color = lv_color_hex(0x0b1118);
    badge.radius = face ? LV_RADIUS_CIRCLE : LV_DPX(4);
    lv_draw_rect(part->draw_ctx, &badge, &area);
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.font = font;
    label.color = lv_color_white();
    lv_area_t text_area = {x + (width - text.x) / 2, y + (height - text.y) / 2, 0, 0};
    text_area.x2 = text_area.x1 + text.x;
    text_area.y2 = text_area.y1 + text.y;
    lv_font_glyph_dsc_t glyph;
    bool icon = font == ui->iconfont.small &&
                lv_font_get_glyph_dsc(font, &glyph, _lv_txt_encoded_next(button, NULL), 0);
    if (icon) {
        // Center the shape itself (one pixel larger for the bold passes below), not its line of text.
        lv_coord_t glyph_top = font->line_height - font->base_line - glyph.box_h - glyph.ofs_y;
        lv_area_move(&text_area, x + (width - glyph.box_w - 1) / 2 - glyph.ofs_x - text_area.x1,
                     y + (height - glyph.box_h - 1) / 2 - glyph_top - text_area.y1);
    }
    lv_draw_label(part->draw_ctx, &label, &text_area, button, NULL);
    if (icon) {
        // The icon outlines are thin for a TV, so draw them again one pixel over in each direction.
        for (int i = 1; i < 4; ++i) {
            lv_area_t bold = text_area;
            lv_area_move(&bold, i & 1, i >> 1);
            lv_draw_label(part->draw_ctx, &label, &bold, button, NULL);
        }
    }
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

// Shows where the finger is on the controller's touchpad, and fills in while the touchpad is pressed.
static lv_obj_t *create_touch_dot(lv_obj_t *parent) {
    lv_obj_t *dot = lv_obj_create(parent);
    lv_obj_remove_style_all(dot);
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(dot, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(dot, LV_DPX(18), LV_DPX(18));
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(0x1fa9ff), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_30, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_80, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(dot, LV_DPX(2), 0);
    lv_obj_set_style_border_color(dot, lv_color_white(), 0);
    return dot;
}

static void move_touch_dot(lv_obj_t *dot, lv_obj_t *keys, float x, float y) {
    lv_coord_t size = LV_DPX(18), height = lv_obj_get_height(keys);
    lv_coord_t cy = LV_CLAMP(size / 2, (lv_coord_t) (y * (height - 1)), height - size / 2);
    lv_obj_set_pos(dot, lv_obj_get_x(keys) + (lv_coord_t) (x * (lv_obj_get_width(keys) - 1)) - size / 2,
                   lv_obj_get_y(keys) + cy - size / 2);
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_HIDDEN);
}

/** An icon button that shows its name in the corner of the menu while it's focused. */
static lv_obj_t *create_menu_button(streaming_overlay_fragment_t *fragment, lv_obj_t *parent, const char *symbol,
                                    const char *tip, lv_event_cb_t clicked) {
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_style_radius(button, LV_DPX(4), 0);
    lv_obj_set_user_data(button, (void *) tip);
    lv_obj_t *label = lv_label_create(button);
    lv_obj_add_style(label, &fragment->app->ui->styles.action_btn_label, 0);
    lv_label_set_text_static(label, symbol);
    lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, fragment);
    lv_obj_add_event_cb(button, menu_nav_cb, LV_EVENT_KEY, NULL);
    lv_obj_add_event_cb(button, menu_tip_cb, LV_EVENT_FOCUSED, fragment);
    lv_obj_add_event_cb(button, menu_tip_cb, LV_EVENT_DEFOCUSED, fragment);
    return button;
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
        lv_obj_t *open = fragment->open_keyboard = create_menu_button(fragment, content, BS_SYMBOL_KEYBOARD,
                                                                      "Show virtual keyboard", open_keyboard_cb);
        lv_obj_align(open, LV_ALIGN_RIGHT_MID, 0, 0);
        bool mouse_mode = stream_manager_is_mouse_mode(fragment->app->stream_manager);
        lv_obj_t *mouse = fragment->mouse = create_menu_button(fragment, content, BS_SYMBOL_MOUSE,
                                                               mouse_mode ? "Hide mouse" : "Show mouse", mouse_cb);
        lv_obj_align_to(mouse, open, LV_ALIGN_OUT_LEFT_MID, -LV_DPX(16), 0);
        bool stats_shown = stream_manager_is_stats_shown(fragment->app->stream_manager);
        lv_obj_t *stats = fragment->stats = create_menu_button(fragment, content, BS_SYMBOL_GRAPH_UP,
                                                               stats_shown ? "Hide stats" : "Show stats", stats_cb);
        lv_obj_align_to(stats, mouse, LV_ALIGN_OUT_LEFT_MID, -LV_DPX(16), 0);
        lv_obj_set_dir_focus_obj(quit, LV_DIR_RIGHT, stats);
        lv_obj_set_dir_focus_obj(stats, LV_DIR_LEFT, quit);
        lv_obj_set_dir_focus_obj(stats, LV_DIR_RIGHT, mouse);
        lv_obj_set_dir_focus_obj(mouse, LV_DIR_LEFT, stats);
        lv_obj_set_dir_focus_obj(mouse, LV_DIR_RIGHT, open);
        lv_obj_set_dir_focus_obj(open, LV_DIR_LEFT, mouse);

        lv_obj_t *tip = fragment->menu_tip = lv_label_create(content);
        if (fragment->app->ui->font.small) lv_obj_set_style_text_font(tip, fragment->app->ui->font.small, 0);
        // One place for all buttons, so only the text changes.
        lv_obj_align(tip, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
        lv_obj_add_flag(tip, LV_OBJ_FLAG_HIDDEN);

        lv_obj_t *keys = fragment->keys = lv_btnmatrix_create(content);
        lv_obj_set_size(keys, LV_PCT(100), LV_PCT(100));
        lv_obj_align(keys, LV_ALIGN_TOP_MID, 0, 0);
        style_keys(keys, fragment->app->ui->font.body);
        lv_obj_add_flag(keys, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(keys, key_selected_cb, LV_EVENT_VALUE_CHANGED, self);
        lv_obj_add_event_cb(keys, draw_key_badge_cb, LV_EVENT_DRAW_PART_BEGIN, self);
        lv_obj_add_event_cb(keys, draw_key_badge_cb, LV_EVENT_DRAW_PART_END, self);
        fragment->touch_dot = create_touch_dot(content);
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

static void menu_tip_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    lv_obj_t *button = lv_event_get_current_target(e);
    if (lv_event_get_code(e) == LV_EVENT_FOCUSED) {
        lv_label_set_text_static(fragment->menu_tip, lv_obj_get_user_data(button));
        lv_obj_clear_flag(fragment->menu_tip, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(fragment->menu_tip, LV_OBJ_FLAG_HIDDEN);
    }
}

static void mouse_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    stream_manager_t *manager = fragment->app->stream_manager;
    stream_manager_set_mouse_mode(manager, !stream_manager_is_mouse_mode(manager));
    stream_manager_set_overlay_opened(manager, false);
}

static void menu_nav_cb(lv_event_t *e) {
    lv_obj_focus_dir_by_key(lv_event_get_current_target(e), lv_event_get_key(e));
}

static void resize_overlay_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    stream_manager_set_overlay_height(fragment->app->stream_manager,
                                      lv_obj_get_height(lv_event_get_current_target(e)));
}

static void stats_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    stream_manager_t *manager = fragment->app->stream_manager;
    stream_manager_set_stats_shown(manager, !stream_manager_is_stats_shown(manager));
    stream_manager_set_overlay_opened(manager, false);
}

static void open_keyboard_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    lv_obj_add_flag(fragment->quit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(fragment->open_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(fragment->mouse, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(fragment->stats, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_height(fragment->base.obj, LV_PCT(42));
    lv_obj_set_style_bg_color(fragment->base.obj, lv_color_hex(0x111a24), 0);
    lv_obj_set_style_bg_opa(fragment->base.obj, LV_OPA_COVER, 0);
    set_keyboard_map(fragment, OSK_KEY_Q);
    lv_obj_clear_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN);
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
    stop_touch(fragment);
    lv_obj_add_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->quit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->open_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->mouse, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->stats, LV_OBJ_FLAG_HIDDEN);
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
    stop_touch(fragment);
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
    if (fragment->have_controller && fragment->playstation == playstation) {
        return;
    }
    fragment->have_controller = true;
    fragment->playstation = playstation;
    lv_obj_invalidate(fragment->keys);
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

static void stop_touch(streaming_overlay_fragment_t *fragment) {
    fragment->touch_pad = -1;
    lv_obj_add_flag(fragment->touch_dot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_state(fragment->touch_dot, LV_STATE_PRESSED);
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

// Hold the trigger for temporary Shift, or tap it to turn Caps Lock on or off.
static void set_trigger_shift(streaming_overlay_fragment_t *fragment, bool down, Uint32 timestamp) {
    if (down) {
        if (fragment->symbols) toggle_symbols(fragment);
        fragment->shift_used = false;
        fragment->shift_pressed_at = timestamp;
    }
    fragment->trigger_shift = down;
    if (!down && !fragment->shift_used && timestamp - fragment->shift_pressed_at < SHIFT_TAP_MS) {
        fragment->letter_case = fragment->letter_case == OSK_LOWER ? OSK_CAPS : OSK_LOWER;
        set_keyboard_map(fragment, lv_btnmatrix_get_selected_btn(fragment->keys));
    } else if (!fragment->symbols) {
        set_keyboard_map(fragment, lv_btnmatrix_get_selected_btn(fragment->keys));
    }
}

static void move_highlight(streaming_overlay_fragment_t *fragment) {
    fragment->shift_used = true;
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
                    set_trigger_shift(fragment, true, axis->timestamp);
                } else {
                    toggle_symbols(fragment);
                }
            } else if (*owner == axis->which && axis->value <= TRIGGER_RELEASE) {
                *owner = -1;
                // Not set if the keyboard was closed and reopened with the trigger still held.
                if (left && fragment->trigger_shift) {
                    set_trigger_shift(fragment, false, axis->timestamp);
                }
            }
            return true;
        }
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            bool down = event->type == SDL_CONTROLLERBUTTONDOWN;
            bool playstation = is_playstation(event->cbutton.which);
            if (down) {
                fragment->shift_used = true;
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
                    if (!down) {
                        lv_obj_clear_state(fragment->touch_dot, LV_STATE_PRESSED);
                    } else if (fragment->touch_pad == event->cbutton.which) {
                        lv_obj_add_state(fragment->touch_dot, LV_STATE_PRESSED);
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
            // A finger that stayed down while the keys changed takes over again when it moves.
            if (event->type != SDL_CONTROLLERTOUCHPADUP && fragment->touch_pad < 0) {
                fragment->touch_pad = touch->which;
                fragment->touch_finger = touch->finger;
            }
            if (fragment->touch_pad != touch->which || fragment->touch_finger != touch->finger) {
                return true;
            }
            if (event->type == SDL_CONTROLLERTOUCHPADUP) {
                stop_touch(fragment);
            } else {
                uint16_t touch_key = key_at_touch(keys, touch->x, touch->y);
                if (touch_key != fragment->touch_key) fragment->shift_used = true;
                fragment->touch_key = touch_key;
                if (fragment->touch_key != LV_BTNMATRIX_BTN_NONE) {
                    lv_group_focus_obj(keys);
                    lv_obj_add_state(keys, LV_STATE_FOCUS_KEY);
                    lv_btnmatrix_set_selected_btn(keys, fragment->touch_key);
                    move_touch_dot(fragment->touch_dot, keys, touch->x, touch->y);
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
            if (fragment->touch_pad == id) stop_touch(fragment);
            if (fragment->nav_pad == id) stop_stick_navigation(fragment);
            if (fragment->repeat_pad == id) stop_key_repeat(fragment);
            return false;
        }
    }
    return false;
}