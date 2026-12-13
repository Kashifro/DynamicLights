#pragma once

#include <stddef.h>
#include <stdint.h>

#include "blocktype.h"

typedef struct block {
    uint8_t mPad000[0x68];
    blocktype *blocktype;
} block;

uint8_t blockget_lightlevel(const block *block) {
    if (!block || !block->blocktype) return 0;
    uint8_t level = block->blocktype->lightlevel;
    if (level > 15) return 15;
    return level;
}
