#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "block.h"

typedef struct {
    uint64_t mPad000;
    void **mitem;
    void *userdata;
    block *mblock;
    int16_t mauxvalue;
    uint8_t mcount;
    uint8_t mvalid;
} itemstack;

typedef union {
    struct { uint8_t size_x2; char chars[23]; } short_str;
    struct { size_t capacity_x2; size_t size; const char *data; } long_str;
} item_namestr;


int itemstack_isname(const itemstack *stack, const char *exp) {
    if (!stack || !stack->mitem || !*stack->mitem || !exp) return 0;
    const uint8_t *item = (const uint8_t *)*stack->mitem;
    const item_namestr *desc_id = (const item_namestr *)(item + 0x90);
    const char *name;
    size_t ln;
    if ((desc_id->short_str.size_x2 & 1u) == 0) {
        name = desc_id->short_str.chars;
        ln = desc_id->short_str.size_x2 >> 1;
    } else {
        name = desc_id->long_str.data;
        ln = desc_id->long_str.size;
    }
    if (!name) return 0;

    size_t start = 0;
    for (size_t i = 0; i < ln; i++) if (name[i] == '.' || name[i] == ':') start = i + 1;

    size_t exp_ln = strlen(exp);
    return ln - start == exp_ln && memcmp(name + start, exp, exp_ln) == 0;
}

uint8_t itemstack_getlightlevel(const itemstack *stack) {
    if (!stack || !stack->mvalid || !stack->mcount) return 0;
    if (!stack->mblock && itemstack_isname(stack, "lava_bucket")) return 15;
    return blockget_lightlevel(stack->mblock);
}