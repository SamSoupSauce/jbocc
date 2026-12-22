#ifndef LOJBAN_INTERP_H
#define LOJBAN_INTERP_H

#include <stddef.h>
#include <stdint.h>

/*
 * Optional, persistent, isolated dynamic JBO interpreter (RFC-010).
 * Excluded from default binaries unless built with -DJBOCC_ENABLE_INTERP=ON.
 */

enum {
    JBO_CAP_LEXER   = 1u << 0,
    JBO_CAP_EXEC    = 1u << 1,
    JBO_CAP_ARITH   = 1u << 2,
    JBO_CAP_COLL    = 1u << 3,
    JBO_CAP_FUNCS   = 1u << 4,
    JBO_CAP_STRUCTS = 1u << 5,
    JBO_CAP_MEM     = 1u << 6,
    JBO_CAP_CONC    = 1u << 7,
    JBO_CAP_FFI     = 1u << 8,
    JBO_CAP_GPIO    = 1u << 9,
    JBO_CAP_FS      = 1u << 10,
    JBO_CAP_NET     = 1u << 11,
    JBO_CAP_SELF    = 1u << 12,
    JBO_CAP_ALL     = (1u << 13) - 1u
};

typedef double (*JboInterpHostFn)(double arg, void *ctx);

typedef struct JboInterp JboInterp;

uint32_t jbo_interp_resolve_caps(uint32_t requested);
JboInterp *jbo_interp_create(uint32_t requested_caps);
int jbo_interp_has_cap(const JboInterp *vm, uint32_t cap);
int jbo_interp_register_host(JboInterp *vm, const char *name, JboInterpHostFn fn, void *ctx);
const char *jbo_interp_eval(JboInterp *vm, const char *src, double *out_val);
const char *jbo_interp_eval_isolated(JboInterp *vm, const char *src, double *out_val, int *out_used_fork);
const char *jbo_interp_call(JboInterp *vm, const char *name, double arg, double *out_val);
void jbo_interp_reset(JboInterp *vm);
void jbo_interp_destroy(JboInterp *vm);
const char *jbo_interp_isolation_mode(void);

#endif
