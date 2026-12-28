#include "ir/module.h"
#include <string.h>

int ir_verify_module(ir_module_t *m, char *err, size_t errsz) {
    for (int f = 0; f < m->nfuncs; f++) {
        ir_func_t *fn = m->funcs[f];
        for (int b = 0; b < fn->nblocks; b++) {
            for (int i = 0; i < fn->blocks[b]->n; i++) {
                ir_instr_t *in = &fn->blocks[b]->ins[i];
                if (in->op == IR_BR || in->op == IR_BRCOND) {
                    if (in->target[0] < 0 || in->target[0] >= fn->nblocks)
                        return set_err(err, errsz, "%s: block %d: bad branch target", fn->name, b);
                }
            }
        }
    }
    return 0;
}
