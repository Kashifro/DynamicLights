#pragma once

#include <stddef.h>
#include <stdatomic.h>

typedef struct {
    atomic_int mEnabled;
    atomic_int mRadius;
} config;

extern config cfg;

void config_setdefaults(config *config);
int config_load(const char *path);
int config_save(const char *path);
const char *config_moddir(void);
void config_getpath(char *out, size_t cap);