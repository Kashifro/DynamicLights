#include "held.h"
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "util/log.h"

#define DL_HELD_TIMEOUT_MS 1000
#define MERGE_DISTANCE_SQUARED 2.25f

static pthread_mutex_t held_mu = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    const void *mactor;
    float mX, mY, mZ;
    int mlevel;
    uint64_t mseen_ms;
} heldlight;

static heldlight held[DL_MAX_LIGHTS];
static int nheld = 0;
static float last_eye[3] = {0, 0, 0};
static const void *eye_actor = NULL;
static uint64_t eye_ms = 0;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

void held_observe(const void *actor, const float p[3], int lum) {
    const uint64_t now = now_ms();
    int previous_count;

    pthread_mutex_lock(&held_mu);
    previous_count = nheld;

    if (p && (!eye_actor || actor == eye_actor || now - eye_ms > DL_HELD_TIMEOUT_MS)) {
        eye_actor = actor;
        eye_ms = now;
        last_eye[0] = p[0]; last_eye[1] = p[1]; last_eye[2] = p[2];
    }

    for (int i = 0; i < nheld;) {
        if (now - held[i].mseen_ms > DL_HELD_TIMEOUT_MS) held[i] = held[--nheld];
        else i++;
    }

    int idx = -1;
    for (int i = 0; i < nheld; i++) {
        if (held[i].mactor == actor) { idx = i; break; }
    }

    if (p && lum > 0) {
        if (idx < 0) {
            if (nheld < DL_MAX_LIGHTS) {
                idx = nheld++;
            } else {
                idx = 0;
                for (int i = 1; i < nheld; i++)
                    if (held[i].mseen_ms < held[idx].mseen_ms) idx = i;
            }
        }
        held[idx].mactor = actor;
        held[idx].mX = p[0]; held[idx].mY = p[1]; held[idx].mZ = p[2];
        held[idx].mlevel = lum;
        held[idx].mseen_ms = now;
    } else if (idx >= 0) {
        held[idx] = held[--nheld];
    }

    int current_count = nheld;

    pthread_mutex_unlock(&held_mu);
    if (current_count != previous_count)
        log_write("held: %d emitting carried source(s) tracked\n", current_count);
}

int held_collect(float out[DL_MAX_LIGHTS][4]) {
    const uint64_t now = now_ms();
    int count = 0;

    pthread_mutex_lock(&held_mu);
    for (int i = 0; i < nheld; i++) {
        if (now - held[i].mseen_ms > DL_HELD_TIMEOUT_MS) continue;
        float x = held[i].mX - last_eye[0], y = held[i].mY - last_eye[1], z = held[i].mZ - last_eye[2];
        int j = 0;
        for (; j < count; j++) {
            float dx = x - out[j][0], dy = y - out[j][1], dz = z - out[j][2];
            if (dx * dx + dy * dy + dz * dz < MERGE_DISTANCE_SQUARED) break;
        }
        if (j == count) {
            out[j][0] = x; out[j][1] = y; out[j][2] = z; out[j][3] = 0.0f;
            count++;
        }
        if (held[i].mlevel > out[j][3]) out[j][3] = (float)held[i].mlevel;
    }
    pthread_mutex_unlock(&held_mu);
    return count;
}