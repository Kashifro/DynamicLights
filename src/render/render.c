#include "render.h"
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "lights/held.h"
#include "rewrite.h"
#include "settings/config.h"
#include "util/log.h"

typedef void (*shadersrcfn)(unsigned int, int, const char *const *, const int *);
typedef void (*linkprogramfn)(unsigned int);
typedef void (*deleteprogramfn)(unsigned int);
typedef void *(*getprocaddressfn)(const char *);
typedef int (*getUniformLocationfn)(unsigned int, const char *);
typedef void (*programuniform4fvfn)(unsigned int, int, int, const float *);
typedef struct { unsigned int mid; int mlights; int mparams; } glprog;

#define MAX_PROG 512

static shadersrcfn source_original;
static linkprogramfn link_original;
static deleteprogramfn delete_original;
static getprocaddressfn getproc_orig;
static getUniformLocationfn get_uniform_location;
static programuniform4fvfn program_uniform4fv;
static glprog prog[MAX_PROG];
static int prog_count;
static pthread_mutex_t program_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t render_functions_once = PTHREAD_ONCE_INIT;
static int gl_supported;
static int progs_stale; // a new prog has no unif yet

static void *getproc_detour(const char *name);
static void *resolve_proc(const char *name) {
    void *proc = NULL;
    if (getproc_orig && (void *)getproc_orig != (void *)getproc_detour)
        proc = getproc_orig(name);
    if (!proc) {
        void *egl = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL);
        getprocaddressfn getproc = egl ? (getprocaddressfn)dlsym(egl, "eglGetProcAddress") : NULL;
        if (getproc && (void *)getproc != (void *)getproc_detour &&
            strcmp(name, "eglGetProcAddress") != 0) proc = getproc(name);
    }
    if (!proc) {
        void *gles = dlopen("libGLESv2.so", RTLD_NOW | RTLD_LOCAL);
        if (gles) proc = dlsym(gles, name);
    }
    return proc;
}

static void resolve_fnsonce(void) {
    get_uniform_location = (getUniformLocationfn)resolve_proc("glGetUniformLocation");
    program_uniform4fv = (programuniform4fvfn)resolve_proc("glProgramUniform4fv");
    gl_supported = get_uniform_location && program_uniform4fv;
    if (!gl_supported)
        log_write("gl: glGetUniformLocation/glProgramUniform4fv unavailable, light feed disabled\n");
}

static void resolve_fns(void) {
    pthread_once(&render_functions_once, resolve_fnsonce);
}

static void remove_prog_locked(unsigned int id) {
    for (int i = 0; i < prog_count; i++) {
        if (prog[i].mid != id) continue;
        prog[i] = prog[--prog_count];
        return;
    }
}

static void track_prog_locked(unsigned int id) {
    resolve_fns();
    if (!get_uniform_location) return;
    int lights = get_uniform_location(id, "dl_Lights");
    if (lights < 0) {
        remove_prog_locked(id);
        return;
    }
    int params = get_uniform_location(id, "dl_Params");
    for (int i = 0; i < prog_count; i++) {
        if (prog[i].mid == id) {
            prog[i].mlights = lights;
            prog[i].mparams = params;
            progs_stale = 1;
            return;
        }
    }
    if (prog_count == MAX_PROG) return;
    prog[prog_count++] = (glprog){id, lights, params};
    progs_stale = 1;
}

static void shader_source_detour(unsigned int shader, int count,
                                 const char *const *strings, const int *lengths) {
    if (!source_original)
        source_original = (shadersrcfn)resolve_proc("glShaderSource");
    if (!source_original || (void *)source_original == (void *)shader_source_detour) return;

    if (count <= 0 || !strings || !strings[0]) {
        source_original(shader, count, strings, lengths);
        return;
    }

    size_t total = 0;
    for (int i = 0; i < count; i++) {
        if (!strings[i]) continue;
        total += lengths && lengths[i] >= 0 ? (size_t)lengths[i] : strlen(strings[i]);
    }
    char *joined = (char *)malloc(total + 1);
    if (!joined) {
        source_original(shader, count, strings, lengths);
        return;
    }
    size_t offset = 0;
    for (int i = 0; i < count; i++) {
        if (!strings[i]) continue;
        size_t len = lengths && lengths[i] >= 0 ? (size_t)lengths[i] : strlen(strings[i]);
        memcpy(joined + offset, strings[i], len);
        offset += len;
    }
    joined[offset] = '\0';

    int vertex = strstr(joined, "gl_Position") != NULL;
    int edited = 0;
    strbuf source;
    str_from(&source, joined);
    int kind = vertex ? rewrite_vert(&source) : rewrite_frag(&source);
    if (kind > 0) {
        edited = 1;
        static int warned;
        if (vertex && kind == 3 && !warned++)
            log_write("gl: lightmap shader without v_worldPos left unlit\n");
        const char *text = source.mBuf;
        int len = (int)source.mLen;
        source_original(shader, 1, &text, &len);
    }
    str_free(&source);
    free(joined);
    if (!edited) source_original(shader, count, strings, lengths);
}

static void link_progdet(unsigned int prog) {
    if (!link_original) link_original = (linkprogramfn)resolve_proc("glLinkProgram");
    if (!link_original || (void *)link_original == (void *)link_progdet) return;
    pthread_mutex_lock(&program_mutex);
    link_original(prog);
    track_prog_locked(prog);
    pthread_mutex_unlock(&program_mutex);
}

static void delete_program_detour(unsigned int prog) {
    if (!delete_original) delete_original = (deleteprogramfn)resolve_proc("glDeleteProgram");
    if (!delete_original || (void *)delete_original == (void *)delete_program_detour) return;
    pthread_mutex_lock(&program_mutex);
    delete_original(prog);
    remove_prog_locked(prog);
    pthread_mutex_unlock(&program_mutex);
}

static void *getproc_detour(const char *name) {
    if (!name) return NULL;
    void *real = getproc_orig && (void *)getproc_orig != (void *)getproc_detour
        ? getproc_orig(name)
        : resolve_proc(name);
#define RETURN_HOOK(symbol, original, type, detour) \
    if (strcmp(name, symbol) == 0) { \
        if (!real) return NULL; \
        if (real != (void *)detour && !original) original = (type)real; \
        return original ? (void *)detour : NULL; \
    }
    RETURN_HOOK("glShaderSource", source_original, shadersrcfn, shader_source_detour)
    RETURN_HOOK("glLinkProgram", link_original, linkprogramfn, link_progdet)
    RETURN_HOOK("glDeleteProgram", delete_original, deleteprogramfn, delete_program_detour)
#undef RETURN_HOOK
    return real;
}

void render_install(preinitfn preinit) {
    if (!preinit) return;
    preinit("glShaderSource", (void *)shader_source_detour, (void **)&source_original);
    preinit("glLinkProgram", (void *)link_progdet, (void **)&link_original);
    preinit("glDeleteProgram", (void *)delete_program_detour, (void **)&delete_original);
    preinit("eglGetProcAddress", (void *)getproc_detour, (void **)&getproc_orig);
    log_write("gl: shader hooks registered; lightmap aware shaders receive dynamic light\n");
}

void render_onframe(void) {
    resolve_fns();
    if (!gl_supported) return;

    /* 16 lights + dl_Params (x = levels lost per block, y = light count) */
    static float last[DL_MAX_LIGHTS + 1][4];
    float next[DL_MAX_LIGHTS + 1][4] = {0};
    int count = held_collect(next);
    next[DL_MAX_LIGHTS][0] = 15.0f / (float)(cfg.mRadius < 1 ? 1 : cfg.mRadius);
    next[DL_MAX_LIGHTS][1] = (float)count;

    pthread_mutex_lock(&program_mutex);
    if (prog_count && (progs_stale || memcmp(next, last, sizeof(next)))) {
        for (int i = 0; i < prog_count; i++) {
            if (count > 0)
                program_uniform4fv(prog[i].mid, prog[i].mlights, count, &next[0][0]);
            if (prog[i].mparams >= 0)
                program_uniform4fv(prog[i].mid, prog[i].mparams, 1, next[DL_MAX_LIGHTS]);
        }
        memcpy(last, next, sizeof(next));
        progs_stale = 0;
    }
    pthread_mutex_unlock(&program_mutex);
}