#include "rewrite.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "dl_mob_apply.h"
#include "dl_terrain_light.h"
#include "dl_shared_level.h"
#include "dl_particle_color.h"
#include "dl_pos_from_clip.h"
#include "dl_mob_color.h"
#include "dl_pos_from_model.h"

void str_init(strbuf *s) {
    s->mBuf = NULL;
    s->mLen = 0;
    s->mCap = 0;
}

void str_free(strbuf *s) {
    free(s->mBuf);
    str_init(s);
}

int str_reserve(strbuf *s, size_t need) {
    size_t want = s->mLen + need + 1;
    if (want <= s->mCap) return 1;
    size_t cap = s->mCap ? s->mCap : 64;
    while (cap < want) cap *= 2;
    char *buf = (char *)realloc(s->mBuf, cap);
    if (!buf) return 0;
    s->mBuf = buf;
    s->mCap = cap;
    if (s->mLen == 0) s->mBuf[0] = '\0';
    return 1;
}

void str_from(strbuf *s, const char *text) {
    str_init(s);
    if (!text) text = "";
    size_t len = strlen(text);
    if (!str_reserve(s, len)) return;
    memcpy(s->mBuf, text, len + 1);
    s->mLen = len;
}

size_t str_find(const strbuf *s, const char *needle, size_t from) {
    if (!s->mBuf || !needle) return STR_NPOS;
    size_t n = strlen(needle);
    if (!n) return from <= s->mLen ? from : STR_NPOS;
    if (from > s->mLen || n > s->mLen - from) return STR_NPOS;
    for (size_t i = from; i + n <= s->mLen; i++)
        if (!memcmp(s->mBuf + i, needle, n)) return i;
    return STR_NPOS;
}

size_t str_rfind(const strbuf *s, const char *needle, size_t from) {
    if (!s->mBuf || !needle) return STR_NPOS;
    size_t n = strlen(needle);
    if (!n || n > s->mLen) return STR_NPOS;
    size_t last = s->mLen - n;
    if (from < last) last = from;
    for (size_t i = last + 1; i-- > 0;)
        if (!memcmp(s->mBuf + i, needle, n)) return i;
    return STR_NPOS;
}

int str_insert(strbuf *s, size_t pos, const char *text) {
    if (!text) return 1;
    size_t n = strlen(text);
    if (pos > s->mLen) pos = s->mLen;
    if (!str_reserve(s, n)) return 0;
    memmove(s->mBuf + pos + n, s->mBuf + pos, s->mLen - pos + 1);
    memcpy(s->mBuf + pos, text, n);
    s->mLen += n;
    return 1;
}

void str_appendparts(strbuf *s, const char *const *parts) {
    for (; *parts; parts++) str_insert(s, s->mLen, *parts);
}

int str_replace(strbuf *s, size_t pos, size_t len, const char *text) {
    if (pos > s->mLen) return 0;
    if (pos + len > s->mLen) len = s->mLen - pos;
    size_t n = text ? strlen(text) : 0;
    if (!str_reserve(s, n)) return 0;
    memmove(s->mBuf + pos + n, s->mBuf + pos + len, s->mLen - pos - len + 1);
    if (n) memcpy(s->mBuf + pos, text, n);
    s->mLen = s->mLen - len + n;
    return 1;
}

static int replace_all(strbuf *s, const char *from, const char *to) {
    if (!from || !*from) return -1;
    const size_t from_len = strlen(from), to_len = to ? strlen(to) : 0;
    size_t from_pos = 0;
    int count = 0;
    for (size_t at; (at = str_find(s, from, from_pos)) != STR_NPOS;) {
        if (!str_replace(s, at, from_len, to)) return -1;
        from_pos = at + to_len;
        count++;
    }
    return count;
}

static int has(const strbuf *s, const char *needle) { return str_find(s, needle, 0) != STR_NPOS; }

static char *dup_range(const strbuf *s, size_t at, size_t len) {
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, s->mBuf + at, len);
    out[len] = '\0';
    return out;
}

static int outputs_lightmap(const strbuf *s) {
    size_t p = str_find(s, "v_lightmapUV;", 0);
    if (p == STR_NPOS) return 0;
    size_t line_start = 0;
    for (size_t i = p; i-- > 0;) {
        if (s->mBuf[i] == '\n') { line_start = i + 1; break; }
    }
    size_t output = str_find(s, "out ", line_start);
    return output != STR_NPOS && output < p;
}

static char *call_at(const strbuf *s, size_t at) {
    int depth = 0;
    for (size_t i = at; i < s->mLen; i++) {
        if (s->mBuf[i] == '(') depth++;
        else if (s->mBuf[i] == ')' && --depth == 0) return dup_range(s, at, i - at + 1);
    }
    return NULL;
}

static void snippet_from(strbuf *s, const unsigned char *src, unsigned int len) {
    while (len && (src[len - 1] == '\n' || src[len - 1] == '\r')) len--;
    str_init(s);
    if (!str_reserve(s, len)) return;
    memcpy(s->mBuf, src, len);
    s->mLen = len;
    s->mBuf[len] = '\0';
}

#define DECL_SNIPPET(function, data) \
    static strbuf function##_cache; \
    static pthread_once_t function##_once = PTHREAD_ONCE_INIT; \
    static void function##_init(void) { \
        snippet_from(&function##_cache, data, data##_len); \
    } \
    static const char *function(void) { \
        pthread_once(&function##_once, function##_init); \
        return function##_cache.mBuf ? function##_cache.mBuf : ""; \
    }
DECL_SNIPPET(shared_level_text, dl_shared_level)
DECL_SNIPPET(mob_color_text, dl_mob_color)
DECL_SNIPPET(terrain_light_text, dl_terrain_light)
DECL_SNIPPET(particle_color_text, dl_particle_color)
DECL_SNIPPET(pos_from_clip, dl_pos_from_clip)
DECL_SNIPPET(pos_from_model, dl_pos_from_model)
#undef DECL_SNIPPET

static void subst(strbuf *s, const char *marker, const char *text) {
    size_t at = str_find(s, marker, 0);
    if (at != STR_NPOS) str_replace(s, at, strlen(marker), text);
}

/* Returns a camera-relative position only when v_worldPos is assigned before insertion. */
static const char *worldpos_expr(const strbuf *s, size_t main_at, size_t before_pos) {
    size_t wp = str_find(s, "v_worldPos =", main_at);
    if (wp == STR_NPOS || wp >= before_pos) return NULL;
    if (!has(s, "vec4 ViewPositionAndTime;")) return NULL;
    return "v_worldPos - ViewPositionAndTime.xyz";
}

static int rewrite_particle_position(strbuf *s) {
    if (has(s, "dl_vpos") || has(s, "v_lightmapUV") || has(s, "i_data1") ||
        has(s, "TileLightColor") || !has(s, "uniform mat4 u_viewProj;") ||
        !has(s, "uniform mat4 u_model[4];") || !has(s, "in vec3 a_position;") ||
        !has(s, "in vec4 a_color0;") || !has(s, "out vec4 v_color0;") ||
        !has(s, "v_color0 = a_color0;")) return 0;

    size_t main_at = str_find(s, "void main(", 0);
    size_t gl_at = str_rfind(s, "gl_Position =", s->mLen);
    if (main_at == STR_NPOS || gl_at == STR_NPOS) return 0;
    const char *pos = worldpos_expr(s, main_at, gl_at);
    if (!pos) pos = pos_from_model();

    size_t semi = str_find(s, ";", gl_at);
    if (semi == STR_NPOS) return 0;
    strbuf assign;
    str_from(&assign, "\n    dl_vpos = @POS@;\n");
    if (!assign.mBuf) return 0;
    subst(&assign, "@POS@", pos);
    str_insert(s, semi + 1, assign.mBuf);
    str_free(&assign);
    str_insert(s, main_at, "out highp vec3 dl_vpos;\n");
    str_insert(s, main_at, mob_color_text());
    str_insert(s, main_at, shared_level_text());
    return 4;
}

static int rewrite_particle_fragment(strbuf *s) {
    if (!has(s, "s_ParticleTexture") || has(s, "s_LightMapTexture") ||
        has(s, "v_lightmapUV") || !has(s, "v_color0") || has(s, "dl_vpos")) return 0;

    size_t tex = str_find(s, "texture(s_ParticleTexture", 0);
    size_t color = str_find(s, "vec4(v_color0.xyz,", 0);
    if (tex == STR_NPOS || color == STR_NPOS) return 0;
    size_t main_at = str_find(s, "void main(", 0);
    if (main_at == STR_NPOS) return 0;

    size_t compound = str_find(s, "*= vec4(v_color0.xyz,", main_at);
    size_t semi = str_find(s, ";", color);
    if (semi == STR_NPOS) return 0;

    if (compound != STR_NPOS && compound < semi) {
        size_t op = str_rfind(s, "*=", compound);
        if (op == STR_NPOS) return 0;
        size_t lhs_end = op;
        while (lhs_end > 0 && (s->mBuf[lhs_end - 1] == ' ' || s->mBuf[lhs_end - 1] == '\t')) lhs_end--;
        size_t lhs_start = lhs_end;
        while (lhs_start > 0 &&
               ((s->mBuf[lhs_start - 1] >= 'a' && s->mBuf[lhs_start - 1] <= 'z') ||
                (s->mBuf[lhs_start - 1] >= 'A' && s->mBuf[lhs_start - 1] <= 'Z') ||
                (s->mBuf[lhs_start - 1] >= '0' && s->mBuf[lhs_start - 1] <= '9') ||
                s->mBuf[lhs_start - 1] == '_')) lhs_start--;
        if (lhs_start == lhs_end) return 0;

        char *lhs = dup_range(s, lhs_start, lhs_end - lhs_start);
        char *rhs = dup_range(s, op + 2, semi - op - 2);
        if (!lhs || !rhs) { free(lhs); free(rhs); return 0; }
        strbuf stmt;
        str_init(&stmt);
        str_append(&stmt, lhs, " = dl_particleLight(", lhs, " *", rhs, ", dl_dynLevel(dl_vpos));");
        if (!stmt.mBuf || !str_replace(s, lhs_start, semi + 1 - lhs_start, stmt.mBuf)) {
            str_free(&stmt);
            free(lhs);
            free(rhs);
            return 0;
        }
        str_free(&stmt);
        free(lhs);
        free(rhs);
    } else {
        char *tex_call = call_at(s, tex);
        if (!tex_call) return 0;
        size_t tex_end = tex + strlen(tex_call);
        size_t color_call = str_find(s, "vec4(v_color0.xyz,", tex_end);
        if (color_call == STR_NPOS || color_call > semi) {
            free(tex_call);
            return 0;
        }
        char *color_expr = call_at(s, color_call);
        if (!color_expr) { free(tex_call); return 0; }
        size_t end = color_call + strlen(color_expr);
        strbuf expr;
        str_init(&expr);
        str_append(&expr, "dl_particleLight(", tex_call, " * ", color_expr, ", dl_dynLevel(dl_vpos))");
        if (!expr.mBuf || !str_replace(s, tex, end - tex, expr.mBuf)) {
            str_free(&expr);
            free(tex_call);
            free(color_expr);
            return 0;
        }
        str_free(&expr);
        free(tex_call);
        free(color_expr);
    }

    str_insert(s, main_at, particle_color_text());
    str_insert(s, main_at, terrain_light_text());
    str_insert(s, main_at, shared_level_text());
    return 1;
}

static int rewrite_entity(strbuf *s) {
    size_t main_at = str_find(s, "void main(", 0), vl = str_find(s, "v_light = ", 0);
    if (main_at == STR_NPOS || vl == STR_NPOS || vl < main_at) return 0;
    if (!has(s, "vec4 TileLightColor;") || has(s, "dl_Lights")) return 0;
    size_t end = str_find(s, ";", vl);
    if (end == STR_NPOS) return 0;
    char *stmt_raw = dup_range(s, vl, end + 1 - vl);
    if (!stmt_raw) return 0;
    strbuf stmt;
    str_from(&stmt, stmt_raw);
    free(stmt_raw);
    if (!stmt.mBuf || replace_all(&stmt, "TileLightColor.xyz", "dl_tlc") <= 0) {
        str_free(&stmt);
        return 0;
    }

    const int clip = has(s, "mat4 u_proj;") && has(s, "mat4 u_view;") && has(s, "gl_Position =");
    if (!clip && !(has(s, "mat4 u_viewProj;") && has(s, "mat4 u_model[4];") && !has(s, "i_data1"))) {
        str_free(&stmt);
        return 0;
    }
    size_t gl_at = str_rfind(s, "gl_Position =", s->mLen);
    const char *pos = NULL;
    if (clip) {
        if (gl_at != STR_NPOS) pos = worldpos_expr(s, main_at, gl_at);
        if (!pos) pos = pos_from_clip();
    } else {
        pos = worldpos_expr(s, main_at, vl);
        if (!pos) pos = pos_from_model();
    }
    str_replace(s, vl, end + 1 - vl, "");
    size_t at = vl;
    if (clip) {
        size_t gl2 = str_rfind(s, "gl_Position =", s->mLen);
        if (gl2 != STR_NPOS) {
            size_t gle = str_find(s, ";", gl2);
            if (gle != STR_NPOS && gle >= vl) at = gle + 1;
        }
    }
    {
        strbuf ins;
        snippet_from(&ins, dl_mob_apply, dl_mob_apply_len);
        subst(&ins, "@POS@", pos);
        subst(&ins, "@STMT@", stmt.mBuf ? stmt.mBuf : "");
        str_insert(s, at, ins.mBuf ? ins.mBuf : "");
        str_free(&ins);
    }
    str_free(&stmt);
    str_insert(s, main_at, mob_color_text());
    str_insert(s, main_at, shared_level_text());
    return 5;
}

int rewrite_vert(strbuf *src) {
    int particle = rewrite_particle_position(src);
    if (particle) return particle;
    if (!outputs_lightmap(src)) return rewrite_entity(src);
    if (has(src, "dl_vpos")) return 0;
    size_t main_at = str_find(src, "void main(", 0);
    if (main_at == STR_NPOS) return 0;

    size_t wp = str_find(src, "v_worldPos =", main_at);
    if (wp != STR_NPOS && has(src, "vec4 ViewPositionAndTime;")) {
        size_t semi = str_find(src, ";", wp);
        if (semi != STR_NPOS) {
            str_insert(src, semi + 1, "\n    dl_vpos = v_worldPos - ViewPositionAndTime.xyz;\n");
            str_insert(src, main_at, "out highp vec3 dl_vpos;\n");
            return 6;
        }
    }

    size_t body = str_find(src, "{", main_at);
    if (body == STR_NPOS) return 0;
    str_insert(src, body + 1, "\n    dl_vpos = vec3(1.0e4);\n");
    str_insert(src, main_at, "out highp vec3 dl_vpos;\n");
    return 3;
}

int rewrite_frag(strbuf *src) {
    static const char *from = "texture(s_LightMapTexture, v_lightmapUV)";
    static const char *to = "texture(s_LightMapTexture, dl_dynUV(v_lightmapUV))";
    size_t main_at = str_find(src, "void main(", 0);
    if (has(src, "dl_dynUV") || main_at == STR_NPOS) return 0;
    if (!has(src, from)) return rewrite_particle_fragment(src);
    int n = replace_all(src, from, to);
    if (n <= 0) return 0;
    str_insert(src, main_at, terrain_light_text());
    str_insert(src, main_at, shared_level_text());
    return n;
}