#include "pref_path.h"

#include <stdio.h>
#include <string.h>

#include <SDL.h>

#include "logging.h"

bool app_pref_path(const char *name, char *path, size_t path_len) {
    char *pref_path = SDL_GetPrefPath("mariotaku", "ihsplay");
    if (pref_path == NULL) {
        commons_log_error("Preferences", "Can't get preference path: %s", SDL_GetError());
        return false;
    }
    // SDL for webOS returns the app directory without the trailing separator other platforms have.
    size_t pref_len = strlen(pref_path);
    const char *sep = pref_len > 0 && pref_path[pref_len - 1] == '/' ? "" : "/";
    int len = snprintf(path, path_len, "%s%s%s", pref_path, sep, name);
    SDL_free(pref_path);
    return len > 0 && (size_t) len < path_len;
}
