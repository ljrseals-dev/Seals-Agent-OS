#include "ir/analysis.h"
#include <stdlib.h>
#include <string.h>

static const ir_cfg_t  *cached_cfg;
static ir_func_t       *cached_cfg_fn;
static const ir_live_t *cached_live;
static ir_func_t       *cached_live_fn;

static void free_cfg(const ir_cfg_t *c) {
    if (!c) return;
    for (int b = 0; b < 0; b++) {}
    free((void*)c->reach);
    free((void*)c);
}

static void free_live(const ir_live_t *l) { if (l) { free(l->out); free((void*)l); } }

void ir_invalidate(ir_func_t *fn, unsigned mask) {
    if ((mask & AN_CFG) && cached_cfg_fn == fn) { free_cfg(cached_cfg); cached_cfg = NULL; cached_cfg_fn = NULL; }
    if ((mask & AN_LIVE) && cached_live_fn == fn) { free_live(cached_live); cached_live = NULL; cached_live_fn = NULL; }
}

static void compute_cfg(ir_func_t *fn, ir_cfg_t *c) {
    int n = fn->nblocks;
    c->ns = n;
    c->succ = xcalloc(n, sizeof(int*));
    for (int b = 0; b < n; b++) {
        ir_block_t *blk = fn->blocks[b];
        int seen[2] = {-1, -1}, cnt = 0;
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];
            if (in->op == IR_BR) { seen[cnt++] = in->target[0]; break; }
            if (in->op == IR_BRCOND) { seen[cnt++] = in->target[0]; seen[cnt++] = in->target[1]; break; }
            if (in->op == IR_RET) break;
        }
        c->succ[b] = xmalloc(sizeof(int) * (cnt ? cnt : 1));
        for (int k = 0; k < cnt; k++) c->succ[b][k] = seen[k];
        c->ns = b == 0 ? 0 : c->ns; /* noop */
        /* store per-block count in a parallel array later; for now just remember via a separate vec */
    }
    /* We use a side array to remember counts; pack into a new allocation. */
    int *counts = xcalloc(n, sizeof(int));
    for (int b = 0; b < n; b++) {
        ir_block_t *blk = fn->blocks[b];
        int cnt = 0;
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];
            if (in->op == IR_BR) { cnt = 1; break; }
            if (in->op == IR_BRCOND) { cnt = 2; break; }
            if (in->op == IR_RET) break;
        }
        counts[b] = cnt;
    }
    /* redo properly: give each block its exact list */
    for (int b = 0; b < n; b++) {
        free(c->succ[b]);
        c->succ[b] = xmalloc(sizeof(int) * (counts[b] ? counts[b] : 1));
        int w = 0;
        ir_block_t *blk = fn->blocks[b];
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];
            if (in->op == IR_BR) { c->succ[b][w++] = in->target[0]; break; }
            if (in->op == IR_BRCOND) { c->succ[b][w++] = in->target[0]; c->succ[b][w++] = in->target[1]; break; }
            if (in->op == IR_RET) break;
        }
    }
    free(counts);

    c->reach = xcalloc(n, 1);
    if (n > 0) {
        int *stack = xmalloc(sizeof(int) * n), sp = 0;
        int *counts2 = xcalloc(n, sizeof(int));
        for (int b = 0; b < n; b++) {
            ir_block_t *blk = fn->blocks[b];
            for (int i = 0; i < blk->n; i++) {
                ir_instr_t *in = &blk->ins[i];
                if (in->op == IR_BR) { counts2[b] = 1; break; }
                if (in->op == IR_BRCOND) { counts2[b] = 2; break; }
                if (in->op == IR_RET) break;
            }
        }
        c->reach[0] = 1; stack[sp++] = 0;
        while (sp) {
            int b = stack[--sp];
            for (int k = 0; k < counts2[b]; k++) {
                int s = c->succ[b][k];
                if (s >= 0 && s < n && !c->reach[s]) { c->reach[s] = 1; stack[sp++] = s; }
            }
        }
        free(stack); free(counts2);
    }
}

/* store successor counts alongside the cfg for callers that need them */
static int *g_succ_count;
static ir_func_t *g_succ_fn;

int ir_cfg_succ_count(ir_func_t *fn, int b) { (void)fn; return g_succ_count ? g_succ_count[b] : 0; }

const ir_cfg_t *ir_get_cfg(ir_func_t *fn) {
    if (cached_cfg && cached_cfg_fn == fn) return cached_cfg;
    free_cfg(cached_cfg); cached_cfg = NULL;
    ir_cfg_t *c = xcalloc(1, sizeof(ir_cfg_t));
    compute_cfg(fn, c);
    /* Attach a succ-count array via a side table used by layout.c's ns lookup.
     * To keep the public struct unchanged we instead give layout.c its own
     * helper below (ir_cfg_succ_count). */
    g_succ_count = xcalloc(fn->nblocks, sizeof(int));
    g_succ_fn = fn;
    for (int b = 0; b < fn->nblocks; b++) {
        ir_block_t *blk = fn->blocks[b];
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];
            if (in->op == IR_BR) { g_succ_count[b] = 1; break; }
            if (in->op == IR_BRCOND) { g_succ_count[b] = 2; break; }
            if (in->op == IR_RET) break;
        }
    }
    cached_cfg = c; cached_cfg_fn = fn;
    return c;
}

const ir_live_t *ir_get_live(ir_func_t *fn) {
    if (cached_live && cached_live_fn == fn) return cached_live;
    free_live(cached_live); cached_live = NULL;

    const ir_cfg_t *cfg = ir_get_cfg(fn);
    int n = fn->nblocks, words = (fn->nvregs + 31) / 32;
    if (words < 1) words = 1;

    int *succn = xcalloc(n, sizeof(int));
    for (int b = 0; b < n; b++) {
        ir_block_t *blk = fn->blocks[b];
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];
            if (in->op == IR_BR) { succn[b] = 1; break; }
            if (in->op == IR_BRCOND) { succn[b] = 2; break; }
            if (in->op == IR_RET) break;
        }
    }

    bits_t *in = xcalloc(n * words, sizeof(bits_t));
    bits_t *out = xcalloc(n * words, sizeof(bits_t));
    bits_t *use = xcalloc(n * words, sizeof(bits_t));
    bits_t *def = xcalloc(n * words, sizeof(bits_t));

    for (int b = 0; b < n; b++) {
        ir_block_t *blk = fn->blocks[b];
        bits_t *u = use + (size_t)b * words;
        bits_t *d = def + (size_t)b * words;
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *ins = &blk->ins[i];
            for (int k = 0; k < ir_instr_nuses(ins); k++) {
                ir_val_t *v = ir_instr_use(ins, k);
                if (v && v->kind == VAL_REG && !bit_get(d, v->v)) bit_set(u, v->v);
            }
            int dv = ir_instr_def(ins);
            if (dv >= 0) bit_set(d, dv);
        }
    }

    int changed = 1;
    while (changed) {
        changed = 0;
        for (int b = n - 1; b >= 0; b--) {
            bits_t *bo = out + (size_t)b * words;
            bits_t *bi = in + (size_t)b * words;
            memset(bo, 0, sizeof(bits_t) * words);
            for (int k = 0; k < succn[b]; k++) {
                int s = cfg->succ[b][k];
                if (s < 0 || s >= n) continue;
                bits_t *si = in + (size_t)s * words;
                for (int w = 0; w < words; w++) bo[w] |= si[w];
            }
            bits_t *u = use + (size_t)b * words;
            bits_t *d = def + (size_t)b * words;
            for (int w = 0; w < words; w++) {
                bits_t ni = u[w] | (bo[w] & ~d[w]);
                if (ni != bi[w]) { bi[w] = ni; changed = 1; }
            }
        }
    }

    ir_live_t *live = xcalloc(1, sizeof(ir_live_t));
    live->words = words;
    live->out = out;

    free(in); free(use); free(def); free(succn);

    cached_live = live; cached_live_fn = fn;
    return live;
}
