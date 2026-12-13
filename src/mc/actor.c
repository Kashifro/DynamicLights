#include "actor.h"
#include <dlfcn.h>
#include <stdint.h>
#include "settings/config.h"
#include "lights/held.h"
#include "mc/itemstack.h"
#include "inlinehook.h"
#include "util/log.h"
#include "util/sigscan.h"

#define GETCARRIED_ITEMSIG "48 8B 87 A8 05 00 00 80 B8 B0 00 00 00 00 74 08 48 8D 05 ? ? ? ? C3 48 8B B8 B8 00 00 00 8B 70 10 48 8B 07 48 8B 40 40 FF E0"

typedef void *(*getcarrieditemfn)(void *actor);

static void *getcarrieditem_orig = NULL;

static void *getcarrieditem_detour(void *actor) {
    void *stack = getcarrieditem_orig ? ((getcarrieditemfn)getcarrieditem_orig)(actor) : NULL;
    float position[3];
    int live = cfg.mEnabled && stack && actor_getpos(actor, position);
    int level = live ? itemstack_getlightlevel(stack) : 0;
    held_observe(actor, live ? position : NULL, level);
    return stack;
}

int actor_installhook(void) {
    if (!dlopen("libminecraftpe.so", RTLD_NOLOAD)) {
        log_write("actor: libminecraftpe.so not loaded yet\n");
        return 0;
    }

    void *target = sigscan_find("libminecraftpe.so", GETCARRIED_ITEMSIG);
    if (!target) {
        log_write("actor: getcarrieditem signature not found exactly once\n");
        return 0;
    }
    if (!hook_addr(target, (void *)getcarrieditem_detour, &getcarrieditem_orig, GPWN_X86_64_LONGHOOK)) {
        log_write("actor: getcarrieditem hook failed\n");
        return 0;
    }
    log_write("actor: getcarrieditem hooked at %p\n", target);
    return 1;
}