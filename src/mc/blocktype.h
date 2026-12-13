#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct blocktype {
    uint8_t mPad000[0x147];
    uint8_t lightlevel;
} blocktype;