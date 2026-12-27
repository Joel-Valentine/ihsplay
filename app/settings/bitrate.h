#pragma once

#include <stdbool.h>

/** Steam adjusts the bitrate by itself */
#define BITRATE_AUTOMATIC (-1)

/**
 * Bitrate limits a user can choose from, in kbps. The choice is saved, and applies to the next stream.
 */
int bitrate_load();

bool bitrate_save(int kbps);

/**
 * @return the option after this one, starting over after the last
 */
int bitrate_next(int kbps);
