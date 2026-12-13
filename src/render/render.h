#pragma once

typedef void (*preinitfn)(const char *name, void *symbol, void **original);

void render_install(preinitfn preinit);
void render_onframe(void);