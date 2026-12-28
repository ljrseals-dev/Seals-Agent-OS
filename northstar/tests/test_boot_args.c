#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "northstar/boot_args.h"

typedef struct { uint8_t d[2][64]; size_t n[2], pos; int fail_write; } disk;
static uintptr_t opr(void *c, const char *p, void **h) {
    disk *k = c; int i = p[0] == 'b';
    if (!k->n[i]) return NS_STORAGE_NOT_FOUND;
    k->pos = 0; *h = (void *)(uintptr_t)(i + 1); return 0;
}
static uintptr_t opw(void *c, const char *p, void **h) {
    disk *k = c; int i = p[0] == 'b';
    if (k->fail_write) return 7;
    k->n[i] = 0; *h = (void *)(uintptr_t)(i + 1); return 0;
}
static uintptr_t rd(void *c, void *h, uint8_t *b, size_t cap, size_t *got) {
    disk *k = c; int i = (int)(uintptr_t)h - 1; size_t n = k->n[i] - k->pos;
    if (n > cap) n = cap;
    memcpy(b, k->d[i] + k->pos, n); k->pos += n; *got = n; return 0;
}
static uintptr_t wr(void *c, void *h, const uint8_t *b, size_t n, size_t *put) {
    disk *k = c; int i = (int)(uintptr_t)h - 1;
    assert(k->n[i] + n <= 64); memcpy(k->d[i] + k->n[i], b, n); k->n[i] += n; *put = n; return 0;
}
static uintptr_t nop(void *c, void *h) { (void)c; (void)h; return 0; }
static const ns_storage_ops ops = { opr, opw, rd, wr, nop, nop };
#define UA "aaaaaaaa-0000-0000-0000-000000000001"
#define UB "bbbbbbbb-0000-0000-0000-000000000002"
static disk k;
static ns_err go(char *out, ns_slot *s, const char *extra) {
    return ns_loader_boot_args(&ops, &k, "a", "b", UA, UB, extra, out, 128, s);
}
int main(void) {
    ns_marker m = { 1, NS_PENDING, NS_SLOT_A, NS_SLOT_B, 0, 3, 0 };
    char out[128]; ns_slot s; int i; uint8_t before[64];
    ns_marker_encode(&m, k.d[0]); k.n[0] = NS_MARKER_SIZE;
    memcpy(before, k.d[0], 64);
    assert(go(out, &s, "-v boot-uuid=x") == NS_ERR_RANGE);
    assert(!memcmp(before, k.d[0], 64) && !k.n[1]);       /* no attempt consumed */
    k.fail_write = 1; assert(go(out, &s, "-v") != NS_OK); k.fail_write = 0;
    for (i = 0; i < 3; i++) {
        assert(go(out, &s, "-v") == NS_OK && s == NS_SLOT_B);
        assert(!strcmp(out, "boot-uuid=" UB " -v"));
    }
    assert(go(out, &s, "") == NS_OK && s == NS_SLOT_A && !strcmp(out, "boot-uuid=" UA));
    assert(go(out, &s, "") == NS_OK && s == NS_SLOT_A);   /* stays on A */
    puts("boot args tests passed");
    return 0;
}
