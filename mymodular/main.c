#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frontend/frontend.h"
#include "pass/pass.h"
#include "ir/module.h"

extern int myc_parse(const char *src, const char *filename, ir_module_t *m, char *err, size_t errsz);

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = xmalloc(n + 1);
    if (fread(buf, 1, n, f) != (size_t)n) { fclose(f); free(buf); return NULL; }
    buf[n] = 0; fclose(f); return buf;
}

static void usage(void) {
    fprintf(stderr,
        "usage: mymodular [options] <file>\n"
        "  --list-passes\n"
        "  --list-frontends\n"
        "  -O0 | -O1\n"
        "  --passes=a,b,c\n"
        "  --emit-ir\n"
        "  --run (default)\n"
        "  --stats  --verify-each  --trace-ir\n");
}

int main(int argc, char **argv) {
    pass_register_builtins();

    const char *file = NULL;
    const char *pipeline = "O1";
    int emit_ir = 0, run = 1, stats = 0, verify_each = 0, trace_ir = 0;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--list-passes")) { pass_list(stdout); return 0; }
        if (!strcmp(argv[i], "--list-frontends")) { frontend_list(stdout); return 0; }
        if (!strcmp(argv[i], "-O0")) { pipeline = "O0"; continue; }
        if (!strcmp(argv[i], "-O1")) { pipeline = "O1"; continue; }
        if (!strncmp(argv[i], "--passes=", 9)) { pipeline = argv[i] + 9; continue; }
        if (!strcmp(argv[i], "--emit-ir")) { emit_ir = 1; continue; }
        if (!strcmp(argv[i], "--run")) { run = 1; continue; }
        if (!strcmp(argv[i], "--stats")) { stats = 1; continue; }
        if (!strcmp(argv[i], "--verify-each")) { verify_each = 1; continue; }
        if (!strcmp(argv[i], "--trace-ir")) { trace_ir = 1; continue; }
        if (argv[i][0] == '-') { fprintf(stderr, "unknown option: %s\n", argv[i]); return 1; }
        file = argv[i];
    }
    if (!file) { usage(); return 1; }

    char *src = slurp(file);
    if (!src) { fprintf(stderr, "cannot read %s\n", file); return 1; }

    const frontend_t *fe = frontend_for_file(file);
    if (!fe) { fprintf(stderr, "no frontend for %s\n", file); return 1; }

    ir_module_t *m = ir_module_new();
    char err[512] = "";
    if (fe->parse(src, file, m, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }
    free(src);

    char *names[32]; int n = pass_parse_pipeline(pipeline, names, 32, err, sizeof err);
    if (n < 0) { fprintf(stderr, "pipeline: %s\n", err); return 1; }

    pass_opts_t opts = { verify_each, trace_ir ? stderr : NULL, stats };
    if (pass_pipeline_run(m, names, n, &opts, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }
    for (int i = 0; i < n; i++) free(names[i]);

    if (emit_ir) { ir_print_module(stdout, m); ir_module_free(m); return 0; }
    if (run) { int r = ir_run_module(m, "main"); ir_module_free(m); return r & 0xff; }
    ir_module_free(m);
    return 0;
}
