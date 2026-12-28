/* frontend/frontend.h - frontend registry. A frontend turns source text into
 * IR and knows nothing about any target. */
#ifndef FRONTEND_H
#define FRONTEND_H

#include "ir/module.h"

typedef struct frontend {
    const char *name;
    const char *ext;  /* file extension used for auto-detection, e.g. ".myc" */
    int (*parse)(const char *src, const char *filename, ir_module_t *m, char *err, size_t errsz);
} frontend_t;

const frontend_t *frontend_find(const char *name);
const frontend_t *frontend_for_file(const char *path);
void frontend_list(FILE *out);

#endif
