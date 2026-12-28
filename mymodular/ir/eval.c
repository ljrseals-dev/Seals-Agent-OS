#include "ir/module.h"

int ir_eval_binop(ir_opcode_t op, int32_t a, int32_t b, int32_t *r) {
    switch (op) {
    case IR_ADD: *r = (int32_t)((uint32_t)a + (uint32_t)b); return 1;
    case IR_SUB: *r = (int32_t)((uint32_t)a - (uint32_t)b); return 1;
    case IR_MUL: *r = (int32_t)((uint32_t)a * (uint32_t)b); return 1;
    case IR_DIV: if (!b) return 0; *r = (b == -1) ? (int32_t)(-(uint32_t)a) : a / b; return 1;
    case IR_MOD: if (!b) return 0; *r = (b == -1) ? 0 : a % b; return 1;
    case IR_AND: *r = a & b; return 1;
    case IR_OR:  *r = a | b; return 1;
    case IR_XOR: *r = a ^ b; return 1;
    case IR_SHL: *r = (int32_t)((uint32_t)a << (b & 31)); return 1;
    case IR_SHR: *r = a >> (b & 31); return 1;
    case IR_LT:  *r = a <  b; return 1;
    case IR_GT:  *r = a >  b; return 1;
    case IR_LE:  *r = a <= b; return 1;
    case IR_GE:  *r = a >= b; return 1;
    case IR_EQ:  *r = a == b; return 1;
    case IR_NE:  *r = a != b; return 1;
    default: return 0;
    }
}

int32_t ir_eval_unop(ir_opcode_t op, int32_t a) {
    switch (op) {
    case IR_MOV: return a;
    case IR_NEG: return (int32_t)(-(uint32_t)a);
    case IR_NOT: return ~a;
    default: return a;
    }
}
