/* pass/constfold.c - target-independent constant propagation and folding.
 *
 * Within each basic block, vregs known to hold a constant are replaced by
 * immediates, instructions whose operands are all immediate are evaluated at
 * compile time (using the same ir_eval_* routines as the interpreter), and
 * conditional branches on a constant become unconditional. Division by zero
 * is never folded. */
#include <stdlib.h>
#include <string.h>
#include "pass/pass.h"

/* Forward declarations - implemented in ir/eval.c */
int ir_eval_binop(ir_opcode_t op, int32_t a, int32_t b, int32_t *r);
int32_t ir_eval_unop(ir_opcode_t op, int32_t a);

static void to_const(ir_instr_t *in, int32_t k) {
    in->op = IR_CONST;
    in->a = vimm(k);
    in->b = vnone();
}

static int constfold_run(ir_func_t *fn) {
    int changed = 0, n = fn->nvregs;
    unsigned char *known = xcalloc(n ? n : 1, 1);
    int32_t *val = xcalloc(n ? n : 1, sizeof(int32_t));

    for (int b = 0; b < fn->nblocks; b++) {
        memset(known, 0, n ? n : 1);
        ir_block_t *blk = fn->blocks[b];
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];

            for (int u = 0; u < ir_instr_nuses(in); u++) {
                ir_val_t *v = ir_instr_use(in, u);
                if (v && v->kind == VAL_REG && v->v >= 0 && v->v < n && known[v->v]) {
                    *v = vimm(val[v->v]);
                    changed = 1;
                }
            }

            unsigned fl = ir_op_flags(in->op);
            int32_t r;
            if ((fl & OPF_BINARY) && in->a.kind == VAL_IMM && in->b.kind == VAL_IMM &&
                ir_eval_binop(in->op, in->a.v, in->b.v, &r)) {
                to_const(in, r);
                changed = 1;
            } else if ((in->op == IR_MOV || in->op == IR_NEG || in->op == IR_NOT) && in->a.kind == VAL_IMM) {
                to_const(in, ir_eval_unop(in->op, in->a.v));
                changed = 1;
            } else if (in->op == IR_BRCOND && in->a.kind == VAL_IMM) {
                in->target[0] = in->a.v ? in->target[0] : in->target[1];
                in->target[1] = -1;
                in->op = IR_BR;
                in->a = vnone();
                changed = 1;
            }

            int d = ir_instr_def(in);
            if (d >= 0 && d < n) {
                known[d] = (in->op == IR_CONST);
                if (known[d]) val[d] = in->a.v;
            }
        }
    }
    free(known);
    free(val);
    return changed;
}

pass_t constfold_pass = {
    .name = "constfold",
    .desc = "block-local constant propagation and folding",
    .preserves = 0,
    .run = constfold_run,
};
