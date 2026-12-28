/* pass/pass.h - composable pass interface (the "UNIX filter" model: a pass
 * reads IR, transforms it, and leaves valid IR behind). */
#ifndef PASS_H
#define PASS_H

#include <stdio.h>
#include "ir/module.h"

typedef struct pass {
    const char *name;
    const char *desc;
    unsigned preserves;               /* AN_* analyses still valid after a change */
    int (*run)(ir_func_t *fn);        /* returns non-zero if the IR was modified  */
} pass_t;

typedef struct {
    int verify_each;                  /* run the IR verifier after every pass     */
    FILE *trace;                      /* if set, dump IR after every pass         */
    int stats;                        /* print per-pass change counts to stderr   */
} pass_opts_t;

/* Registration by name. */
void pass_register(const char *name, pass_t *pass);
void pass_register_builtins(void);
const pass_t *pass_find(const char *name);
void pass_list(FILE *out);

/* Pipeline text: "a,b,c" or a preset ("O0", "O1"). Returns the number of
 * names written to `names` (heap strings the caller frees), or -1 on error. */
int pass_parse_pipeline(const char *spec, char **names, int max, char *err, size_t errsz);

/* Run passes in order, invalidating analyses a pass does not preserve. */
int pass_pipeline_run(ir_module_t *m, char **names, int count, const pass_opts_t *opts,
                      char *err, size_t errsz);

extern pass_t constfold_pass, dce_pass, peephole_pass, layout_pass;

#endif
