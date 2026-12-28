#include "smooth_video.h"

#include <stdio.h>

#include "logging.h"
#include "pref_path.h"

bool smooth_video_load() {
    char path[1024];
    if (!app_pref_path("smooth_video.txt", path, sizeof(path))) {
        return false;
    }
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return false;
    }
    int enabled = 0;
    bool ok = fscanf(f, "%d", &enabled) == 1;
    fclose(f);
    return ok && enabled == 1;
}

bool smooth_video_save(bool enabled) {
    char path[1024];
    if (!app_pref_path("smooth_video.txt", path, sizeof(path))) {
        return false;
    }
    FILE *f = fopen(path, "w");
    bool ok = f != NULL && fprintf(f, "%d\n", enabled) > 0;
    if (f != NULL) {
        ok = fclose(f) == 0 && ok;
    }
    if (!ok) {
        commons_log_error("SmoothVideo", "Can't write %s", path);
    }
    return ok;
}
