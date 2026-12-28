#pragma once

#include <stdbool.h>

/**
 * Whether to show video in step with the TV's refreshes. Off by default, as it adds some delay.
 * The choice is saved, and applies to the next stream.
 */
bool smooth_video_load();

bool smooth_video_save(bool enabled);
