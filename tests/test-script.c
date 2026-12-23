#include "jbo_script.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

static JboValue host_add3(size_t nargs, const JboValue *args, void *ctx) {
    (void)ctx;
    CHECK(nargs == 3);
    return jbo_val_f64(jbo_val_to_double(args[0]) +
                       jbo_val_to_double(args[1]) +
                       jbo_val_to_double(args[2]));
}

static size_t custom_allocs = 0;
static void *my_alloc(size_t sz, void *ud) { (void)ud; ++custom_allocs; return calloc(1, sz); }
static void my_free(void *p, void *ud) { (void)ud; free(p); }

int main(void) {
    /* 1. Version & transitive capability resolution */
    CHECK(JBO_SCRIPT_VERSION_MAJOR == 0 && JBO_SCRIPT_VERSION_MINOR == 9);
    uint32_t arith_caps = jbo_script_resolve_caps(JBO_CAP_ARITH);
    CHECK((arith_caps & JBO_CAP_EXEC) && (arith_caps & JBO_CAP_LEXER));
    CHECK(!(arith_caps & JBO_CAP_FFI));
    CHECK((jbo_script_resolve_caps(JBO_CAP_SELF) & JBO_CAP_ALL) == JBO_CAP_ALL);

    /* 2. Minimal capability VM rejects unavailable operations */
    JboScriptVm *min_vm = jbo_script_create(JBO_CAP_EXEC, NULL, NULL);
    CHECK(min_vm != NULL);
    JboValue out = jbo_val_void();
    CHECK(jbo_script_eval(min_vm, "1 + 2", &out) != NULL);
    CHECK(jbo_script_register_host(min_vm, "add3", host_add3, NULL) == 0);
    jbo_script_destroy(min_vm);

    /* 3. Custom allocator hooks & full VM */
    JboScriptAlloc al = { my_alloc, my_free, NULL };
    JboScriptLimits lim = { 500, 16, 0 };
    JboScriptVm *vm = jbo_script_create(JBO_CAP_ARITH | JBO_CAP_FUNCS | JBO_CAP_FFI, &lim, &al);
    CHECK(vm != NULL && custom_allocs >= 1);

    /* 4. Persistent globals & VM isolation */
    JboScriptVm *other = jbo_script_create(JBO_CAP_ARITH | JBO_CAP_FUNCS, NULL, NULL);
    CHECK(jbo_script_eval(vm, "x = 10", &out) == NULL && jbo_val_to_double(out) == 10.0);
    CHECK(jbo_script_eval(vm, "x sumji 32", &out) == NULL && jbo_val_to_double(out) == 42.0);
    CHECK(jbo_script_eval(other, "x", &out) != NULL);

    /* 5. Function pool define, multi-arg call, hot-reload, atomic rollback on error */
    const char *p2[2] = { "a", "b" };
    CHECK(jbo_script_define_func(vm, "combine", 2, p2, "a + b") == NULL);
    CHECK(jbo_script_has_func(vm, "combine") == 1);
    JboValue cargs[2] = { jbo_val_f64(19.0), jbo_val_f64(23.0) };
    CHECK(jbo_script_call(vm, "combine", 2, cargs, &out) == NULL && jbo_val_to_double(out) == 42.0);

    /* Failed recompile must preserve previous slot */
    CHECK(jbo_script_define_func(vm, "combine", 2, p2, "undefined_ident +") != NULL);
    CHECK(jbo_script_call(vm, "combine", 2, cargs, &out) == NULL && jbo_val_to_double(out) == 42.0);

    /* Successful atomic hot-reload */
    CHECK(jbo_script_define_func(vm, "combine", 2, p2, "a * b") == NULL);
    JboValue margs[2] = { jbo_val_f64(6.0), jbo_val_f64(7.0) };
    CHECK(jbo_script_call(vm, "combine", 2, margs, &out) == NULL && jbo_val_to_double(out) == 42.0);

    /* Introspection & unload */
    const char *names[16];
    CHECK(jbo_script_list_funcs(vm, names, 16) == 1 && !strcmp(names[0], "combine"));
    CHECK(jbo_script_unload_func(vm, "combine") == 1);
    CHECK(jbo_script_has_func(vm, "combine") == 0);

    /* 6. Multi-arg host binding + VM->host call + reset preserves host bindings */
    CHECK(jbo_script_register_host(vm, "add3", host_add3, NULL) == 1);
    const char *p1[1] = { "n" };
    CHECK(jbo_script_define_func(vm, "use_host", 1, p1, "add3(n, 10, 20)") == NULL);
    JboValue harg[1] = { jbo_val_i32(12) };
    CHECK(jbo_script_call(vm, "use_host", 1, harg, &out) == NULL && jbo_val_to_double(out) == 42.0);

    jbo_script_reset(vm);
    CHECK(jbo_script_has_func(vm, "use_host") == 0);
    JboValue h3[3] = { jbo_val_i32(10), jbo_val_i32(12), jbo_val_i32(20) };
    CHECK(jbo_script_call(vm, "add3", 3, h3, &out) == NULL && jbo_val_to_double(out) == 42.0);

    /* 7. JBO_CAP_FFI enforcement calling host from VM without FFI cap */
    CHECK(jbo_script_define_func(other, "bad_host", 0, NULL, "add3(1, 2, 3)") == NULL);
    CHECK(jbo_script_call(other, "bad_host", 0, NULL, &out) != NULL);
    CHECK(strstr(jbo_script_last_error(other), "JBO_CAP_FFI") != NULL);

    /* 8. Fuel budget enforcement (infinite loop halted) */
    CHECK(jbo_script_define_func(vm, "spin", 0, NULL, "__infinite_loop__") == NULL);
    CHECK(jbo_script_call(vm, "spin", 0, NULL, &out) != NULL);
    CHECK(strstr(jbo_script_last_error(vm), "fuel") != NULL);

    /* 9. Call-stack depth limit enforcement */
    CHECK(jbo_script_define_func(vm, "boom", 1, p1, "boom(n)") == NULL);
    CHECK(jbo_script_call(vm, "boom", 1, harg, &out) != NULL);
    CHECK(strstr(jbo_script_last_error(vm), "depth") != NULL);

    /* 10. Optional POSIX fork() isolation */
    int used_fork = 0;
    CHECK(jbo_script_eval_isolated(vm, "6 pilji 7", &out, &used_fork) == NULL && jbo_val_to_double(out) == 42.0);

    printf("test_script PASSED (mode=%s, used_fork=%d)\n", jbo_script_isolation_mode(), used_fork);
    jbo_script_destroy(vm);
    jbo_script_destroy(other);
    return 0;
}
