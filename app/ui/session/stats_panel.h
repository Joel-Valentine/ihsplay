#pragma once

#include "lvgl.h"

typedef struct app_t app_t;
typedef struct stats_panel_t stats_panel_t;

/**
 * Shows how well the video is arriving while stream_manager_is_stats_shown() is true.
 */
stats_panel_t *stats_panel_create(app_t *app, lv_obj_t *parent, const lv_font_t *font);

void stats_panel_destroy(stats_panel_t *panel);
