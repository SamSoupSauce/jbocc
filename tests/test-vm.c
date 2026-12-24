#include "jbo_vm.h"
#include "vm_lower.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); abort(); } } while (0)

static JboValue run(const JboVmProgram *p, FfiContext *ffi, const JboVmLimits *l, const char **err) {
    JboValue out = jbo_val_void();
    *err = jbo_vm_run(p, l, ffi, &out);
    return out;
}

static uint64_t to_u(JboValue v) { return v.kind == JBO_VAL_U64 ? v.as.u64 : (uint64_t)v.as.i64; }

int main(int argc, char **argv) {
    const char *lib = argc > 1 ? argv[1] : "./libffi_testlib.so";
    const char *err;

    /* sum = 0; i = 1; while (i <= 10) { sum += i; i += 1 } return sum  -> 55 */
    JboValue c1[] = { jbo_val_i64(0), jbo_val_i64(1), jbo_val_i64(10) };
    JboVmInsn sum[] = {
        {VM_PUSH_CONST,0},{VM_STORE,0},            /* 0,1  sum=0 */
        {VM_PUSH_CONST,1},{VM_STORE,1},            /* 2,3  i=1 */
        {VM_LOAD,1},{VM_PUSH_CONST,2},{VM_LE,0},{VM_JZ,17}, /* 4..7 */
        {VM_LOAD,0},{VM_LOAD,1},{VM_ADD,0},{VM_STORE,0},    /* 8..11 */
        {VM_LOAD,1},{VM_PUSH_CONST,1},{VM_ADD,0},{VM_STORE,1}, /* 12..15 */
        {VM_JMP,4},                                /* 16 */
        {VM_LOAD,0},{VM_RET,0},                    /* 17,18 */
    };
    JboVmFunc f_sum = {sum, sizeof sum / sizeof *sum, 0, 2};
    JboVmProgram p = {&f_sum, 1, c1, 3, NULL, 0, NULL, 0, 0, 0};
    JboValue r = run(&p, NULL, NULL, &err);
    CHECK(!err); CHECK(r.as.i64 == 55);

    /* fuel limit stops an infinite loop */
    JboVmInsn spin[] = {{VM_JMP,0}};
    JboVmFunc f_spin = {spin, 1, 0, 0};
    JboVmProgram ps = {&f_spin, 1, NULL, 0, NULL, 0, NULL, 0, 0, 0};
    JboVmLimits lim = {1000, 0};
    run(&ps, NULL, &lim, &err);
    CHECK(err && !strcmp(err, "fuel exhausted"));

    /* recursion: fact(n) = n <= 1 ? 1 : n * fact(n-1); fact(10) = 3628800 */
    JboValue c2[] = { jbo_val_i64(1), jbo_val_i64(10) };
    JboVmInsn fact[] = {
        {VM_LOAD,0},{VM_PUSH_CONST,0},{VM_LE,0},{VM_JZ,6},
        {VM_PUSH_CONST,0},{VM_RET,0},
        {VM_LOAD,0},{VM_LOAD,0},{VM_PUSH_CONST,0},{VM_SUB,0},{VM_CALL,1},{VM_MUL,0},{VM_RET,0},
    };
    JboVmInsn main2[] = {{VM_PUSH_CONST,1},{VM_CALL,1},{VM_RET,0}};
    JboVmFunc fs[] = { {main2, 3, 0, 0}, {fact, sizeof fact / sizeof *fact, 1, 1} };
    JboVmProgram pf = {fs, 2, c2, 2, NULL, 0, NULL, 0, 0, 0};
    r = run(&pf, NULL, NULL, &err);
    CHECK(!err); CHECK(r.as.i64 == 3628800);

    /* division by zero is an error, not a crash */
    JboValue c3[] = { jbo_val_i64(1), jbo_val_i64(0) };
    JboVmInsn dz[] = {{VM_PUSH_CONST,0},{VM_PUSH_CONST,1},{VM_DIV,0},{VM_RET,0}};
    JboVmFunc f_dz = {dz, 4, 0, 0};
    JboVmProgram pd = {&f_dz, 1, c3, 2, NULL, 0, NULL, 0, 0, 0};
    run(&pd, NULL, NULL, &err);
    CHECK(err && !strcmp(err, "division by zero"));

    /* memory + FFI: buf=alloc(16); write f64; read back; call test_add_i32 and test_mul_f64 */
    JboVmLib libs[] = {{"t", lib}};
    if (ffi_has_libffi()) {
    JboValue c4[] = { jbo_val_i64(16), jbo_val_i64(0), jbo_val_f64(2.5), jbo_val_i32(40), jbo_val_i32(2) };
    JboVmBind binds[] = {
        {"add", "t", "test_add_i32", JBO_VAL_I32, 2, {JBO_VAL_I32, JBO_VAL_I32}},
        {"mul", "t", "test_mul_f64", JBO_VAL_F64, 2, {JBO_VAL_F64, JBO_VAL_F64}},
    };
    JboVmInsn mem[] = {
        {VM_PUSH_CONST,0},{VM_ALLOC,0},{VM_STORE,0},                       /* buf */
        {VM_LOAD,0},{VM_PUSH_CONST,1},{VM_PUSH_CONST,2},{VM_MEM_WRITE,JBO_VAL_F64},
        {VM_LOAD,0},{VM_PUSH_CONST,1},{VM_MEM_READ,JBO_VAL_F64},           /* 2.5 */
        {VM_PUSH_CONST,2},{VM_FFI_CALL,1},                                 /* 2.5*2.5 = 6.25 */
        {VM_STORE,1},
        {VM_PUSH_CONST,3},{VM_PUSH_CONST,4},{VM_FFI_CALL,0},{VM_STORE,2},  /* 42 */
        {VM_LOAD,0},{VM_FREE,0},
        {VM_LOAD,1},{VM_LOAD,2},{VM_ADD,0},{VM_RET,0},                     /* 48.25 */
    };
    JboVmFunc f_mem = {mem, sizeof mem / sizeof *mem, 0, 3};
    JboVmProgram pm = {&f_mem, 1, c4, 5, libs, 1, binds, 2, 0, 0};
    FfiContext *ffi = ffi_ctx_create();
    CHECK(ffi);
    r = run(&pm, ffi, NULL, &err);
    if (err) fprintf(stderr, "vm error: %s\n", err);
    CHECK(!err);
    CHECK(r.kind == JBO_VAL_F64 && r.as.f64 == 48.25);
    ffi_ctx_destroy(ffi);


    /* strings through FFI: strlen("hello") */
    {
        JboValue cs[] = { jbo_val_str("hello") };
        JboVmBind sb[] = {{"slen", "t", "test_strlen", JBO_VAL_U64, 1, {JBO_VAL_STR}}};
        JboVmInsn si[] = {{VM_PUSH_CONST,0},{VM_FFI_CALL,0},{VM_RET,0}};
        JboVmFunc sf = {si, 3, 0, 0};
        JboVmProgram sp = {&sf, 1, cs, 1, libs, 1, sb, 1, 0, 0};
        FfiContext *f2 = ffi_ctx_create();
        r = run(&sp, f2, NULL, &err);
        if (err) fprintf(stderr, "vm error: %s\n", err);
        CHECK(!err); CHECK(to_u(r) == 5);

        /* serialize, reload, run again; also reject corrupt images */
        unsigned char *img = NULL; size_t n = 0;
        CHECK(jbo_vm_image_save(&sp, &img, &n));
        const char *lerr = NULL;
        JboVmImage *im = jbo_vm_image_load(img, n, &lerr);
        CHECK(im);
        FfiContext *f3 = ffi_ctx_create();
        r = run(jbo_vm_image_program(im), f3, NULL, &err);
        CHECK(!err); CHECK(to_u(r) == 5);
        jbo_vm_image_free(im);
        for (size_t cut = 0; cut < n; cut += 7) CHECK(!jbo_vm_image_load(img, cut, &lerr));
        img[0] = 'X';
        CHECK(!jbo_vm_image_load(img, n, &lerr));
        free(img);
        ffi_ctx_destroy(f2); ffi_ctx_destroy(f3);
    }

    /* callbacks: test_invoke_cb(cb, 21) where cb(x) = x * 2 -> 42 */
    {
        JboValue cc[] = { jbo_val_i32(2), jbo_val_i32(21) };
        JboVmBind cbb[] = {{"inv", "t", "test_invoke_cb", JBO_VAL_I32, 2, {JBO_VAL_PTR, JBO_VAL_I32}, 0, {0, 0}}};
        JboVmInsn cb_fn[] = {{VM_LOAD,0},{VM_PUSH_CONST,0},{VM_MUL,0},{VM_RET,0}};
        JboVmInsn cb_main[] = {{VM_CALLBACK,1},{VM_PUSH_CONST,1},{VM_FFI_CALL,0},{VM_RET,0}};
        JboVmFunc cbfs[] = {{cb_main, 4, 0, 0}, {cb_fn, 4, 1, 1}};
        JboVmProgram cbp = {cbfs, 2, cc, 2, libs, 1, cbb, 1, 0, 0, NULL, 0};
        FfiContext *f4 = ffi_ctx_create();
        r = run(&cbp, f4, NULL, &err);
        if (err) fprintf(stderr, "vm error: %s\n", err);
        CHECK(!err); CHECK(r.as.i32 == 42);
        ffi_ctx_destroy(f4);
    }

    /* lowering: compile JBO source with cpacu_sorcu, bartu_fancu, fancu + ffi_alloc/read/write */
    {
        char src[1024];
        snprintf(src, sizeof src,
            "cpacu_sorcu t \"%s\".\n"
            "bartu_fancu t test_add_i32 i32 i32 -> i32.\n"
            "fancu .helper(x) i32 gasnu\n"
            "  buf = ffi_alloc(4).\n"
            "  ffi_write_i32(buf, 0, x).\n"
            "  v = ffi_read_i32(buf, 0).\n"
            "  ffi_free(buf).\n"
            "  xruti test_add_i32(v, 10).\n"
            "fanmo fancu.\n"
            "xruti .helper(32).\n", lib);
        JboVmModule *mod = NULL;
        const char *cerr = jbo_vm_compile(src, &mod);
        if (cerr) fprintf(stderr, "compile error: %s\n", cerr);
        CHECK(!cerr && mod);
        FfiContext *f5 = ffi_ctx_create();
        r = run(jbo_vm_module_program(mod), f5, NULL, &err);
        if (err) fprintf(stderr, "vm error: %s\n", err);
        CHECK(!err); CHECK(r.as.i32 == 42);
        ffi_ctx_destroy(f5);
        jbo_vm_module_free(mod);
    }
    } /* end if (ffi_has_libffi()) */

    /* lowering: control flow (ganai, cabna) + ffi_write_str + ffi_read_ptr/write_ptr */
    if (ffi_has_libffi()) {
        char src[1024];
        snprintf(src, sizeof src,
            "cpacu_sorcu t \"%s\".\n"
            "bartu_fancu t test_strlen ptr -> u64.\n"
            "fancu .sum_to(n) i64 gasnu\n"
            "  s = 0.\n"
            "  i = 1.\n"
            "  cabna i <= n gasnu\n"
            "    ganai i > 0\n"
            "      s = s + i.\n"
            "    fanmo ganai.\n"
            "    i = i + 1.\n"
            "  fanmo cabna.\n"
            "  buf = ffi_alloc(32).\n"
            "  ffi_write_str(buf, 0, \"hello\").\n"
            "  sl = test_strlen(buf).\n"
            "  ffi_free(buf).\n"
            "  xruti s + sl.\n"
            "fanmo fancu.\n"
            "xruti .sum_to(10).\n", lib);
        JboVmModule *mod = NULL;
        const char *cerr = jbo_vm_compile(src, &mod);
        if (cerr) fprintf(stderr, "compile error: %s\n", cerr);
        CHECK(!cerr && mod);
        FfiContext *f6 = ffi_ctx_create();
        r = run(jbo_vm_module_program(mod), f6, NULL, &err);
        if (err) fprintf(stderr, "vm error: %s\n", err);
        CHECK(!err); CHECK(r.as.i64 == 60);
        ffi_ctx_destroy(f6);
        jbo_vm_module_free(mod);
    }

    /* lowering: ro loop + nago (else) */
    {
        const char *src =
            "s = 0.\n"
            "ro i 0 5 gasnu\n"
            "  ganai i == 2\n"
            "    s = s + 10.\n"
            "  nago\n"
            "    s = s + i.\n"
            "  fanmo ganai.\n"
            "fanmo ro.\n"
            "xruti s.\n";
        JboVmModule *mod = NULL;
        const char *cerr = jbo_vm_compile(src, &mod);
        if (cerr) fprintf(stderr, "compile error: %s\n", cerr);
        CHECK(!cerr && mod);
        r = run(jbo_vm_module_program(mod), NULL, NULL, &err);
        CHECK(!err); CHECK(r.as.i64 == 18); /* 0 + 1 + 10 + 3 + 4 = 18 */
        jbo_vm_module_free(mod);
    }

    puts("vm tests passed");
    return 0;
}
