#pragma once

#include <stddef.h>

#define STR_NPOS ((size_t)-1)

typedef struct {
    char *mBuf;
    size_t mLen;
    size_t mCap;
} strbuf;

void str_init(strbuf *s);
void str_from(strbuf *s, const char *text);
void str_free(strbuf *s);
int str_reserve(strbuf *s, size_t need);
size_t str_find(const strbuf *s, const char *needle, size_t from);
size_t str_rfind(const strbuf *s, const char *needle, size_t from);
int str_insert(strbuf *s, size_t pos, const char *text);
void str_appendparts(strbuf *s, const char *const *parts);
#define str_append(s, ...) str_appendparts((s), (const char *const[]){__VA_ARGS__, NULL})
int str_replace(strbuf *s, size_t pos, size_t len, const char *text);

int rewrite_vert(strbuf *src);
int rewrite_frag(strbuf *src);