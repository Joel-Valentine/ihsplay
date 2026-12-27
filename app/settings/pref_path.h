#pragma once

#include <stdbool.h>
#include <stddef.h>

/**
 * Get the path of a file in the app's preference directory.
 */
bool app_pref_path(const char *name, char *path, size_t path_len);
