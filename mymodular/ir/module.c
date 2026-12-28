#include "ir/module.h"
#include <stdlib.h>
#include <string.h>

ir_instr_t ir_mk_const(int32_t k) { ir_instr_t i = {0}; i.op = IR_CONST; i.a = vimm(k); i.dst = -1; i.target[0] = i.target[1] = -1; return i; }
ir_instr_t ir_mk_binop(ir_opcode_t op, ir_val_t a, ir_val_t b) { ir_instr_t i = {0}; i.op = op; i.a = a; i.b = b; i.dst = -1; i.target[0] = i.target[1] = -1; return i; }
ir_instr_t ir_mk_unop(ir_opcode_t op, ir_val_t a) { return ir_mk_binop(op, a, vnone()); }
ir_instr_t ir_mk_mov(ir_val_t a) { return ir_mk_unop(IR_MOV, a); }
ir_instr_t ir_mk_br(int target) { ir_instr_t i = {0}; i.op = IR_BR; i.a = i.b = vnone(); i.dst = -1; i.target[0] = target; i.target[1] = -1; return i; }
ir_instr_t ir_mk_brcond(ir_val_t cond, int t, int f) { ir_instr_t i = {0}; i.op = IR_BRCOND; i.a = cond; i.dst = -1; i.target[0] = t; i.target[1] = f; return i; }
ir_instr_t ir_mk_ret(ir_val_t v) { ir_instr_t i = {0}; i.op = IR_RET; i.a = v; i.dst = -1; i.target[0] = i.target[1] = -1; return i; }
ir_instr_t ir_mk_call(const char *callee, ir_val_t *args, int nargs) {
    ir_instr_t i = {0}; i.op = IR_CALL; i.dst = -1; i.callee = xstrdup(callee);
    i.nargs = nargs; i.args = xmalloc(sizeof(ir_val_t) * (nargs ? nargs : 1));
    memcpy(i.args, args, sizeof(ir_val_t) * nargs);
    i.target[0] = i.target[1] = -1; return i;
}
ir_instr_t ir_mk_load(ir_val_t base, ir_val_t off) { return ir_mk_binop(IR_LOAD, base, off); }
ir_instr_t ir_mk_store(ir_val_t base, ir_val_t off, ir_val_t val) { ir_instr_t i = ir_mk_binop(IR_STORE, base, off); i.c = val; return i; }
ir_instr_t ir_mk_alloc(int32_t n) { return ir_mk_unop(IR_ALLOC, vimm(n)); }

unsigned ir_op_flags(ir_opcode_t op) {
    unsigned f = 0;
    switch (op) {
    case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
    case IR_AND: case IR_OR: case IR_XOR: case IR_SHL: case IR_SHR:
        f = OPF_BINARY; break;
    case IR_LT: case IR_GT: case IR_LE: case IR_GE: case IR_EQ: case IR_NE:
        f = OPF_BINARY | OPF_CMP; break;
    case IR_MOV: case IR_NEG: case IR_NOT: f = OPF_UNARY; break;
    case IR_CALL: case IR_STORE: case IR_RET: case IR_BR: case IR_BRCOND:
        f = OPF_SIDE; break;
    default: break;
    }
    if (op == IR_ADD || op == IR_MUL || op == IR_AND || op == IR_OR || op == IR_XOR || op == IR_EQ || op == IR_NE)
        f |= OPF_COMM;
    return f;
}

int ir_instr_def(ir_instr_t *in) {
    switch (in->op) {
    case IR_CONST: case IR_MOV: case IR_NEG: case IR_NOT:
    case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
    case IR_AND: case IR_OR: case IR_XOR: case IR_SHL: case IR_SHR:
    case IR_LT: case IR_GT: case IR_LE: case IR_GE: case IR_EQ: case IR_NE:
    case IR_LOAD: case IR_ALLOC: case IR_CALL:
        return in->dst;
    default: return -1;
    }
}

int ir_instr_nuses(ir_instr_t *in) {
    switch (in->op) {
    case IR_MOV: case IR_NEG: case IR_NOT: case IR_BRCOND: case IR_RET: return 1;
    case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
    case IR_AND: case IR_OR: case IR_XOR: case IR_SHL: case IR_SHR:
    case IR_LT: case IR_GT: case IR_LE: case IR_GE: case IR_EQ: case IR_NE:
    case IR_LOAD: return 2;
    case IR_STORE: return 3;
    case IR_CALL: return in->nargs;
    default: return 0;
    }
}

ir_val_t *ir_instr_use(ir_instr_t *in, int i) {
    switch (in->op) {
    case IR_MOV: case IR_NEG: case IR_NOT: case IR_BRCOND: case IR_RET:
        return &in->a;
    case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
    case IR_AND: case IR_OR: case IR_XOR: case IR_SHL: case IR_SHR:
    case IR_LT: case IR_GT: case IR_LE: case IR_GE: case IR_EQ: case IR_NE:
    case IR_LOAD:
        return i == 0 ? &in->a : &in->b;
    case IR_STORE:
        return i == 0 ? &in->a : i == 1 ? &in->b : &in->c;
    case IR_CALL:
        return i < in->nargs ? &in->args[i] : NULL;
    default:
        return NULL;
    }
}

ir_module_t *ir_module_new(void) { return xcalloc(1, sizeof(ir_module_t)); }

void ir_module_free(ir_module_t *m) {
    if (!m) return;
    for (int f = 0; f < m->nfuncs; f++) {
        ir_func_t *fn = m->funcs[f];
        for (int b = 0; b < fn->nblocks; b++) {
            ir_block_t *blk = fn->blocks[b];
            for (int i = 0; i < blk->n; i++) { free(blk->ins[i].callee); free(blk->ins[i].args); }
            free(blk->ins); free(blk);
        }
        free(fn->blocks); free(fn->name); free(fn);
    }
    free(m->funcs); free(m);
}

ir_func_t *ir_func_new(ir_module_t *m, const char *name, int nparams) {
    ir_func_t *fn = xcalloc(1, sizeof(ir_func_t));
    fn->name = xstrdup(name); fn->nparams = nparams;
    if (m->nfuncs == m->fcap) { m->fcap = m->fcap ? m->fcap * 2 : 4; m->funcs = xrealloc(m->funcs, sizeof(ir_func_t*) * m->fcap); }
    m->funcs[m->nfuncs++] = fn;
    return fn;
}

int ir_func_new_block(ir_func_t *fn) {
    ir_block_t *b = xcalloc(1, sizeof(ir_block_t));
    if (fn->nblocks == fn->bcap) { fn->bcap = fn->bcap ? fn->bcap * 2 : 8; fn->blocks = xrealloc(fn->blocks, sizeof(ir_block_t*) * fn->bcap); }
    fn->blocks[fn->nblocks] = b;
    return fn->nblocks++;
}

int ir_func_new_vreg(ir_func_t *fn) { return fn->nvregs++; }

void ir_block_append(ir_block_t *b, ir_instr_t in) {
    if (b->n == b->cap) { b->cap = b->cap ? b->cap * 2 : 8; b->ins = xrealloc(b->ins, sizeof(ir_instr_t) * b->cap); }
    b->ins[b->n++] = in;
}

void ir_func_reorder(ir_func_t *fn, const int *order) {
    ir_block_t **nb = xmalloc(sizeof(ir_block_t*) * fn->nblocks);
    for (int i = 0; i < fn->nblocks; i++) nb[i] = fn->blocks[order[i]];
    memcpy(fn->blocks, nb, sizeof(ir_block_t*) * fn->nblocks);
    free(nb);
    /* remap branch targets */
    int *rev = xmalloc(sizeof(int) * fn->nblocks);
    for (int i = 0; i < fn->nblocks; i++) rev[order[i]] = i;
    for (int b = 0; b < fn->nblocks; b++) for (int i = 0; i < fn->blocks[b]->n; i++) {
        ir_instr_t *in = &fn->blocks[b]->ins[i];
        if (in->target[0] >= 0) in->target[0] = rev[in->target[0]];
        if (in->target[1] >= 0) in->target[1] = rev[in->target[1]];
    }
    free(rev);
}

void ir_func_remove_blocks(ir_func_t *fn, const char *kill) {
    int old_n = fn->nblocks, w = 0;
    int *map = xmalloc(sizeof(int) * (old_n ? old_n : 1)); /* old index -> new index */
    for (int b = 0; b < old_n; b++) {
        if (!kill[b]) { map[b] = w; fn->blocks[w++] = fn->blocks[b]; continue; }
        map[b] = 0; /* only dead code after a terminator can still name it */
        ir_block_t *blk = fn->blocks[b];
        for (int i = 0; i < blk->n; i++) { free(blk->ins[i].callee); free(blk->ins[i].args); }
        free(blk->ins); free(blk);
    }
    fn->nblocks = w;
    for (int b = 0; b < w; b++) for (int i = 0; i < fn->blocks[b]->n; i++) {
        ir_instr_t *in = &fn->blocks[b]->ins[i];
        if (in->op != IR_BR && in->op != IR_BRCOND) continue;
        for (int k = 0; k < (in->op == IR_BR ? 1 : 2); k++)
            if (in->target[k] >= 0 && in->target[k] < old_n) in->target[k] = map[in->target[k]];
    }
    free(map);
}

ir_func_t *ir_module_find(ir_module_t *m, const char *name) {
    for (int f = 0; f < m->nfuncs; f++) if (!strcmp(m->funcs[f]->name, name)) return m->funcs[f];
    return NULL;
}
