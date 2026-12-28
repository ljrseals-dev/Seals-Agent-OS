/* Host check without QEMU: load BOOTX64.EFI away from its preferred address and
 * call it with a stand-in firmware. Exercises our code, not real UEFI behaviour. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#define MS __attribute__((ms_abi))
typedef uint64_t st;
static struct mem { uint8_t d[2][64]; size_t n[2], pos; } disk;
typedef struct file { uint64_t rev; void *fn[10]; int i; } file;
static file root, f[2];
static MS st f_close(file *h) { (void)h; return 0; }
static MS st f_del(file *h) { disk.n[h->i] = 0; return 0; }
static MS st f_read(file *h, uint64_t *n, void *b) { size_t left = disk.n[h->i] - disk.pos; if (*n > left) *n = left; memcpy(b, disk.d[h->i] + disk.pos, *n); disk.pos += *n; return 0; }
static MS st f_write(file *h, uint64_t *n, const void *b) { assert(disk.n[h->i] + *n <= 64); memcpy(disk.d[h->i] + disk.n[h->i], b, *n); disk.n[h->i] += *n; return 0; }
static MS st f_open(file *r, file **out, const uint16_t *p, uint64_t mode, uint64_t a) {
    int n = 0, i; (void)r; (void)a; while (p[n]) n++; i = p[n - 1] == 'b';
    if (!disk.n[i] && !(mode >> 63)) return 0x800000000000000EULL;
    disk.pos = 0; *out = &f[i]; return 0;
}
static MS st vol(void *v, file **r) { (void)v; *r = &root; return 0; }
static struct { uint64_t rev; void *volume; } sfs = { 0, (void *)vol };
static struct { uint8_t x[24]; void *dev; } img;
static MS st handle(void *h, uint32_t *g, void **out) { (void)h; *out = g[0] == 0x5B1B31A1 ? (void *)&img : (void *)&sfs; return 0; }
static MS st stall(uint64_t us) { (void)us; return 0; }
static MS st print(void *c, const uint16_t *s) { (void)c; while (*s) putchar(*s++); return 0; }
int main(void) {
    static uint8_t raw[1 << 20], boot[512], sys[128];
    struct { void *reset, *out; } con = { 0, (void *)print };
    FILE *in = fopen("out/BOOTX64.EFI", "rb"); assert(in); size_t len = fread(raw, 1, sizeof raw, in); fclose(in); assert(len > 512);
    uint8_t *pe = raw + *(uint32_t *)(raw + 0x3c), *opt = pe + 24;
    uint16_t nsec = *(uint16_t *)(pe + 6), optsz = *(uint16_t *)(pe + 20);
    uint32_t entry = *(uint32_t *)(opt + 16), size = *(uint32_t *)(opt + 56);
    uint64_t base = *(uint64_t *)(opt + 24);
    uint8_t *m = mmap(0, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(m != MAP_FAILED && (uint64_t)(uintptr_t)m != base);
    for (int s = 0; s < nsec; s++) {
        uint8_t *h = opt + optsz + 40 * s; uint32_t vsz = *(uint32_t *)(h + 8), va = *(uint32_t *)(h + 12), rsz = *(uint32_t *)(h + 16), off = *(uint32_t *)(h + 20);
        if (va < size) memcpy(m + va, raw + off, vsz < rsz ? vsz : rsz);
    }
    for (int i = 0; i < 2; i++) { f[i].i = i; f[i].fn[1] = (void *)f_close; f[i].fn[2] = (void *)f_del; f[i].fn[3] = (void *)f_read; f[i].fn[4] = (void *)f_write; f[i].fn[9] = (void *)f_close; }
    root.fn[0] = (void *)f_open;
    *(void **)(boot + 152) = (void *)handle; *(void **)(boot + 248) = (void *)stall;
    *(void **)(sys + 64) = &con; *(void **)(sys + 96) = boot;
    FILE *mk = fopen("out/marker-a", "rb"); assert(mk); disk.n[0] = fread(disk.d[0], 1, 64, mk); fclose(mk);
    st (MS *run)(void *, void *) = (void *)(m + entry);
    for (int i = 0; i < 4; i++) assert(run((void *)1, sys) == 0);
    puts("fake firmware run finished");
    return 0;
}
