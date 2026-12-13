#include "menu.h"
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "settings/config.h"
#include "util/log.h"

typedef struct MenuEntryABI MenuEntryABI;
typedef struct Control Control;

struct MenuEntryABI {
    const char *name;
    void *user;
    _Bool (*selected)(void *user);
    void (*click)(void *user);
    size_t length;
    MenuEntryABI *subentries;
};

struct Control {
    int type;
    union {
        struct { const char *label; void *user; void (*onClick)(void *user); } button;
        struct { const char *label; int min; int def; int max; void *user; void (*onChange)(void *user, int value); } sliderint;
        struct { const char *label; float min; float def; float max; void *user; void (*onChange)(void *user, float value); } sliderfloat;
        struct { const char *label; int size; } text;
        struct { const char *label; const char *def; const char *placeholder; void *user; void (*onChange)(void *user, const char *value); } textinput;
    } data;
};

typedef void (*ShowWindowFn)(const char *, int, void *, void (*)(void *), int, Control *);
typedef void (*AddMenuFn)(size_t, MenuEntryABI *);

static ShowWindowFn show_window;
static char config_path[4200];
static Control radius_control;

static void save_config(void) {
    config_save(config_path);
}

static _Bool enabled_selected(void *user) {
    (void)user;
    return cfg.mEnabled != 0;
}

static void enabled_click(void *user) {
    (void)user;
    atomic_fetch_xor(&cfg.mEnabled, 1);
    save_config();
}

static void radius_changed(void *user, int value) {
    (void)user;
    if (value < 1) value = 1;
    if (value > 24) value = 24;
    cfg.mRadius = value;
}

static void radius_closed(void *user) {
    (void)user;
    save_config();
}

static _Bool not_selected(void *user) {
    (void)user;
    return 0;
}

static void show_radius(void *user) {
    (void)user;
    if (!show_window) return;

    memset(&radius_control, 0, sizeof(radius_control));
    radius_control.type = 1;
    radius_control.data.sliderint.label = "Light radius (blocks)";
    radius_control.data.sliderint.min = 1;
    radius_control.data.sliderint.def = cfg.mRadius;
    radius_control.data.sliderint.max = 24;
    radius_control.data.sliderint.onChange = radius_changed;
    show_window("Light radius", 0, NULL, radius_closed, 1, &radius_control);
}

void menu_install(void) {
    config_getpath(config_path, sizeof(config_path));

    void *lib = dlopen("libmcpelauncher_menu.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        log_write("menu: libmcpelauncher_menu.so not found (%s)\n", dlerror());
        return;
    }

    show_window = (ShowWindowFn)dlsym(lib, "mcpelauncher_show_window");
    AddMenuFn add_menu = (AddMenuFn)dlsym(lib, "mcpelauncher_addmenu");
    if (!show_window || !add_menu) {
        log_write("menu: launcher menu symbols missing\n");
        show_window = NULL;
        return;
    }

    static MenuEntryABI items[2];
    static MenuEntryABI root;
    memset(items, 0, sizeof(items));
    memset(&root, 0, sizeof(root));

    items[0].name = "Enabled";
    items[0].selected = enabled_selected;
    items[0].click = enabled_click;

    items[1].name = "Light radius";
    items[1].selected = not_selected;
    items[1].click = show_radius;

    root.name = "Dynamic Lights";
    root.length = sizeof(items) / sizeof(items[0]);
    root.subentries = items;
    add_menu(1, &root);
    log_write("menu: Dynamic Lights entry registered\n");
}