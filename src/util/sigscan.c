#include "sigscan.h"
#include <link.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uintptr_t start;
    size_t size;
} ExecutableSegment;

typedef struct {
    const char *module;
    ExecutableSegment segments[32];
    int count;
} ModuleSegments;

static int collect_segments(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size;
    ModuleSegments *module = data;
    if (!info->dlpi_name || !strstr(info->dlpi_name, module->module)) return 0;

    for (int i = 0; i < info->dlpi_phnum && module->count < 32; i++) {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        if (ph->p_type != PT_LOAD || !(ph->p_flags & PF_X)) continue;
        module->segments[module->count++] = (ExecutableSegment){
            info->dlpi_addr + ph->p_vaddr,
            ph->p_memsz
        };
    }
    return 1;
}

static int parse_pattern(const char *pattern, int16_t bytes[96]) {
    int count = 0;
    const char *p = pattern;
    while (*p && count < 96) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '?') {
            bytes[count++] = -1;
            while (*p == '?') p++;
        } else {
            char *end;
            long byte = strtol(p, &end, 16);
            if (end == p || byte < 0 || byte > 255 || (*end && *end != ' ')) return 0;
            bytes[count++] = (int16_t)byte;
            p = end;
        }
    }
    return count;
}

void *sigscan_find(const char *module_name, const char *pattern) {
    if (!module_name || !*module_name || !pattern) return NULL;

    int16_t bytes[96];
    int count = parse_pattern(pattern, bytes);
    if (!count) return NULL;

    ModuleSegments module = {.module = module_name};
    dl_iterate_phdr(collect_segments, &module);

    void *hit = NULL;
    int hits = 0;
    for (int s = 0; s < module.count && hits < 2; s++) {
        ExecutableSegment segment = module.segments[s];
        if ((size_t)count > segment.size) continue;
        const uint8_t *base = (const uint8_t *)segment.start;
        for (size_t i = 0; i + (size_t)count <= segment.size; i++) {
            int match = 1;
            for (int j = 0; j < count; j++) {
                if (bytes[j] != -1 && base[i + (size_t)j] != (uint8_t)bytes[j]) {
                    match = 0;
                    break;
                }
            }
            if (match) {
                hit = (void *)(base + i);
                if (++hits == 2) break;
            }
        }
    }
    return hits == 1 ? hit : NULL;
}
