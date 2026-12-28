/* pass/dce.c - remove unreachable blocks and unused pure computations. */
#include <stdlib.h>
#include <string.h>
#include "ir/analysis.h"
#include "pass/pass.h"

static int dce_run(ir_func_t *fn) {
    int changed = 0;
    const ir_cfg_t *cfg = ir_get_cfg(fn);
    int n = fn->nblocks;
    if (n == 0) return 0;

    /* Mark unreachable blocks */
    char *kill = xcalloc(n, 1);
    int any_unreach = 0;
    for (int b = 0; b < n; b++) {
        if (!cfg->reach[b]) {
            kill[b] = 1;
            any_unreach = 1;
        }
    }
    if (any_unreach) {
        ir_func_remove_blocks(fn, kill);
        ir_invalidate(fn, AN_ALL);
        changed = 1;
        free(kill);
        return changed; /* recompute analyses next time */
    }
    free(kill);

    /* Local DCE: remove pure instructions whose result is never used */
    int again = 1;
    while (again) {
        again = 0;
        /* fetch every round: ir_invalidate() below frees the previous result */
        const ir_live_t *live = ir_get_live(fn);
        int words = live->words;
        for (int b = 0; b < fn->nblocks; b++) {
            ir_block_t *blk = fn->blocks[b];
            bits_t *cur = xmalloc(sizeof(bits_t) * words);
            memcpy(cur, live->out + (size_t)b * words, sizeof(bits_t) * words);
            char *dead = xcalloc(blk->n, 1);
            int removed = 0;
            for (int i = blk->n - 1; i >= 0; i--) {
                ir_instr_t *in = &blk->ins[i];
                int d = ir_instr_def(in);
                int is_dead = d >= 0 && !bit_get(cur, d);
                if (is_dead && !(ir_op_flags(in->op) & OPF_SIDE)) {
                    dead[i] = 1;
                    removed = 1;
                    continue;
                }
                if (is_dead && in->op == IR_CALL) {
                    in->dst = -1;
                    removed = 1;
                    d = -1;
                }
                if (d >= 0) bit_clr(cur, d);
                for (int u = 0; u < ir_instr_nuses(in); u++) {
                    ir_val_t *v = ir_instr_use(in, u);
                    if (v && v->kind == VAL_REG) bit_set(cur, v->v);
                }
            }
            if (removed) {
                int w = 0;
                for (int i = 0; i < blk->n; i++) {
                    if (dead[i]) {
                        free(blk->ins[i].callee);
                        free(blk->ins[i].args);
                        continue;
                    }
                    blk->ins[w++] = blk->ins[i];
                }
                blk->n = w;
                changed = again = 1;
            }
            free(dead);
            free(cur);
        }
        if (again) ir_invalidate(fn, AN_ALL);
    }
    return changed;
}

pass_t dce_pass = {
    .name = "dce",
    .desc = "remove unreachable blocks and unused pure computations",
    .preserves = 0,
    .run = dce_run,
};
