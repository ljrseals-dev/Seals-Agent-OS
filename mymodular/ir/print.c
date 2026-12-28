#include "ir/module.h"
#include <string.h>

static const char *opname(ir_opcode_t op) {
    switch (op) {
    case IR_CONST: return "const"; case IR_MOV: return "mov"; case IR_NEG: return "neg"; case IR_NOT: return "not";
    case IR_ADD: return "add"; case IR_SUB: return "sub"; case IR_MUL: return "mul"; case IR_DIV: return "div"; case IR_MOD: return "mod";
    case IR_AND: return "and"; case IR_OR: return "or"; case IR_XOR: return "xor"; case IR_SHL: return "shl"; case IR_SHR: return "shr";
    case IR_LT: return "lt"; case IR_GT: return "gt"; case IR_LE: return "le"; case IR_GE: return "ge"; case IR_EQ: return "eq"; case IR_NE: return "ne";
    case IR_BR: return "br"; case IR_BRCOND: return "brcond"; case IR_RET: return "ret";
    case IR_CALL: return "call"; case IR_LOAD: return "load"; case IR_STORE: return "store"; case IR_ALLOC: return "alloc";
    }
    return "?";
}

static void pval(FILE *out, ir_val_t v) {
    if (v.kind == VAL_REG) fprintf(out, "%%%d", v.v);
    else if (v.kind == VAL_IMM) fprintf(out, "%d", v.v);
    else fputs("_", out);
}

void ir_print_module(FILE *out, ir_module_t *m) {
    for (int f = 0; f < m->nfuncs; f++) {
        ir_func_t *fn = m->funcs[f];
        fprintf(out, "func %s(%d params) {\n", fn->name, fn->nparams);
        for (int b = 0; b < fn->nblocks; b++) {
            fprintf(out, "  B%d:\n", b);
            for (int i = 0; i < fn->blocks[b]->n; i++) {
                ir_instr_t *in = &fn->blocks[b]->ins[i];
                fputs("    ", out);
                if (in->dst >= 0) fprintf(out, "%%%d = ", in->dst);
                fputs(opname(in->op), out);
                if (in->op == IR_CALL) { fprintf(out, " @%s(", in->callee); for (int k = 0; k < in->nargs; k++) { if (k) fputs(", ", out); pval(out, in->args[k]); } fputc(')', out); }
                else if (in->op == IR_BR) fprintf(out, " B%d", in->target[0]);
                else if (in->op == IR_BRCOND) { fputc(' ', out); pval(out, in->a); fprintf(out, " -> B%d, B%d", in->target[0], in->target[1]); }
                else if (in->op == IR_STORE) { fputc(' ', out); pval(out, in->a); fputc('[', out); pval(out, in->b); fputs("] = ", out); pval(out, in->c); }
                else if (ir_instr_nuses(in)) {
                    for (int k = 0; k < ir_instr_nuses(in); k++) { fputc(k ? ',' : ' ', out); ir_val_t *v = ir_instr_use(in, k); if (v) pval(out, *v); }
                }
                fputc('\n', out);
            }
        }
        fputs("}\n", out);
    }
}
