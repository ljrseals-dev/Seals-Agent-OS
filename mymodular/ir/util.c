#include "ir/util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p) fatal("out of memory"); return p; }
void *xcalloc(size_t n, size_t m) { void *p = calloc(n ? n : 1, m ? m : 1); if (!p) fatal("out of memory"); return p; }
void *xrealloc(void *p, size_t n) { void *q = realloc(p, n ? n : 1); if (!q) fatal("out of memory"); return q; }
char *xstrdup(const char *s) { size_t n = strlen(s) + 1; char *d = xmalloc(n); memcpy(d, s, n); return d; }

void fatal(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    fputs("fatal: ", stderr); vfprintf(stderr, fmt, ap); fputc('\n', stderr);
    va_end(ap); exit(1);
}

int set_err(char *err, size_t sz, const char *fmt, ...) {
    if (err && sz && !err[0]) {
        va_list ap; va_start(ap, fmt);
        vsnprintf(err, sz, fmt, ap);
        va_end(ap);
    }
    return -1;
}
