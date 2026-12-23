#ifndef JBO_SCRIPT_H
#define JBO_SCRIPT_H

#include "jbo_value.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Formal v0.9.0 Embedded Scripting Library (libjbo_script.a).
 * Replaces include/interp.h outright (breaking rename for v0.9.0).
 *
 * Uses a compact internal JBO bytecode VM as a per-VM mutable function pool.
 * Linked into JBO binaries ONLY when explicitly imported by JBO code.
 * Pure strict C11 with zero mandatory OS dependencies.
 */

#define JBO_SCRIPT_VERSION_MAJOR 0
#define JBO_SCRIPT_VERSION_MINOR 9
#define JBO_SCRIPT_VERSION_PATCH 0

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

typedef struct JboScriptVm JboScriptVm;

typedef JboValue (*JboScriptHostFn)(size_t nargs, const JboValue *args, void *ctx);

typedef struct JboScriptAlloc {
    void *(*alloc)(size_t size, void *ud);
    void (*free)(void *ptr, void *ud);
    void *ud;
} JboScriptAlloc;

typedef struct JboScriptLimits {
    uint64_t max_fuel;         /* max bytecode instructions per call (0 = default 100000) */
    uint32_t max_call_depth;   /* max VM call stack depth (0 = default 64) */
    size_t   max_memory_bytes; /* soft VM memory cap in bytes (0 = default 4 MiB) */
} JboScriptLimits;

/* Capability resolution & inspection */
uint32_t jbo_script_resolve_caps(uint32_t requested);
int jbo_script_has_cap(const JboScriptVm *vm, uint32_t cap);
const char *jbo_script_isolation_mode(void);

/* VM Lifecycle */
JboScriptVm *jbo_script_create(uint32_t requested_caps,
                               const JboScriptLimits *limits,
                               const JboScriptAlloc *alloc);
void jbo_script_destroy(JboScriptVm *vm);
void jbo_script_reset(JboScriptVm *vm); /* clears vars & function pool; preserves host bindings */
const char *jbo_script_last_error(const JboScriptVm *vm);
void jbo_script_set_limits(JboScriptVm *vm, const JboScriptLimits *limits);
size_t jbo_script_memory_used(const JboScriptVm *vm);

/* Host function registration (requires JBO_CAP_FFI) */
int jbo_script_register_host(JboScriptVm *vm, const char *name,
                             JboScriptHostFn fn, void *ctx);

/* Function pool compilation, atomic hot-reload, and introspection */
const char *jbo_script_define_func(JboScriptVm *vm, const char *name,
                                   size_t nargs, const char *const *param_names,
                                   const char *body_src);
int jbo_script_has_func(const JboScriptVm *vm, const char *name);
size_t jbo_script_list_funcs(const JboScriptVm *vm, const char **out_names, size_t max_names);
int jbo_script_unload_func(JboScriptVm *vm, const char *name);

/* Invocation & direct evaluation */
const char *jbo_script_call(JboScriptVm *vm, const char *name,
                            size_t nargs, const JboValue *args,
                            JboValue *out_val);
const char *jbo_script_eval(JboScriptVm *vm, const char *src, JboValue *out_val);
const char *jbo_script_eval_isolated(JboScriptVm *vm, const char *src,
                                     JboValue *out_val, int *out_used_fork);

/* Global variable helpers */
int jbo_script_set_global(JboScriptVm *vm, const char *name, JboValue val);
int jbo_script_get_global(const JboScriptVm *vm, const char *name, JboValue *out_val);

#endif /* JBO_SCRIPT_H */
