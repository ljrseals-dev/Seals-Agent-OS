#include "pass/pass.h"
#include <stdlib.h>
#include <string.h>
#include "ir/analysis.h"

#define MAX_PASSES 32

static struct { const char *name; pass_t *pass; } reg[MAX_PASSES];
static int nreg;

void pass_register(const char *name, pass_t *pass) {
    if (nreg == MAX_PASSES) fatal("too many registered passes");
    for (int i = 0; i < nreg; i++) if (!strcmp(reg[i].name, name)) { reg[i].pass = pass; return; }
    reg[nreg].name = name; reg[nreg++].pass = pass;
}

void pass_register_builtins(void) {
    if (nreg) return;
    pass_register("constfold", &constfold_pass);
    pass_register("dce", &dce_pass);
    pass_register("peephole", &peephole_pass);
    pass_register("layout", &layout_pass);
}

const pass_t *pass_find(const char *name) {
    for (int i = 0; i < nreg; i++) if (!strcmp(reg[i].name, name)) return reg[i].pass;
    return NULL;
}

void pass_list(FILE *out) {
    for (int i = 0; i < nreg; i++) fprintf(out, "  %-10s %s\n", reg[i].name, reg[i].pass->desc);
}

static const char *preset(const char *name) {
    if (!strcmp(name, "O0")) return "";
    if (!strcmp(name, "O1")) return "constfold,peephole,constfold,dce,peephole,dce,layout";
    return NULL;
}

int pass_parse_pipeline(const char *spec, char **names, int max, char *err, size_t errsz) {
    const char *p = preset(spec);
    if (p) spec = p;
    int n = 0;
    while (*spec) {
        const char *comma = strchr(spec, ',');
        size_t len = comma ? (size_t)(comma - spec) : strlen(spec);
        if (len) {
            if (n == max) return set_err(err, errsz, "pipeline too long");
            char *s = xmalloc(len + 1); memcpy(s, spec, len); s[len] = 0;
            if (preset(s)) { free(s); return set_err(err, errsz, "preset cannot be nested"); }
            names[n++] = s;
        }
        spec += len + (comma ? 1 : 0);
    }
    return n;
}

int pass_pipeline_run(ir_module_t *m, char **names, int count, const pass_opts_t *opts,
                      char *err, size_t errsz) {
    for (int i = 0; i < count; i++)
        if (!pass_find(names[i])) return set_err(err, errsz, "unknown pass '%s'", names[i]);

    for (int i = 0; i < count; i++) {
        const pass_t *p = pass_find(names[i]);
        int changed_fns = 0;
        for (int f = 0; f < m->nfuncs; f++) {
            ir_func_t *fn = m->funcs[f];
            if (p->run(fn)) {
                changed_fns++;
                ir_invalidate(fn, ~p->preserves & AN_ALL);
            }
        }
        if (opts && opts->stats)
            fprintf(stderr, "[pass] %-10s changed %d of %d function(s)\n", p->name, changed_fns, m->nfuncs);
        if (opts && opts->verify_each) {
            char verr[256] = "";
            if (ir_verify_module(m, verr, sizeof verr))
                return set_err(err, errsz, "IR invalid after pass '%s': %s", p->name, verr);
        }
        if (opts && opts->trace) {
            fprintf(opts->trace, "=== after %s ===\n", p->name);
            ir_print_module(opts->trace, m);
        }
    }
    return 0;
}
