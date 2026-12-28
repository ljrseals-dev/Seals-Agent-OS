/* ir/util.h - allocation, errors, bitsets. (Reconstructed; the original was not in the document.) */
#ifndef IR_UTIL_H
#define IR_UTIL_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
void *xmalloc(size_t n);
void *xcalloc(size_t n, size_t m);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
void  fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
int   set_err(char *err, size_t sz, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
typedef uint32_t bits_t;
static inline void bit_set(bits_t *b, int i) { b[i >> 5] |= 1u << (i & 31); }
static inline void bit_clr(bits_t *b, int i) { b[i >> 5] &= ~(1u << (i & 31)); }
static inline int  bit_get(const bits_t *b, int i) { return (int)((b[i >> 5] >> (i & 31)) & 1u); }
#endif
