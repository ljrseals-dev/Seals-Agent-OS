#include <stdlib.h>
#include "pass/pass.h"

static void to_mov(ir_instr_t *in, ir_val_t v) { in->op = IR_MOV; in->a = v; in->b = vnone(); }
static void to_const(ir_instr_t *in, int32_t k) { in->op = IR_CONST; in->a = vimm(k); in->b = vnone(); }
static void to_unop(ir_instr_t *in, ir_opcode_t op, ir_val_t v) { in->op = op; in->a = v; in->b = vnone(); }

static int mirror(ir_opcode_t op) {
    switch (op) {
    case IR_LT: return IR_GT; case IR_GT: return IR_LT;
    case IR_LE: return IR_GE; case IR_GE: return IR_LE;
    default: return op;
    }
}

static int simplify(ir_instr_t *in) {
    unsigned fl = ir_op_flags(in->op);
    if (!(fl & OPF_BINARY)) return 0;
    int changed = 0;

    if (in->a.kind == VAL_IMM && in->b.kind == VAL_REG && (fl & (OPF_COMM | OPF_CMP))) {
        ir_val_t t = in->a; in->a = in->b; in->b = t;
        in->op = (ir_opcode_t)mirror(in->op);
        fl = ir_op_flags(in->op);
        changed = 1;
    }
    if (in->op == IR_SUB && in->a.kind == VAL_REG && in->b.kind == VAL_IMM) {
        in->op = IR_ADD;
        in->b = vimm((int32_t)(0u - (uint32_t)in->b.v));
        changed = 1;
    }

    if (in->a.kind == VAL_REG && in->b.kind == VAL_IMM) {
        ir_val_t x = in->a; int32_t k = in->b.v;
        switch (in->op) {
        case IR_ADD: if (k == 0) { to_mov(in, x); return 1; } break;
        case IR_MUL:
            if (k == 0) { to_const(in, 0); return 1; }
            if (k == 1) { to_mov(in, x); return 1; }
            if (k == -1) { to_unop(in, IR_NEG, x); return 1; }
            if (k > 1 && (k & (k - 1)) == 0) {
                int s = 0; while ((1 << s) != k) s++;
                in->op = IR_SHL; in->b = vimm(s); return 1;
            }
            break;
        case IR_DIV:
            if (k == 1) { to_mov(in, x); return 1; }
            if (k == -1) { to_unop(in, IR_NEG, x); return 1; }
            break;
        case IR_MOD: if (k == 1 || k == -1) { to_const(in, 0); return 1; } break;
        case IR_AND:
            if (k == 0) { to_const(in, 0); return 1; }
            if (k == -1) { to_mov(in, x); return 1; }
            break;
        case IR_OR:
            if (k == 0) { to_mov(in, x); return 1; }
            if (k == -1) { to_const(in, -1); return 1; }
            break;
        case IR_XOR: if (k == 0) { to_mov(in, x); return 1; } break;
        case IR_SHL: case IR_SHR: if ((k & 31) == 0) { to_mov(in, x); return 1; } break;
        default: break;
        }
    } else if (in->a.kind == VAL_REG && in->b.kind == VAL_REG && in->a.v == in->b.v) {
        ir_val_t x = in->a;
        switch (in->op) {
        case IR_SUB: case IR_XOR: case IR_NE: case IR_LT: case IR_GT: to_const(in, 0); return 1;
        case IR_LE: case IR_GE: case IR_EQ: to_const(in, 1); return 1;
        default: break;
        }
        (void)x;
    }
    return changed;
}

static int peephole_run(ir_func_t *fn) {
    int changed = 0;
    for (int b = 0; b < fn->nblocks; b++) {
        ir_block_t *blk = fn->blocks[b];
        for (int i = 0; i < blk->n; i++) {
            if (simplify(&blk->ins[i])) changed = 1;

            ir_instr_t *in = &blk->ins[i];
            /* brcond with identical targets -> br */
            if (in->op == IR_BRCOND && in->target[0] == in->target[1]) {
                in->op = IR_BR; in->a = vnone(); in->target[1] = -1;
                changed = 1;
            }
            /* branch threading: br -> block with only a br -> final block */
            if (in->op == IR_BR) {
                int t = in->target[0];
                while (t >= 0 && t < fn->nblocks) {
                    ir_block_t *tb = fn->blocks[t];
                    if (tb->n == 1 && tb->ins[0].op == IR_BR && tb->ins[0].target[0] != t) {
                        in->target[0] = tb->ins[0].target[0];
                        t = in->target[0];
                        changed = 1;
                    } else break;
                }
            }
            if (in->op == IR_BRCOND) {
                for (int k = 0; k < 2; k++) {
                    int t = in->target[k];
                    while (t >= 0 && t < fn->nblocks) {
                        ir_block_t *tb = fn->blocks[t];
                        if (tb->n == 1 && tb->ins[0].op == IR_BR && tb->ins[0].target[0] != t) {
                            in->target[k] = tb->ins[0].target[0];
                            t = in->target[k];
                            changed = 1;
                        } else break;
                    }
                }
            }
        }
    }
    return changed;
}

pass_t peephole_pass = {
    .name = "peephole",
    .desc = "local pattern-based simplifications",
    .preserves = 0,
    .run = peephole_run,
};
