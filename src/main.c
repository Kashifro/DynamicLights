#include <dlfcn.h>
#include "mc/actor.h"
#include "render/render.h"
#include "settings/config.h"
#include "ui/menu.h"
#include "util/log.h"

typedef int (*swapbuffersfn)(void *dpy, void *surface);

static swapbuffersfn orig_swap;
static swapbuffersfn orig_swappy;
static int gl_installed;
static int config_loaded;
static int swap_detour(void *dpy, void *surface) {
    render_onframe();
    return orig_swap ? orig_swap(dpy, surface) : 0;
}

static int swappy_detour(void *dpy, void *surface) {
    render_onframe();
    return orig_swappy ? orig_swappy(dpy, surface) : 0;
}

static void *dlsym_any(const char *library, const char *symbol) {
    void *handle = dlopen(library, RTLD_NOW | RTLD_LOCAL);
    return handle ? dlsym(handle, symbol) : NULL;
}

static void install_gl_hooks(void) {
    if (gl_installed) return;
    void *lib = dlopen("libmcpelauncher_mod.so", RTLD_NOW | RTLD_LOCAL);
    preinitfn preinit = lib ? (preinitfn)dlsym(lib, "mcpelauncher_preinithook") : NULL;
    if (!preinit) {
        log_write("egl: mcpelauncher_preinithook unavailable: %s\n", dlerror());
        return;
    }
    preinit("eglSwapBuffers", (void *)swap_detour, (void **)&orig_swap);
    preinit("SwappyGL_swap", (void *)swappy_detour, (void **)&orig_swappy);
    render_install(preinit);
    gl_installed = 1;
}

static void load_config_once(void) {
    if (config_loaded) return;
    config_loaded = 1;
    char path[4200];
    config_getpath(path, sizeof(path));
    config_load(path);
}

__attribute__((visibility("default"))) void mod_preinit(void) {
    load_config_once();
    install_gl_hooks();
}

__attribute__((visibility("default"))) void mod_init(void) {
    load_config_once();
    install_gl_hooks();

    if (!orig_swap) orig_swap = (swapbuffersfn)dlsym_any("libEGL.so", "eglSwapBuffers");

    int sdk_ok = actor_installhook();
    menu_install();

    char path[4200];
    config_getpath(path, sizeof(path));
    log_write("ready: enabled=%d radius=%d sdkHooks=%d (%s)\n", atomic_load(&cfg.mEnabled), atomic_load(&cfg.mRadius), sdk_ok, path);
}
