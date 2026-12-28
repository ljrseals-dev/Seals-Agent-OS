#include "ir/module.h"
#include <stdlib.h>
#include <string.h>

#define HEAP_WORDS 65536
static int32_t mem[HEAP_WORDS];
static int32_t next_heap;
static int32_t g_regs[256];
static int g_return_value;
static int g_depth;
#define MAX_CALL_DEPTH 1000

static int32_t ev(ir_val_t v) { return v.kind == VAL_REG ? g_regs[v.v & 255] : v.v; }

static int exec_func(ir_func_t *fn, int32_t *args, int nargs) {
    (void)nargs;
    memset(g_regs, 0, sizeof g_regs);
    for (int i = 0; i < fn->nparams; i++) g_regs[i] = args[i];

    int b = 0, steps = 0;
    while (b >= 0 && b < fn->nblocks && steps++ < 10000000) {
        ir_block_t *blk = fn->blocks[b];
        int next_b = b + 1;
        for (int i = 0; i < blk->n; i++) {
            ir_instr_t *in = &blk->ins[i];
            int32_t r = 0;
            switch (in->op) {
            case IR_CONST: g_regs[in->dst & 255] = in->a.v; break;
            case IR_MOV: g_regs[in->dst & 255] = ev(in->a); break;
            case IR_NEG: case IR_NOT: g_regs[in->dst & 255] = ir_eval_unop(in->op, ev(in->a)); break;
            case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
            case IR_AND: case IR_OR: case IR_XOR: case IR_SHL: case IR_SHR:
            case IR_LT: case IR_GT: case IR_LE: case IR_GE: case IR_EQ: case IR_NE:
                if (ir_eval_binop(in->op, ev(in->a), ev(in->b), &r)) g_regs[in->dst & 255] = r;
                break;
            case IR_ALLOC: g_regs[in->dst & 255] = next_heap; next_heap += in->a.v; break;
            case IR_LOAD: g_regs[in->dst & 255] = mem[(ev(in->a) + ev(in->b)) & (HEAP_WORDS - 1)]; break;
            case IR_STORE: mem[(ev(in->a) + ev(in->b)) & (HEAP_WORDS - 1)] = ev(in->c); break;
            case IR_BR: next_b = in->target[0]; goto next_block;
            case IR_BRCOND: next_b = ev(in->a) ? in->target[0] : in->target[1]; goto next_block;
            case IR_RET: g_return_value = ev(in->a); return 1;
            case IR_CALL: {
                extern int ir_interp_print(int32_t v);
                if (!strcmp(in->callee, "print")) { ir_interp_print(ev(in->args[0])); if (in->dst >= 0) g_regs[in->dst & 255] = 0; break; }
                ir_func_t *callee = NULL;
                extern ir_module_t *g_module;
                callee = ir_module_find(g_module, in->callee);
                if (!callee) { fprintf(stderr, "interp: unknown function %s\n", in->callee); exit(1); }
                int32_t argv[16] = {0};
                for (int k = 0; k < in->nargs && k < 16; k++) argv[k] = ev(in->args[k]);
                int32_t saved[256]; memcpy(saved, g_regs, sizeof g_regs);
                if (++g_depth > MAX_CALL_DEPTH) { fprintf(stderr, "interp: call depth limit %d reached\n", MAX_CALL_DEPTH); exit(1); }
                int ok = exec_func(callee, argv, in->nargs);
                g_depth--;
                memcpy(g_regs, saved, sizeof g_regs);
                (void)ok;
                if (in->dst >= 0) g_regs[in->dst & 255] = g_return_value;
                break;
            }
            default: break;
            }
        }
    next_block:
        b = next_b;
        if (next_b < 0) break;
    }
    return 1;
}

int ir_interp_print(int32_t v) { printf("%d\n", v); return 0; }

ir_module_t *g_module;

int ir_run_module(ir_module_t *m, const char *entry) {
    g_module = m;
    g_depth = 0;
    for (int f = 0; f < m->nfuncs; f++) /* more registers would silently alias */
        if (m->funcs[f]->nvregs > 256) { fprintf(stderr, "interp: %s needs more than 256 registers\n", m->funcs[f]->name); return 1; }
    next_heap = 0;
    ir_func_t *fn = ir_module_find(m, entry);
    if (!fn) { fprintf(stderr, "no entry function '%s'\n", entry); return 1; }
    int32_t args[16] = {0};
    exec_func(fn, args, fn->nparams);
    return g_return_value;
}
