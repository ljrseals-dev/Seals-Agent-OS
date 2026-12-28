/* pass/layout.c - order blocks by depth-first preorder from the entry so that
 * branch targets tend to fall through. Purely a placement pass. */
#include <stdlib.h>
#include "ir/analysis.h"
#include "pass/pass.h"

/* Helper because public cfg does not expose nsucc array. */
static int succ_count(ir_func_t *fn, int b) {
    ir_block_t *blk = fn->blocks[b];
    for (int i = 0; i < blk->n; i++) {
        ir_instr_t *in = &blk->ins[i];
        if (in->op == IR_BR) return 1;
        if (in->op == IR_BRCOND) return 2;
        if (in->op == IR_RET) return 0;
    }
    return 0;
}

static int layout_run(ir_func_t *fn) {
    const ir_cfg_t *cfg = ir_get_cfg(fn);
    int n = fn->nblocks;
    if (n <= 1) return 0;
    int *order = xmalloc(sizeof(int) * n), cnt = 0;
    int *stack = xmalloc(sizeof(int) * (n + 1)), *idx = xcalloc(n, sizeof(int));
    char *seen = xcalloc(n, 1);
    int sp = 0;
    stack[sp++] = 0;
    seen[0] = 1;
    order[cnt++] = 0;
    while (sp) {
        int b = stack[sp - 1];
        int ns = succ_count(fn, b);
        if (idx[b] < ns) {
            int s = cfg->succ[b][idx[b]++];
            if (s >= 0 && s < n && !seen[s]) { seen[s] = 1; order[cnt++] = s; stack[sp++] = s; }
        } else {
            sp--;
        }
    }
    for (int b = 0; b < n; b++)
        if (!seen[b]) order[cnt++] = b;

    int same = 1;
    for (int i = 0; i < n; i++)
        if (order[i] != i) { same = 0; break; }
    if (!same) ir_func_reorder(fn, order);
    free(order); free(stack); free(idx); free(seen);
    return !same;
}

pass_t layout_pass = {
    .name = "layout",
    .desc = "DFS block placement for fallthrough",
    .preserves = 0,
    .run = layout_run,
};
