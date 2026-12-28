/* NORTHSTAR boot selector for UEFI. Declarations follow the public UEFI specification. */
#include "northstar/boot_args.h"
#define MS __attribute__((ms_abi))
typedef uint64_t st; typedef void *hd;
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } guid;
typedef struct { void *reset; st (MS *out)(void *, const uint16_t *); } conout;
typedef struct file file;
struct file { uint64_t rev;
    st (MS *open)(file *, file **, const uint16_t *, uint64_t, uint64_t);
    st (MS *close)(file *); st (MS *del)(file *);
    st (MS *read)(file *, uint64_t *, void *);
    st (MS *write)(file *, uint64_t *, const void *);
    void *getpos, *setpos, *getinfo, *setinfo; st (MS *flush)(file *); };
typedef struct { uint64_t rev; st (MS *volume)(void *, file **); } fs;
typedef struct { uint8_t x[64]; conout *con; uint8_t y[24]; uint8_t *boot; } systab;
typedef struct { uint8_t x[24]; hd device; } image;
#define NOT_FOUND 0x800000000000000EULL

static int wide(const char *s, uint16_t *w) { int i; for (i = 0; s[i] && i < 127; i++) w[i] = (uint8_t)s[i]; w[i] = 0; return !s[i]; }
static uintptr_t openr(void *root, const char *p, void **h) {
    uint16_t w[128]; file *f; st e;
    if (!wide(p, w)) return 1ULL << 63;
    e = ((file *)root)->open(root, &f, w, 1, 0);
    if (e == NOT_FOUND) return NS_STORAGE_NOT_FOUND;
    if (!e) *h = f;
    return e;
}
static uintptr_t openw(void *root, const char *p, void **h) {
    uint16_t w[128]; file *f; file *r = root; st e;
    if (!wide(p, w)) return 1ULL << 63;
    e = r->open(r, &f, w, 3, 0);
    if (!e) e = f->del(f); else if (e == NOT_FOUND) e = 0;
    if (e) return e;
    e = r->open(r, &f, w, 3 | (1ULL << 63), 0);
    if (!e) *h = f;
    return e;
}
static uintptr_t rd(void *c, void *h, uint8_t *b, size_t cap, size_t *n) { uint64_t s = cap; st e = ((file *)h)->read(h, &s, b); (void)c; *n = s; return e; }
static uintptr_t wr(void *c, void *h, const uint8_t *b, size_t len, size_t *n) { uint64_t s = len; st e = ((file *)h)->write(h, &s, b); (void)c; *n = s; return e; }
static uintptr_t fl(void *c, void *h) { (void)c; return ((file *)h)->flush(h); }
static uintptr_t cl(void *c, void *h) { (void)c; return ((file *)h)->close(h); }

static void say(systab *s, const char *t) { uint16_t w[128]; wide(t, w); s->con->out(s->con, w); }

MS st efi_main(hd self, systab *s) {
    guid li = {0x5B1B31A1, 0x9562, 0x11d2, {0x8E,0x3F,0x00,0xA0,0xC9,0x69,0x72,0x3B}};
    guid sf = {0x964e5b22, 0x6459, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
    st (MS *handle)(hd, guid *, void **) = *(void **)(s->boot + 152);
    st (MS *stall)(uint64_t) = *(void **)(s->boot + 248);
    ns_storage_ops ops; /* built at run time: no load-time relocations */
    image *img; fs *v; file *root; char args[128]; ns_slot slot; ns_err e;
    ops.open_read = openr; ops.open_write_truncate = openw; ops.read = rd;
    ops.write = wr; ops.flush = fl; ops.close = cl;
    say(s, "NORTHSTAR boot selector\r\n");
    if (handle(self, &li, (void **)&img) || handle(img->device, &sf, (void **)&v) || v->volume(v, &root)) {
        say(s, "cannot open the EFI partition\r\n"); return 1;
    }
    /* Example UUIDs: replace with the two slot root UUIDs. */
    e = ns_loader_boot_args(&ops, root, "\\EFI\\NORTHSTAR\\marker-a", "\\EFI\\NORTHSTAR\\marker-b",
        "aaaaaaaa-0000-0000-0000-000000000001", "bbbbbbbb-0000-0000-0000-000000000002",
        "-v", args, sizeof args, &slot);
    if (e != NS_OK) say(s, "no usable marker; no slot chosen\r\n");
    else { say(s, slot == NS_SLOT_A ? "slot A: " : "slot B: "); say(s, args); say(s, "\r\n"); }
    stall(3000000);
    return e != NS_OK;
}
