#pragma once

#include "lvgl.h"
#include <SDL.h>

extern const lv_fragment_class_t streaming_overlay_class;

bool streaming_overlay_close_keyboard(lv_fragment_t *self);
bool streaming_overlay_handle_controller(lv_fragment_t *self, const SDL_Event *event);