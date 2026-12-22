#include "interp.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

static double host_double(double x, void *ctx) {
    (void)ctx;
    return x * 2.0;
}

int main(void) {
    /* 1. Transitive capability resolution */
    uint32_t arith_caps = jbo_interp_resolve_caps(JBO_CAP_ARITH);
    CHECK((arith_caps & JBO_CAP_EXEC) && (arith_caps & JBO_CAP_LEXER));
    CHECK(!(arith_caps & JBO_CAP_FFI));
    uint32_t self_caps = jbo_interp_resolve_caps(JBO_CAP_SELF);
    CHECK((self_caps & JBO_CAP_ALL) == JBO_CAP_ALL);

    /* 2. Minimal capability build rejects unavailable operations */
    JboInterp *min_vm = jbo_interp_create(JBO_CAP_EXEC);
    double out = 0;
    CHECK(jbo_interp_eval(min_vm, "1 + 2", &out) != NULL);
    CHECK(jbo_interp_register_host(min_vm, "dbl", host_double, NULL) == 0);
    jbo_interp_destroy(min_vm);

    /* 3. Persistent state across evaluations + independent instances */
    JboInterp *a = jbo_interp_create(JBO_CAP_ARITH | JBO_CAP_FFI);
    JboInterp *b = jbo_interp_create(JBO_CAP_ARITH);
    CHECK(jbo_interp_eval(a, "x = 10", &out) == NULL && out == 10.0);
    CHECK(jbo_interp_eval(a, "x sumji 32", &out) == NULL && out == 42.0);
    CHECK(jbo_interp_eval(b, "x", &out) != NULL); /* isolated instance */

    /* 4. Host interface registration + reset preserves host registrations */
    CHECK(jbo_interp_register_host(a, "dbl", host_double, NULL) == 1);
    CHECK(jbo_interp_call(a, "dbl", 21.0, &out) == NULL && out == 42.0);
    jbo_interp_reset(a);
    CHECK(jbo_interp_eval(a, "x", &out) != NULL); /* interpreted state cleared */
    CHECK(jbo_interp_call(a, "dbl", 10.0, &out) == NULL && out == 20.0); /* host preserved */

    /* 5. POSIX fork() child-process isolation */
    int used_fork = 0;
    CHECK(jbo_interp_eval_isolated(a, "6 pilji 7", &out, &used_fork) == NULL && out == 42.0);
    printf("test_interp PASSED (mode=%s, used_fork=%d)\n", jbo_interp_isolation_mode(), used_fork);

    jbo_interp_destroy(a);
    jbo_interp_destroy(b);
    return 0;
}
