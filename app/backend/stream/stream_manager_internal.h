#pragma once

#include "stream_manager.h"
#include "stream_media.h"

#include "array_list.h"

typedef enum stream_manager_state_t {
    STREAM_MANAGER_STATE_IDLE,
    STREAM_MANAGER_STATE_CONNECTING,
    STREAM_MANAGER_STATE_STREAMING,
    STREAM_MANAGER_STATE_DISCONNECTING,
} stream_manager_state_t;

struct stream_manager_t {
    app_t *app;
    array_list_t *listeners;

    stream_manager_state_t state;

    stream_media_session_t *media;
    IHS_Session *session;
    SDL_TimerID back_timer;
    int back_counter;
    bool overlay_opened;
    bool requested_disconnect;
    bool mouse_mode;
    bool stats_shown;
    // Last known pointer position in window pixels, from the host or a mouse. The serial changes with each update.
    int cursor_x, cursor_y;
    unsigned cursor_serial;

    int viewport_width, viewport_height;
    int capture_width, capture_height;
    int overlay_height;
};
