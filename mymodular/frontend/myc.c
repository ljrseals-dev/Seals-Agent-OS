/* frontend/myc.c - reference frontend for "myc" */
#include <ctype.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "frontend/frontend.h"

enum {
    T_EOF, T_NUM, T_ID, T_INT, T_VOID, T_IF, T_ELSE, T_WHILE, T_FOR, T_RETURN, T_PRINT, T_BREAK, T_CONT,
    T_LP, T_RP, T_LB, T_RB, T_LC, T_RC, T_SEMI, T_COMMA,
    T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PCT, T_AMP, T_BAR, T_CARET, T_TILDE, T_BANG,
    T_LT, T_GT, T_LE, T_GE, T_EQEQ, T_NE, T_SHL, T_SHR, T_ANDAND, T_OROR,
    T_ASSIGN, T_PLUSEQ, T_MINUSEQ, T_STAREQ, T_SLASHEQ, T_PCTEQ, T_INC, T_DEC
};

typedef struct { char name[64]; int kind; int id; } sym_t;
enum { SY_VAR, SY_ARRAY, SY_PTR };

typedef struct {
    const char *s, *file;
    int line, tk;
    char text[64];
    int32_t num;
    ir_module_t *m;
    ir_func_t *fn;
    int cur;
    sym_t syms[1024];
    int nsyms;
    char *isvar;
    int isvar_cap;
    int brk[64], cont[64], nloop;
    int depth;              /* parser recursion depth */
    jmp_buf jb;
    char *err;
    size_t errsz;
} P;

static void error(P *p, const char *fmt, ...) __attribute__((noreturn, format(printf, 2, 3)));
static void error(P *p, const char *fmt, ...) {
    char msg[160]; va_list ap; va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap); va_end(ap);
    set_err(p->err, p->errsz, "%s:%d: error: %s", p->file, p->line, msg);
    longjmp(p->jb, 1);
}

static const struct { const char *kw; int tk; } kws[] = {
    {"int", T_INT}, {"void", T_VOID}, {"if", T_IF}, {"else", T_ELSE}, {"while", T_WHILE}, {"for", T_FOR},
    {"return", T_RETURN}, {"print", T_PRINT}, {"break", T_BREAK}, {"continue", T_CONT},
};

static void lex(P *p) {
    for (;;) {
        while (isspace((unsigned char)*p->s)) { if (*p->s == '\n') p->line++; p->s++; }
        if (p->s[0] == '/' && p->s[1] == '/') { while (*p->s && *p->s != '\n') p->s++; continue; }
        if (p->s[0] == '/' && p->s[1] == '*') {
            p->s += 2;
            while (*p->s && !(p->s[0] == '*' && p->s[1] == '/')) { if (*p->s == '\n') p->line++; p->s++; }
            if (!*p->s) error(p, "unterminated comment");
            p->s += 2; continue;
        }
        break;
    }
    const char *s = p->s;
    if (!*s) { p->tk = T_EOF; return; }
    if (isdigit((unsigned char)*s)) {
        char *end; p->num = (int32_t)strtol(s, &end, 0); p->s = end; p->tk = T_NUM; return;
    }
    if (isalpha((unsigned char)*s) || *s == '_') {
        int n = 0;
        while ((isalnum((unsigned char)*s) || *s == '_') && n < 63) p->text[n++] = *s++;
        p->text[n] = 0; p->s = s; p->tk = T_ID;
        for (size_t i = 0; i < sizeof kws / sizeof *kws; i++) if (!strcmp(p->text, kws[i].kw)) { p->tk = kws[i].tk; return; }
        return;
    }
    switch (*s) {
    case '(': p->tk = T_LP; p->s++; return;
    case ')': p->tk = T_RP; p->s++; return;
    case '[': p->tk = T_LB; p->s++; return;
    case ']': p->tk = T_RB; p->s++; return;
    case '{': p->tk = T_LC; p->s++; return;
    case '}': p->tk = T_RC; p->s++; return;
    case ';': p->tk = T_SEMI; p->s++; return;
    case ',': p->tk = T_COMMA; p->s++; return;
    case '~': p->tk = T_TILDE; p->s++; return;
    case '+': if (s[1]=='=') { p->tk=T_PLUSEQ; p->s+=2; } else if (s[1]=='+') { p->tk=T_INC; p->s+=2; } else { p->tk=T_PLUS; p->s++; } return;
    case '-': if (s[1]=='=') { p->tk=T_MINUSEQ; p->s+=2; } else if (s[1]=='-') { p->tk=T_DEC; p->s+=2; } else { p->tk=T_MINUS; p->s++; } return;
    case '*': if (s[1]=='=') { p->tk=T_STAREQ; p->s+=2; } else { p->tk=T_STAR; p->s++; } return;
    case '/': if (s[1]=='=') { p->tk=T_SLASHEQ; p->s+=2; } else { p->tk=T_SLASH; p->s++; } return;
    case '%': if (s[1]=='=') { p->tk=T_PCTEQ; p->s+=2; } else { p->tk=T_PCT; p->s++; } return;
    case '&': if (s[1]=='&') { p->tk=T_ANDAND; p->s+=2; } else { p->tk=T_AMP; p->s++; } return;
    case '|': if (s[1]=='|') { p->tk=T_OROR; p->s+=2; } else { p->tk=T_BAR; p->s++; } return;
    case '^': p->tk = T_CARET; p->s++; return;
    case '!': if (s[1]=='=') { p->tk=T_NE; p->s+=2; } else { p->tk=T_BANG; p->s++; } return;
    case '<': if (s[1]=='=') { p->tk=T_LE; p->s+=2; } else if (s[1]=='<') { p->tk=T_SHL; p->s+=2; } else { p->tk=T_LT; p->s++; } return;
    case '>': if (s[1]=='=') { p->tk=T_GE; p->s+=2; } else if (s[1]=='>') { p->tk=T_SHR; p->s+=2; } else { p->tk=T_GT; p->s++; } return;
    case '=': if (s[1]=='=') { p->tk=T_EQEQ; p->s+=2; } else { p->tk=T_ASSIGN; p->s++; } return;
    }
    error(p, "unexpected character '%c'", *s);
}

static void advance(P *p) { lex(p); }

static int accept(P *p, int t) { if (p->tk == t) { advance(p); return 1; } return 0; }
static void expect(P *p, int t, const char *what) { if (!accept(p, t)) error(p, "expected %s", what); }

static int new_vreg(P *p) {
    int v = ir_func_new_vreg(p->fn);
    if (v >= p->isvar_cap) {
        int nc = p->isvar_cap ? p->isvar_cap * 2 : 64;
        p->isvar = xrealloc(p->isvar, nc); memset(p->isvar + p->isvar_cap, 0, nc - p->isvar_cap);
        p->isvar_cap = nc;
    }
    return v;
}

static sym_t *find_sym(P *p, const char *name) {
    for (int i = p->nsyms - 1; i >= 0; i--) if (!strcmp(p->syms[i].name, name)) return &p->syms[i];
    return NULL;
}

static sym_t *add_sym(P *p, const char *name, int kind, int id) {
    if (p->nsyms == 1024) error(p, "too many symbols");
    sym_t *s = &p->syms[p->nsyms++];
    strncpy(s->name, name, 63); s->name[63] = 0;
    s->kind = kind; s->id = id;
    return s;
}

static void emit(P *p, ir_instr_t in) { ir_block_append(p->fn->blocks[p->cur], in); }
static int new_block(P *p) { return ir_func_new_block(p->fn); }

static ir_val_t parse_expr(P *p);
#define MAX_NEST 1000
static void enter(P *p) { if (++p->depth > MAX_NEST) error(p, "nesting too deep"); }

static ir_val_t primary_body(P *p);
static ir_val_t parse_primary(P *p) {
    enter(p); ir_val_t v = primary_body(p); p->depth--; return v;
}
static ir_val_t primary_body(P *p) {
    if (p->tk == T_NUM) { int32_t v = p->num; advance(p); return vimm(v); }
    if (p->tk == T_LP) { advance(p); ir_val_t v = parse_expr(p); expect(p, T_RP, ")"); return v; }
    if (p->tk == T_MINUS) { advance(p); ir_val_t v = parse_primary(p); int r = new_vreg(p); emit(p, (ir_instr_t){.op=IR_NEG,.a=v,.dst=r,.target={-1,-1}}); return vreg(r); }
    if (p->tk == T_BANG) { advance(p); ir_val_t v = parse_primary(p); int r = new_vreg(p); emit(p, (ir_instr_t){.op=IR_NOT,.a=v,.dst=r,.target={-1,-1}}); return vreg(r); }
    if (p->tk == T_TILDE) { advance(p); ir_val_t v = parse_primary(p); int r = new_vreg(p); emit(p, (ir_instr_t){.op=IR_NOT,.a=v,.dst=r,.target={-1,-1}}); return vreg(r); }
    if (p->tk == T_ID) {
        char name[64]; strcpy(name, p->text); advance(p);
        if (p->tk == T_LP) {
            advance(p);
            ir_val_t args[16]; int n = 0;
            if (p->tk != T_RP) { do { if (n == 16) error(p, "too many arguments (max 16)"); args[n++] = parse_expr(p); } while (accept(p, T_COMMA)); }
            expect(p, T_RP, ")");
            int r = new_vreg(p);
            ir_instr_t ci = ir_mk_call(name, args, n); ci.dst = r;
            emit(p, ci);
            return vreg(r);
        }
        if (p->tk == T_LB) {
            advance(p); ir_val_t idx = parse_expr(p); expect(p, T_RB, "]");
            sym_t *s = find_sym(p, name);
            if (!s) error(p, "unknown variable '%s'", name);
            int r = new_vreg(p);
            emit(p, (ir_instr_t){.op=IR_LOAD,.a=vreg(s->id),.b=idx,.dst=r,.target={-1,-1}});
            return vreg(r);
        }
        sym_t *s = find_sym(p, name);
        if (!s) error(p, "unknown variable '%s'", name);
        return vreg(s->id);
    }
    error(p, "unexpected token in expression");
}

static ir_val_t binop(P *p, ir_opcode_t op, ir_val_t a, ir_val_t b) {
    int r = new_vreg(p);
    emit(p, (ir_instr_t){.op=op,.a=a,.b=b,.dst=r,.target={-1,-1}});
    return vreg(r);
}

static ir_val_t parse_mul(P *p) {
    ir_val_t v = parse_primary(p);
    while (p->tk == T_STAR || p->tk == T_SLASH || p->tk == T_PCT) {
        int t = p->tk; advance(p);
        ir_val_t r = parse_primary(p);
        v = binop(p, t == T_STAR ? IR_MUL : t == T_SLASH ? IR_DIV : IR_MOD, v, r);
    }
    return v;
}
static ir_val_t parse_add(P *p) {
    ir_val_t v = parse_mul(p);
    while (p->tk == T_PLUS || p->tk == T_MINUS) {
        int t = p->tk; advance(p);
        ir_val_t r = parse_mul(p);
        v = binop(p, t == T_PLUS ? IR_ADD : IR_SUB, v, r);
    }
    return v;
}
static ir_val_t parse_shift(P *p) {
    ir_val_t v = parse_add(p);
    while (p->tk == T_SHL || p->tk == T_SHR) {
        int t = p->tk; advance(p);
        v = binop(p, t == T_SHL ? IR_SHL : IR_SHR, v, parse_add(p));
    }
    return v;
}
static ir_val_t parse_rel(P *p) {
    ir_val_t v = parse_shift(p);
    while (p->tk == T_LT || p->tk == T_GT || p->tk == T_LE || p->tk == T_GE) {
        int t = p->tk; advance(p);
        ir_opcode_t op = t == T_LT ? IR_LT : t == T_GT ? IR_GT : t == T_LE ? IR_LE : IR_GE;
        v = binop(p, op, v, parse_shift(p));
    }
    return v;
}
static ir_val_t parse_eq(P *p) {
    ir_val_t v = parse_rel(p);
    while (p->tk == T_EQEQ || p->tk == T_NE) {
        int t = p->tk; advance(p);
        v = binop(p, t == T_EQEQ ? IR_EQ : IR_NE, v, parse_rel(p));
    }
    return v;
}
static ir_val_t parse_binand(P *p) {
    ir_val_t v = parse_eq(p);
    while (p->tk == T_AMP) { advance(p); v = binop(p, IR_AND, v, parse_eq(p)); }
    return v;
}
static ir_val_t parse_xor(P *p) {
    ir_val_t v = parse_binand(p);
    while (p->tk == T_CARET) { advance(p); v = binop(p, IR_XOR, v, parse_binand(p)); }
    return v;
}
static ir_val_t parse_binor(P *p) {
    ir_val_t v = parse_xor(p);
    while (p->tk == T_BAR) { advance(p); v = binop(p, IR_OR, v, parse_xor(p)); }
    return v;
}
static ir_val_t parse_land(P *p) {
    ir_val_t v = parse_binor(p);
    while (p->tk == T_ANDAND) {
        advance(p);
        int t = new_block(p), f = new_block(p), j = new_block(p), end = new_block(p);
        (void)t; (void)f;
        emit(p, ir_mk_brcond(v, t, f));
        p->cur = t; ir_val_t r = parse_binor(p); emit(p, ir_mk_brcond(r, j, f));
        p->cur = f; int rv = new_vreg(p); emit(p, ir_mk_const(0)); (void)rv;
        p->cur = j; int res = new_vreg(p); ir_instr_t c1 = ir_mk_const(1); c1.dst = res; emit(p, c1);
        emit(p, ir_mk_br(end));
        p->cur = end;
        v = vreg(res);
        (void)j;
    }
    return v;
}
static ir_val_t parse_lor(P *p) {
    ir_val_t v = parse_land(p);
    while (p->tk == T_OROR) { advance(p); v = binop(p, IR_OR, v, parse_land(p)); }
    return v;
}

static void parse_assign(P *p, int lhs_vreg, int lhs_is_array, int lhs_array_vreg);

static ir_val_t expr_body(P *p);
static ir_val_t parse_expr(P *p) {
    enter(p); ir_val_t v = expr_body(p); p->depth--; return v;
}
static ir_val_t expr_body(P *p) {
    /* lookahead for assignment: ID [ '=' expr ] */
    if (p->tk == T_ID) {
        /* we need to see if next is '=' or compound op or '[' */
        char name[64]; strcpy(name, p->text);
        /* Save lexer state */
        const char *save_s = p->s; int save_line = p->line, save_tk = p->tk;
        char save_text[64]; strcpy(save_text, p->text);

        advance(p); /* consume ID */
        if (p->tk == T_LB) {
            /* array subscript on left: parse index */
            advance(p);
            ir_val_t idx = parse_expr(p);
            expect(p, T_RB, "]");
            sym_t *s = find_sym(p, name);
            if (!s) error(p, "unknown variable '%s'", name);
            if (p->tk == T_ASSIGN || p->tk == T_PLUSEQ || p->tk == T_MINUSEQ || p->tk == T_STAREQ || p->tk == T_SLASHEQ || p->tk == T_PCTEQ) {
                int op = p->tk; advance(p);
                ir_val_t rhs = parse_expr(p);
                if (op != T_ASSIGN) {
                    int cur = new_vreg(p);
                    emit(p, (ir_instr_t){.op=IR_LOAD,.a=vreg(s->id),.b=idx,.dst=cur,.target={-1,-1}});
                    ir_opcode_t bop = op == T_PLUSEQ ? IR_ADD : op == T_MINUSEQ ? IR_SUB : op == T_STAREQ ? IR_MUL : op == T_SLASHEQ ? IR_DIV : IR_MOD;
                    int r2 = new_vreg(p);
                    emit(p, (ir_instr_t){.op=bop,.a=vreg(cur),.b=rhs,.dst=r2,.target={-1,-1}});
                    rhs = vreg(r2);
                }
                emit(p, ir_mk_store(vreg(s->id), idx, rhs));
                return rhs;
            }
            int r = new_vreg(p);
            emit(p, (ir_instr_t){.op=IR_LOAD,.a=vreg(s->id),.b=idx,.dst=r,.target={-1,-1}});
            return vreg(r);
        }
        if (p->tk == T_ASSIGN || p->tk == T_PLUSEQ || p->tk == T_MINUSEQ || p->tk == T_STAREQ || p->tk == T_SLASHEQ || p->tk == T_PCTEQ) {
            int op = p->tk; advance(p);
            ir_val_t rhs = parse_expr(p);
            sym_t *s = find_sym(p, name);
            if (!s) error(p, "unknown variable '%s'", name);
            if (op != T_ASSIGN) {
                ir_opcode_t bop = op == T_PLUSEQ ? IR_ADD : op == T_MINUSEQ ? IR_SUB : op == T_STAREQ ? IR_MUL : op == T_SLASHEQ ? IR_DIV : IR_MOD;
                int r2 = new_vreg(p);
                emit(p, (ir_instr_t){.op=bop,.a=vreg(s->id),.b=rhs,.dst=r2,.target={-1,-1}});
                rhs = vreg(r2);
            }
            int mv = s->id; ir_instr_t m = ir_mk_mov(rhs); m.dst = mv; emit(p, m);
            return vreg(s->id);
        }
        if (p->tk == T_INC || p->tk == T_DEC) {
            int t = p->tk; advance(p);
            sym_t *s = find_sym(p, name);
            if (!s) error(p, "unknown variable '%s'", name);
            int r = new_vreg(p);
            emit(p, (ir_instr_t){.op=(t==T_INC?IR_ADD:IR_SUB),.a=vreg(s->id),.b=vimm(1),.dst=r,.target={-1,-1}});
            int mv = s->id; ir_instr_t m = ir_mk_mov(vreg(r)); m.dst = mv; emit(p, m);
            return vreg(r);
        }
        /* Not an assignment: rewind */
        p->s = save_s; p->line = save_line; p->tk = save_tk; strcpy(p->text, save_text);
    }
    return parse_lor(p);
}

static void parse_stmt(P *p);

static void parse_decl(P *p) {
    advance(p); /* consume 'int' */
    do {
        char name[64]; strcpy(name, p->text);
        expect(p, T_ID, "identifier");
        if (p->tk == T_LB) {
            advance(p);
            int32_t n = 1;
            if (p->tk == T_NUM) { n = p->num; advance(p); }
            expect(p, T_RB, "]");
            int base = new_vreg(p);
            ir_instr_t a = ir_mk_alloc(n); a.dst = base; emit(p, a);
            add_sym(p, name, SY_ARRAY, base);
        } else {
            int v = new_vreg(p);
            add_sym(p, name, SY_VAR, v);
            if (accept(p, T_ASSIGN)) {
                ir_val_t rhs = parse_expr(p);
                int mv = v; ir_instr_t m = ir_mk_mov(rhs); m.dst = mv; emit(p, m);
            }
        }
    } while (accept(p, T_COMMA));
    expect(p, T_SEMI, ";");
}

static void stmt_body(P *p);
static void parse_stmt(P *p) {
    enter(p); stmt_body(p); p->depth--;
}
static void stmt_body(P *p) {
    if (p->tk == T_INT) { parse_decl(p); return; }
    if (p->tk == T_LC) {
        advance(p);
        int nsaved = p->nsyms;
        while (!accept(p, T_RC)) parse_stmt(p);
        p->nsyms = nsaved;
        return;
    }
    if (p->tk == T_IF) {
        advance(p); expect(p, T_LP, "(");
        ir_val_t c = parse_expr(p); expect(p, T_RP, ")");
        int then_b = new_block(p), else_b = new_block(p), end_b = new_block(p);
        emit(p, ir_mk_brcond(c, then_b, else_b));
        p->cur = then_b; parse_stmt(p); emit(p, ir_mk_br(end_b));
        p->cur = else_b;
        if (accept(p, T_ELSE)) parse_stmt(p);
        emit(p, ir_mk_br(end_b));
        p->cur = end_b;
        return;
    }
    if (p->tk == T_WHILE) {
        advance(p); expect(p, T_LP, "(");
        int cond_b = new_block(p), body_b = new_block(p), end_b = new_block(p);
        emit(p, ir_mk_br(cond_b));
        p->cur = cond_b;
        ir_val_t c = parse_expr(p); expect(p, T_RP, ")");
        emit(p, ir_mk_brcond(c, body_b, end_b));
        p->brk[p->nloop] = end_b; p->cont[p->nloop] = cond_b; p->nloop++;
        p->cur = body_b; parse_stmt(p);
        emit(p, ir_mk_br(cond_b));
        p->nloop--;
        p->cur = end_b;
        return;
    }
    if (p->tk == T_FOR) {
        advance(p); expect(p, T_LP, "(");
        if (p->tk != T_SEMI) { parse_expr(p); } expect(p, T_SEMI, ";");
        int cond_b = new_block(p), body_b = new_block(p), step_b = new_block(p), end_b = new_block(p);
        emit(p, ir_mk_br(cond_b));
        p->cur = cond_b;
        ir_val_t c = (p->tk != T_SEMI) ? parse_expr(p) : vimm(1);
        expect(p, T_SEMI, ";");
        emit(p, ir_mk_brcond(c, body_b, end_b));
        p->brk[p->nloop] = end_b; p->cont[p->nloop] = step_b; p->nloop++;
        p->cur = body_b; parse_stmt(p);
        emit(p, ir_mk_br(step_b));
        p->cur = step_b; (void)parse_expr(p); expect(p, T_RP, ")");
        emit(p, ir_mk_br(cond_b));
        p->nloop--;
        p->cur = end_b;
        return;
    }
    if (p->tk == T_RETURN) {
        advance(p);
        if (p->tk != T_SEMI) { ir_val_t v = parse_expr(p); emit(p, ir_mk_ret(v)); }
        else emit(p, ir_mk_ret(vnone()));
        expect(p, T_SEMI, ";");
        return;
    }
    if (p->tk == T_PRINT) {
        advance(p); expect(p, T_LP, "(");
        ir_val_t v = parse_expr(p); expect(p, T_RP, ")"); expect(p, T_SEMI, ";");
        ir_instr_t ci = ir_mk_call("print", &v, 1); ci.dst = -1; emit(p, ci);
        return;
    }
    if (p->tk == T_BREAK) { advance(p); expect(p, T_SEMI, ";"); if (!p->nloop) error(p, "break outside loop"); emit(p, ir_mk_br(p->brk[p->nloop-1])); return; }
    if (p->tk == T_CONT) { advance(p); expect(p, T_SEMI, ";"); if (!p->nloop) error(p, "continue outside loop"); emit(p, ir_mk_br(p->cont[p->nloop-1])); return; }
    if (p->tk == T_SEMI) { advance(p); return; }
    /* expression statement */
    (void)parse_expr(p);
    expect(p, T_SEMI, ";");
}

int myc_parse(const char *src, const char *filename, ir_module_t *m, char *err, size_t errsz) {
    P p = {0};
    p.s = src; p.file = filename; p.line = 1; p.m = m; p.err = err; p.errsz = errsz;

    if (setjmp(p.jb)) { free(p.isvar); return -1; }

    advance(&p);
    while (p.tk != T_EOF) {
        int is_void = 0;
        if (p.tk == T_INT) advance(&p);
        else if (p.tk == T_VOID) { advance(&p); is_void = 1; }
        else error(&p, "expected function return type");

        char fname[64]; strcpy(fname, p.text);
        expect(&p, T_ID, "function name");
        expect(&p, T_LP, "(");

        char pnames[16][64]; int parr[16]; int np = 0;
        if (p.tk != T_RP) {
            do {
                if (p.tk == T_VOID) { advance(&p); break; }
                if (p.tk != T_INT) error(&p, "expected 'int' parameter");
                advance(&p);
                strcpy(pnames[np], p.text);
                expect(&p, T_ID, "parameter name");
                parr[np] = 0;
                if (p.tk == T_LB) { advance(&p); expect(&p, T_RB, "]"); parr[np] = 1; }
                np++;
            } while (accept(&p, T_COMMA));
        }
        expect(&p, T_RP, ")");

        p.fn = ir_func_new(m, fname, np);
        p.nsyms = 0; p.nloop = 0;
        int entry = new_block(&p); p.cur = entry;

        for (int i = 0; i < np; i++) {
            int v = new_vreg(&p);
            ir_instr_t mv = ir_mk_mov(vreg(i)); mv.dst = v; emit(&p, mv);
            p.syms[p.nsyms].id = v;
            strcpy(p.syms[p.nsyms].name, pnames[i]);
            p.syms[p.nsyms].kind = parr[i] ? SY_PTR : SY_VAR;
            p.nsyms++;
        }

        expect(&p, T_LC, "{");
        while (!accept(&p, T_RC)) parse_stmt(&p);
        if (is_void || p.fn->blocks[p.cur]->n == 0 ||
            (p.fn->blocks[p.cur]->ins[p.fn->blocks[p.cur]->n-1].op != IR_RET))
            emit(&p, ir_mk_ret(is_void ? vnone() : vimm(0)));
    }

    free(p.isvar);
    return 0;
}
