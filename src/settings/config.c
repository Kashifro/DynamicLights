#include "config.h"

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#include "util/log.h"

config cfg;

void config_setdefaults(config *c) {
    atomic_init(&c->mEnabled, 1);
    atomic_init(&c->mRadius, 11);
}

const char *config_moddir(void) {
    static char buf[4096] = ".";
    static int done = 0;
    if (!done) {
        Dl_info info;
        if (dladdr((void *)config_moddir, &info) && info.dli_fname) {
            const char *slash = strrchr(info.dli_fname, '/');
            if (slash) {
                size_t n = (size_t)(slash - info.dli_fname);
                if (n >= sizeof(buf)) n = sizeof(buf) - 1;
                memcpy(buf, info.dli_fname, n);
                buf[n] = 0;
            }
        }
        done = 1;
    }
    return buf;
}

void config_getpath(char *out, size_t cap) {
    snprintf(out, cap, "%s/dynlights.ini", config_moddir());
}

int config_load(const char *path) {
    config_setdefaults(&cfg);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[64];
    int v;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, " enabled = %d", &v) == 1) cfg.mEnabled = v != 0;
        else if (sscanf(line, " radius = %d", &v) == 1) cfg.mRadius = v < 1 ? 1 : v > 24 ? 24 : v;
    }
    fclose(f);
    return 1;
}

int config_save(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f,
        "# Dynamic Lights settings (written by the mod menu; edit and restart, or use the menu)\n"
        "enabled=%d\n"
        "radius=%d\n",
        atomic_load(&cfg.mEnabled), atomic_load(&cfg.mRadius));
    fclose(f);
    return 1;
}