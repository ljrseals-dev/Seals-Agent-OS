#include "ir/module.h"
int ir_parse_module(const char *src, ir_module_t *m, char *err, size_t errsz) {
    (void)src; (void)m;
    return set_err(err, errsz, "IR text frontend not built");
}
