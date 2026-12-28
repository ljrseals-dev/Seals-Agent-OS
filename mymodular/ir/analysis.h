#ifndef IR_ANALYSIS_H
#define IR_ANALYSIS_H
#include "ir/module.h"

#define AN_CFG   1u
#define AN_LIVE  2u
#define AN_ALL   3u

typedef struct {
    int   ns;       /* number of successors of each block */
    int **succ;     /* successor lists */
    char *reach;    /* reachable from entry */
} ir_cfg_t;

typedef struct {
    int     words;
    bits_t *out;    /* size nblocks * words */
} ir_live_t;

const ir_cfg_t  *ir_get_cfg(ir_func_t *fn);
const ir_live_t *ir_get_live(ir_func_t *fn);
void ir_invalidate(ir_func_t *fn, unsigned mask);

#endif
