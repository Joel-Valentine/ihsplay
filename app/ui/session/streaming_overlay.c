#include "streaming_overlay.h"
#include "lvgl/ext/lv_dir_focus.h"
#include "lvgl/fonts/bootstrap-icons/symbols.h"

#include "app.h"
#include "ui/app_ui.h"
#include "backend/stream_manager.h"
#include "session.h"

// Keep the legends and SDL scancodes in the same order. The host interprets
// the scancodes using its own keyboard layout (these legends are US QWERTY).
#define KEYBOARD_KEYS(K, ROW) \
    K("`", "~", GRAVE, 1) K("1", "!", 1, 1) K("2", "@", 2, 1) K("3", "#", 3, 1) \
    K("4", "$", 4, 1) K("5", "%", 5, 1) K("6", "^", 6, 1) K("7", "&", 7, 1) \
    K("8", "*", 8, 1) K("9", "(", 9, 1) K("0", ")", 0, 1) K("-", "_", MINUS, 1) \
    K("=", "+", EQUALS, 1) K("Backspace", "Backspace", BACKSPACE, 3) ROW() \
    K("Tab", "Tab", TAB, 2) K("q", "Q", Q, 1) K("w", "W", W, 1) K("e", "E", E, 1) K("r", "R", R, 1) \
    K("t", "T", T, 1) K("y", "Y", Y, 1) K("u", "U", U, 1) K("i", "I", I, 1) K("o", "O", O, 1) K("p", "P", P, 1) \
    K("[", "{", LEFTBRACKET, 1) K("]", "}", RIGHTBRACKET, 1) K("\\", "|", BACKSLASH, 2) ROW() \
    K("Esc", "Esc", ESCAPE, 2) K("a", "A", A, 1) K("s", "S", S, 1) K("d", "D", D, 1) K("f", "F", F, 1) \
    K("g", "G", G, 1) K("h", "H", H, 1) K("j", "J", J, 1) K("k", "K", K, 1) K("l", "L", L, 1) \
    K(";", ":", SEMICOLON, 1) K("'", "\"", APOSTROPHE, 1) K("Enter", "Enter", RETURN, 3) ROW() \
    K("Shift", "Shift", LSHIFT, 3) K("z", "Z", Z, 1) K("x", "X", X, 1) K("c", "C", C, 1) K("v", "V", V, 1) \
    K("b", "B", B, 1) K("n", "N", N, 1) K("m", "M", M, 1) K(",", "<", COMMA, 1) \
    K(".", ">", PERIOD, 1) K("/", "?", SLASH, 2) ROW() \
    K("Done", "Done", UNKNOWN, 2) K("Space", "Space", SPACE, 7) K("Left", "Left", LEFT, 1) \
    K("Up", "Up", UP, 1) K("Down", "Down", DOWN, 1) K("Right", "Right", RIGHT, 1)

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