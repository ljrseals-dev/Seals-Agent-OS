/* frontend/frontend.c - registry of available frontends. */
#include <stdio.h>
#include <string.h>
#include "frontend/frontend.h"

extern int myc_parse(const char *src, const char *filename, ir_module_t *m, char *err, size_t errsz);
extern int ir_parse_module(const char *src, ir_module_t *m, char *err, size_t errsz);

static int ir_frontend_parse(const char *src, const char *filename, ir_module_t *m, char *err, size_t errsz) {
    (void)filename;
    return ir_parse_module(src, m, err, errsz);
}

static const frontend_t frontends[] = {
    {"myc", ".myc", myc_parse},
    {"ir",  ".ir",  ir_frontend_parse},
};

const frontend_t *frontend_find(const char *name) {
    for (size_t i = 0; i < sizeof frontends / sizeof *frontends; i++)
        if (!strcmp(frontends[i].name, name)) return &frontends[i];
    return NULL;
}

const frontend_t *frontend_for_file(const char *path) {
    size_t pl = strlen(path);
    for (size_t i = 0; i < sizeof frontends / sizeof *frontends; i++) {
        size_t el = strlen(frontends[i].ext);
        if (pl >= el && !strcmp(path + pl - el, frontends[i].ext)) return &frontends[i];
    }
    return NULL;
}

void frontend_list(FILE *out) {
    for (size_t i = 0; i < sizeof frontends / sizeof *frontends; i++)
        fprintf(out, "  %-6s (%s files)\n", frontends[i].name, frontends[i].ext);
}
