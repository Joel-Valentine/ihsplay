#include "streaming_overlay.h"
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
    KEY("Done", "Done", UNKNOWN, 2) KEY("Space", "Space", SPACE, 7) KEY("Left", "Left", LEFT, 1) \
    KEY("Up", "Up", UP, 1) KEY("Down", "Down", DOWN, 1) KEY("Right", "Right", RIGHT, 1)

#define PLAIN_KEY(plain, shifted, code, width) plain,
#define SHIFTED_KEY(plain, shifted, code, width) shifted,
#define KEY_INDEX(plain, shifted, code, width) OSK_KEY_##code,
#define SCANCODE_KEY(plain, shifted, code, width) SDL_SCANCODE_##code,
#define KEY_CTRL(plain, shifted, code, width) width | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT,
#define MAP_ROW() "\n",
#define NO_ROW()
enum { KEYBOARD_KEYS(KEY_INDEX, NO_ROW) OSK_KEY_COUNT };
static const char *plain_map[] = { KEYBOARD_KEYS(PLAIN_KEY, MAP_ROW) "" };
static const char *shifted_map[] = { KEYBOARD_KEYS(SHIFTED_KEY, MAP_ROW) "" };
static const SDL_Scancode scancodes[OSK_KEY_COUNT] = { KEYBOARD_KEYS(SCANCODE_KEY, NO_ROW) };
static const lv_btnmatrix_ctrl_t key_controls[OSK_KEY_COUNT] = { KEYBOARD_KEYS(KEY_CTRL, NO_ROW) };
#undef KEYBOARD_KEYS
#undef PLAIN_KEY
#undef SHIFTED_KEY
#undef KEY_INDEX
#undef SCANCODE_KEY
#undef KEY_CTRL
#undef MAP_ROW
#undef NO_ROW

typedef struct streaming_overlay_fragment_t {
    lv_fragment_t base;
    app_t *app;
    lv_obj_t *open_keyboard;
    lv_obj_t *quit;
    lv_obj_t *keys;
    bool shifted;
} streaming_overlay_fragment_t;

static void constructor_cb(lv_fragment_t *self, void *args);
static lv_obj_t *create_obj_cb(lv_fragment_t *self, lv_obj_t *container);
static void obj_created_cb(lv_fragment_t *self, lv_obj_t *obj);
static void quit_clicked_cb(lv_event_t *e);
static void open_keyboard_cb(lv_event_t *e);
static void key_selected_cb(lv_event_t *e);
static void menu_nav_cb(lv_event_t *e);
static void resize_overlay_cb(lv_event_t *e);
static void set_keyboard_map(streaming_overlay_fragment_t *fragment, uint16_t selected);

const lv_fragment_class_t streaming_overlay_class = {
        .constructor_cb = constructor_cb,
        .create_obj_cb = create_obj_cb,
        .obj_created_cb = obj_created_cb,
        .instance_size = sizeof(streaming_overlay_fragment_t),
};

static void constructor_cb(lv_fragment_t *self, void *args) {
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    fragment->app = args;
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
        lv_obj_set_size(keys, LV_PCT(100), LV_PCT(100));
        lv_obj_center(keys);
        lv_obj_set_style_text_font(keys, fragment->app->ui->font.body, LV_PART_ITEMS);
        lv_obj_set_style_outline_width(keys, 2, LV_PART_ITEMS | LV_STATE_FOCUS_KEY);
        lv_obj_set_style_outline_color(keys, lv_color_white(), LV_PART_ITEMS | LV_STATE_FOCUS_KEY);
        lv_obj_add_flag(keys, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(keys, key_selected_cb, LV_EVENT_VALUE_CHANGED, self);
    }

    lv_obj_add_event_cb(content, resize_overlay_cb, LV_EVENT_SIZE_CHANGED, self);
    return content;
}

static void obj_created_cb(lv_fragment_t *self, lv_obj_t *obj) {
    (void) obj;
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    lv_group_focus_obj(fragment->open_keyboard ? fragment->open_keyboard : fragment->quit);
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
    set_keyboard_map(fragment, OSK_KEY_Q);
    lv_obj_clear_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN);
    lv_group_focus_obj(fragment->keys);
}

bool streaming_overlay_close_keyboard(lv_fragment_t *self) {
    streaming_overlay_fragment_t *fragment = (streaming_overlay_fragment_t *) self;
    if (!fragment->keys || lv_obj_has_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN)) {
        return false;
    }
    fragment->shifted = false;
    lv_obj_add_flag(fragment->keys, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->quit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(fragment->open_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_local_style_prop(fragment->base.obj, LV_STYLE_HEIGHT, 0);
    lv_group_focus_obj(fragment->open_keyboard);
    return true;
}

static void set_keyboard_map(streaming_overlay_fragment_t *fragment, uint16_t selected) {
    lv_obj_t *keys = fragment->keys;
    lv_btnmatrix_set_map(keys, fragment->shifted ? shifted_map : plain_map);
    lv_btnmatrix_set_ctrl_map(keys, key_controls);
    if (fragment->shifted) {
        lv_btnmatrix_set_btn_ctrl(keys, OSK_KEY_LSHIFT, LV_BTNMATRIX_CTRL_CHECKED);
    }
    lv_btnmatrix_set_selected_btn(keys, selected);
}

static void key_selected_cb(lv_event_t *e) {
    streaming_overlay_fragment_t *fragment = lv_event_get_user_data(e);
    const uint32_t *button = lv_event_get_param(e);
    if (!button || *button >= OSK_KEY_COUNT ||
        !stream_manager_is_overlay_opened(fragment->app->stream_manager)) {
        return;
    }
    uint16_t selected = (uint16_t) *button;
    SDL_Scancode code = scancodes[selected];
    if (code == SDL_SCANCODE_UNKNOWN) {
        streaming_overlay_close_keyboard(&fragment->base);
    } else if (code == SDL_SCANCODE_LSHIFT) {
        fragment->shifted = !fragment->shifted;
        set_keyboard_map(fragment, selected);
    } else {
        IHS_Session *session = stream_manager_active_session(fragment->app->stream_manager);
        if (session) {
            // Shift is a one-shot chord. Never leave it pressed between UI events.
            if (!fragment->shifted || IHS_SessionSendKeyDown(session, SDL_SCANCODE_LSHIFT)) {
                if (IHS_SessionSendKeyDown(session, code)) {
                    IHS_SessionSendKeyUp(session, code);
                }
                if (fragment->shifted) {
                    IHS_SessionSendKeyUp(session, SDL_SCANCODE_LSHIFT);
                }
            }
        }
        if (fragment->shifted) {
            fragment->shifted = false;
            set_keyboard_map(fragment, selected);
        }
    }
}