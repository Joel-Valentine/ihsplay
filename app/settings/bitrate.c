#include "bitrate.h"

#include <stdio.h>

#include "logging.h"
#include "pref_path.h"

// The first one is the default.
static const int options[] = {30000, 50000, 75000, 100000, BITRATE_AUTOMATIC};
enum { OPTION_COUNT = sizeof(options) / sizeof(*options) };

static int option_index(int kbps) {
    for (int i = 0; i < OPTION_COUNT; ++i) {
        if (options[i] == kbps) {
            return i;
        }
    }
    return -1;
}

int bitrate_load() {
    char path[1024];
    if (!app_pref_path("bitrate.txt", path, sizeof(path))) {
        return options[0];
    }
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return options[0];
    }
    int kbps;
    bool ok = fscanf(f, "%d", &kbps) == 1 && option_index(kbps) >= 0;
    fclose(f);
    if (!ok) {
        commons_log_warn("Bitrate", "Ignoring unknown value in %s", path);
        return options[0];
    }
    return kbps;
}

bool bitrate_save(int kbps) {
    char path[1024];
    if (!app_pref_path("bitrate.txt", path, sizeof(path))) {
        return false;
    }
    FILE *f = fopen(path, "w");
    bool ok = f != NULL && fprintf(f, "%d\n", kbps) > 0;
    if (f != NULL) {
        ok = fclose(f) == 0 && ok;
    }
    if (!ok) {
        commons_log_error("Bitrate", "Can't write %s", path);
    }
    return ok;
}

int bitrate_next(int kbps) {
    return options[(option_index(kbps) + 1) % OPTION_COUNT];
}
