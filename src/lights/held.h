#pragma once
#define DL_MAX_LIGHTS 16

void held_observe(const void *actor, const float p[3], int lum);
int held_collect(float out[DL_MAX_LIGHTS][4]);