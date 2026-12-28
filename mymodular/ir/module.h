/* ir/module.h - core IR types and manipulation API */
#ifndef IR_MODULE_H
#define IR_MODULE_H

#include <stdint.h>
#include "ir/util.h"

typedef enum {
    VAL_NONE, VAL_REG, VAL_IMM
} val_kind_t;

typedef struct { val_kind_t kind; int32_t v; } ir_val_t;

static inline ir_val_t vnone(void) { ir_val_t v = {VAL_NONE, 0}; return v; }
static inline ir_val_t vimm(int32_t k) { ir_val_t v = {VAL_IMM, k}; return v; }
static inline ir_val_t vreg(int r) { ir_val_t v = {VAL_REG, r}; return v; }

typedef enum {
    IR_CONST, IR_MOV, IR_NEG, IR_NOT,
    IR_ADD, IR_SUB, IR_MUL, IR_DIV, IR_MOD,
    IR_AND, IR_OR, IR_XOR, IR_SHL, IR_SHR,
    IR_LT, IR_GT, IR_LE, IR_GE, IR_EQ, IR_NE,
    IR_BR, IR_BRCOND, IR_RET,
    IR_CALL, IR_LOAD, IR_STORE, IR_ALLOC
} ir_opcode_t;

#define OPF_BINARY  1u
#define OPF_UNARY   2u
#define OPF_COMM    4u
#define OPF_CMP     8u
#define OPF_SIDE    16u

typedef struct ir_instr {
    ir_opcode_t op;
    ir_val_t    a, b, c;
    int         dst;        /* -1 if none */
    int         target[2];  /* block indices for BR/BRCOND, -1 otherwise */
    char       *callee;     /* IR_CALL only */
    ir_val_t   *args;       /* IR_CALL only */
    int         nargs;
} ir_instr_t;

typedef struct ir_block {
    ir_instr_t *ins;
    int n, cap;
} ir_block_t;

typedef struct ir_func {
    char         *name;
    int           nparams;
    ir_block_t  **blocks;
    int           nblocks, bcap;
    int           nvregs, vcap;
} ir_func_t;

typedef struct ir_module {
    ir_func_t **funcs;
    int nfuncs, fcap;
} ir_module_t;

/* instruction constructors */
ir_instr_t ir_mk_const(int32_t k);
ir_instr_t ir_mk_binop(ir_opcode_t op, ir_val_t a, ir_val_t b);
ir_instr_t ir_mk_unop(ir_opcode_t op, ir_val_t a);
ir_instr_t ir_mk_mov(ir_val_t a);
ir_instr_t ir_mk_br(int target);
ir_instr_t ir_mk_brcond(ir_val_t cond, int t, int f);
ir_instr_t ir_mk_ret(ir_val_t v);
ir_instr_t ir_mk_call(const char *callee, ir_val_t *args, int nargs);
ir_instr_t ir_mk_load(ir_val_t base, ir_val_t off);
ir_instr_t ir_mk_store(ir_val_t base, ir_val_t off, ir_val_t val);
ir_instr_t ir_mk_alloc(int32_t n);

/* property queries */
unsigned ir_op_flags(ir_opcode_t op);
int      ir_instr_def(ir_instr_t *in);
int      ir_instr_nuses(ir_instr_t *in);
ir_val_t *ir_instr_use(ir_instr_t *in, int i);

/* module / function / block manipulation */
ir_module_t *ir_module_new(void);
void         ir_module_free(ir_module_t *m);
ir_func_t   *ir_func_new(ir_module_t *m, const char *name, int nparams);
int          ir_func_new_block(ir_func_t *fn);
int          ir_func_new_vreg(ir_func_t *fn);
void         ir_block_append(ir_block_t *b, ir_instr_t in);
void         ir_func_reorder(ir_func_t *fn, const int *order);
void         ir_func_remove_blocks(ir_func_t *fn, const char *kill);
ir_func_t   *ir_module_find(ir_module_t *m, const char *name);

/* printing / verification / running */
void ir_print_module(FILE *out, ir_module_t *m);
int  ir_verify_module(ir_module_t *m, char *err, size_t errsz);
int  ir_parse_module(const char *src, ir_module_t *m, char *err, size_t errsz);

/* interpreter (used as reference "backend") */
int ir_run_module(ir_module_t *m, const char *entry);

/* constant evaluation helpers (shared by constfold and interpreter) */
int     ir_eval_binop(ir_opcode_t op, int32_t a, int32_t b, int32_t *r);
int32_t ir_eval_unop(ir_opcode_t op, int32_t a);

#endif
