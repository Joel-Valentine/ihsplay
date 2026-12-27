#pragma once

#include "stream_manager.h"

bool stream_input_handle_key_event(stream_manager_t *manager, const SDL_KeyboardEvent *event);

/**
 * Map a window position to the host's capture area (0..1 on both axes), accounting for letterboxing.
 */
void stream_input_map_to_capture(stream_manager_t *manager, int wx, int wy, float *x, float *y);

bool stream_input_handle_mouse_event(stream_manager_t *manager, const SDL_Event *event);
