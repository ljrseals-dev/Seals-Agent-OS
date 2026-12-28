#include "northstar/boot_args.h"

#define KEY "boot-uuid="
static size_t len(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int uuid_ok(const char *u) {
    size_t i;
    if (!u || len(u) != 36) return 0;
    for (i = 0; i < 36; i++) {
        char c = u[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) { if (c != '-') return 0; }
        else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 0;
    }
    return 1;
}
static int extra_ok(const char *e) {
    size_t i, j;
    for (i = 0; e[i]; i++) {
        if (e[i] < ' ' || e[i] > '~') return 0;
        for (j = 0; KEY[j] && e[i + j] == KEY[j]; j++) {}
        if (!KEY[j]) return 0; /* extra may not override the slot */
    }
    return 1;
}
static char *put(char *d, const char *s) { while (*s) *d++ = *s++; return d; }

ns_err ns_loader_boot_args(const ns_storage_ops *ops, void *context,
                           const char *path_a, const char *path_b,
                           const char *uuid_a, const char *uuid_b, const char *extra,
                           char *out, size_t capacity, ns_slot *out_slot) {
    ns_marker marker;
    ns_slot slot;
    ns_err err;
    char *p;
    if (!out || !out_slot || !extra || !uuid_ok(uuid_a) || !uuid_ok(uuid_b) || !extra_ok(extra))
        return NS_ERR_RANGE;
    if (capacity < len(KEY) + 36 + 1 + len(extra) + 1)
        return NS_ERR_SIZE;
    err = ns_loader_prepare_boot(ops, context, path_a, path_b, &slot, &marker);
    if (err != NS_OK)
        return err;
    p = put(put(out, KEY), slot == NS_SLOT_A ? uuid_a : uuid_b);
    if (*extra) p = put(put(p, " "), extra);
    *p = '\0';
    *out_slot = slot;
    return NS_OK;
}
