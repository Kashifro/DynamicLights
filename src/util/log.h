#pragma once
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static inline const char *log_getpath(void) {
    static char buf[4200] = "";
    if (!buf[0]) {
        Dl_info info;
        snprintf(buf, sizeof(buf), "dynlights.log");
        if (dladdr((void *)log_getpath, &info) && info.dli_fname) {
            const char *slash = strrchr(info.dli_fname, '/');
            if (slash) {
                size_t n = (size_t)(slash - info.dli_fname) + 1;
                if (n + 16 < sizeof(buf)) {
                    memcpy(buf, info.dli_fname, n);
                    memcpy(buf + n, "dynlights.log", 14);
                }
            }
        }
    }
    return buf;
}

static inline void log_write(const char *fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    fputs("[dynlights] ", stderr);
    fputs(line, stderr);
    fflush(stderr);
    FILE *f = fopen(log_getpath(), "a");
    if (f) {
        fputs("[dynlights] ", f);
        fputs(line, f);
        fclose(f);
    }
}