#pragma once

#include "ihslib.h"

#include <SDL.h>

typedef struct app_t app_t;
typedef struct host_manager_t host_manager_t;

typedef struct stream_manager_t stream_manager_t;

typedef struct stream_manager_callbacks_t {
    void (*connected)(const IHS_SessionInfo *info, void *context);

    void (*disconnected)(const IHS_SessionInfo *info, bool requested, void *context);

    void (*overlay_progress)(int percentage, void *context);

    void (*overlay_progress_finished)(bool requested, void *context);
} stream_manager_listener_t;

stream_manager_t *stream_manager_create(app_t *app);

void stream_manager_destroy(stream_manager_t *manager);

void stream_manager_register_listener(stream_manager_t *manager, const stream_manager_listener_t *listener,
                                      void *context);

void stream_manager_unregister_listener(stream_manager_t *manager, const stream_manager_listener_t *listener);

bool stream_manager_start_session(stream_manager_t *manager, const IHS_SessionInfo *info);

IHS_Session *stream_manager_active_session(const stream_manager_t *manager);

void stream_manager_stop_active(stream_manager_t *manager);

/**
 * Check if an event should only be dispatched to stream manager. This method call should not change any state
 * @return true if the event should only be processed by this manager
 */
bool stream_manager_intercept_event(const stream_manager_t *manager, const SDL_Event *event);

void stream_manager_handle_event(stream_manager_t *manager, const SDL_Event *event);

void stream_manager_set_viewport_size(stream_manager_t *manager, int width, int height);

bool stream_manager_is_overlay_opened(const stream_manager_t *manager);

void stream_manager_set_overlay_height(stream_manager_t *manager, int height);

bool stream_manager_set_overlay_opened(stream_manager_t *manager, bool opened);

typedef struct stream_video_stats_t {
    IHS_VideoReceiveStats receive;
    IHS_VideoSourceInfo source;
    int width, height;
    bool hevc;
    int decode_latency_us;
} stream_video_stats_t;

void stream_manager_set_stats_shown(stream_manager_t *manager, bool shown);

bool stream_manager_is_stats_shown(const stream_manager_t *manager);

/**
 * Get what happened to the video since the previous call.
 * @return false if there is no stream
 */
bool stream_manager_take_video_stats(stream_manager_t *manager, stream_video_stats_t *stats);

/**
 * In mouse mode, controller input moves the host's mouse instead of reaching the game.
 */
void stream_manager_set_mouse_mode(stream_manager_t *manager, bool enabled);

bool stream_manager_is_mouse_mode(const stream_manager_t *manager);

/**
 * @param x,y Position in window pixels
 */
void stream_manager_send_mouse_position(stream_manager_t *manager, int x, int y);

/**
 * Get the last pointer position reported by the host or a mouse, in window pixels.
 * @return Serial number that changes with each update, 0 if there was none
 */
unsigned stream_manager_get_cursor(const stream_manager_t *manager, int *x, int *y);

void stream_manager_set_capture_size(stream_manager_t *manager, int width, int height);

bool stream_manager_is_active(const stream_manager_t *manager);