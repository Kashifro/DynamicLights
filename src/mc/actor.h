#pragma once

#include <math.h>
#include <stddef.h>

#include "svc.h"

typedef struct actor actor;
struct actor {
    char mPad000[0x230];
    svc *svc; //+0x230
};

static inline int actor_getpos(const actor *actor, float out[3]) {
    if (!actor || !out || !actor->svc) return 0;
    out[0] = actor->svc->mPos.x;
    out[1] = actor->svc->mPos.y;
    out[2] = actor->svc->mPos.z;
    return isfinite(out[0]) && isfinite(out[1]) && isfinite(out[2]);
}

int actor_installhook(void);