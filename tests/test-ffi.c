#include "ffi_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

static JboValue static_mul_i32(size_t nargs, const JboValue *args, void *ctx) {
    (void)ctx;
    int32_t a = (nargs > 0) ? (int32_t)jbo_val_to_double(args[0]) : 0;
    int32_t b = (nargs > 1) ? (int32_t)jbo_val_to_double(args[1]) : 0;
    return jbo_val_i32(a * b);
}

#ifdef JBOCC_HAS_LIBFFI
static JboValue cb_double_i32(size_t nargs, const JboValue *args, void *ctx) {
    (void)ctx;
    CHECK(nargs == 1);
    return jbo_val_i32(args[0].as.i32 * 2);
}

static JboValue cb_check_c_ptr(size_t nargs, const JboValue *args, void *ctx) {
    int *saw_from_c = (int *)ctx;
    CHECK(nargs == 1);
    CHECK(args[0].kind == JBO_VAL_PTR);
    CHECK(args[0].from_c == 1);
    CHECK(args[0].gc_enabled == 0);
    if (saw_from_c) *saw_from_c = (args[0].from_c == 1 && args[0].gc_enabled == 0);
    return jbo_val_i32(args[0].as.ptr ? 77 : 0);
}
#endif

int main(int argc, char **argv) {
    const char *lib_path = (argc > 1) ? argv[1] : "./libffi_testlib.so";
    FfiContext *ctx = ffi_ctx_create();
    CHECK(ctx != NULL);

    /* 1. Missing library / symbol diagnostics */
    CHECK(ffi_load_lib(ctx, "missing", "/nonexistent/does_not_exist.so") == 0);
    CHECK(strlen(ffi_last_error(ctx)) > 0);

    /* 2. Load self-contained test shared library */
    CHECK(ffi_load_lib(ctx, "t", lib_path) == 1);
    CHECK(ffi_find_symbol(ctx, "t", "test_add_i32") != NULL);
    CHECK(ffi_find_symbol(ctx, "t", "definitely_missing_symbol") == NULL);
    CHECK(strlen(ffi_last_error(ctx)) > 0);

    /* 3. Struct layout registration (works with or without libffi) */
    JboValueKind pt_fields[2] = { JBO_VAL_I32, JBO_VAL_I32 };
    const char *pt_names[2] = { "x", "y" };
    int pt_id = ffi_define_struct(ctx, "TestPoint", 2, pt_fields, pt_names);
    CHECK(pt_id >= 0);
    CHECK(ffi_struct_size(ctx, pt_id) == 8);
    CHECK(ffi_struct_field_offset(ctx, pt_id, 0) == 0);
    CHECK(ffi_struct_field_offset(ctx, pt_id, 1) == 4);

    /* 4. Out-param scratch buffer helpers & opaque handles */
    void *buf = ffi_alloc_buffer(8);
    CHECK(buf != NULL);
    CHECK(ffi_write_i32(buf, 0, 123) == 1);
    int32_t tmp = 0;
    CHECK(ffi_read_i32(buf, 0, &tmp) == 1 && tmp == 123);
    unsigned char slot[1 + sizeof(void *)];
    void *out_ptr = NULL;
    CHECK(ffi_write_ptr(slot, 1, buf));
    CHECK(ffi_read_ptr(slot, 1, &out_ptr) && out_ptr == buf);
    CHECK(ffi_write_ptr(slot, 1, NULL));
    CHECK(ffi_read_ptr(slot, 1, &out_ptr) && !out_ptr);
    CHECK(ffi_write_str(slot, 1, "shader"));
    CHECK(ffi_read_ptr(slot, 1, &out_ptr) && !strcmp(out_ptr, "shader"));
    CHECK(!ffi_write_ptr(NULL, 0, buf));
    CHECK(!ffi_write_str(NULL, 0, "shader"));
    CHECK(!ffi_read_ptr(NULL, 0, &out_ptr));
    CHECK(!ffi_read_ptr(slot, 1, NULL));
    CHECK(jbo_val_u32(UINT32_MAX).as.u32 == UINT32_MAX);
    ffi_free_buffer(buf);

    int h = ffi_handle_store(ctx, jbo_val_c_ptr((void *)(uintptr_t)0xdeadbeefULL));
    CHECK(h > 0);
    JboValue hv;
    CHECK(ffi_handle_get(ctx, h, &hv) == 1);
    CHECK(hv.kind == JBO_VAL_PTR && hv.from_c == 1 && hv.gc_enabled == 0);
    CHECK((uintptr_t)hv.as.ptr == (uintptr_t)0xdeadbeefULL);
    ffi_handle_release(ctx, h);
    CHECK(ffi_handle_get(ctx, h, &hv) == 0);

    /* 5. Inline FFI statement parser */
    JboValueKind k_i32[2] = { JBO_VAL_I32, JBO_VAL_I32 };
    CHECK(ffi_is_stmt("extern-fn t test_add_i32 i32 i32 -> i32") == 1);
    CHECK(ffi_stmt(ctx, "extern-fn t test_add_i32 i32 i32 -> i32") == NULL);

#ifdef JBOCC_HAS_LIBFFI
    JboValue ret;
    JboValue a2[2] = { jbo_val_i32(19), jbo_val_i32(23) };
    CHECK(ffi_call_func(ctx, "test_add_i32", 2, a2, &ret) == 1);
    CHECK(ret.kind == JBO_VAL_I32 && ret.as.i32 == 42);

    JboValueKind k_f64[2] = { JBO_VAL_F64, JBO_VAL_F64 };
    CHECK(ffi_bind_func(ctx, "mul_f64", "t", "test_mul_f64", JBO_VAL_F64, -1, 2, k_f64, NULL, 0) == 1);
    JboValue f2[2] = { jbo_val_f64(6.0), jbo_val_f64(7.0) };
    CHECK(ffi_call_func(ctx, "mul_f64", 2, f2, &ret) == 1);
    CHECK(ret.kind == JBO_VAL_F64 && ret.as.f64 == 42.0);

    JboValueKind k_str[1] = { JBO_VAL_STR };
    CHECK(ffi_bind_func(ctx, "t_strlen", "t", "test_strlen", JBO_VAL_U64, -1, 1, k_str, NULL, 0) == 1);
    JboValue s1[1] = { jbo_val_str("jbocc") };
    CHECK(ffi_call_func(ctx, "t_strlen", 1, s1, &ret) == 1);
    CHECK(ret.as.u64 == 5);

    /* Opaque pointer & NULL check */
    JboValueKind k_i1[1] = { JBO_VAL_I32 };
    CHECK(ffi_bind_func(ctx, "get_op", "t", "test_get_opaque", JBO_VAL_PTR, -1, 1, k_i1, NULL, 0) == 1);
    JboValue nz[1] = { jbo_val_i32(1) };
    CHECK(ffi_call_func(ctx, "get_op", 1, nz, &ret) == 1);
    CHECK(ret.kind == JBO_VAL_PTR && ret.as.ptr != NULL && ret.from_c == 1 && ret.gc_enabled == 0);
    JboValue z[1] = { jbo_val_i32(0) };
    CHECK(ffi_call_func(ctx, "get_op", 1, z, &ret) == 1);
    CHECK(ret.kind == JBO_VAL_PTR && ret.as.ptr == NULL);

    /* Out-params: test_get_size(handle, &w, &h) */
    JboValueKind k_sz[3] = { JBO_VAL_PTR, JBO_VAL_PTR, JBO_VAL_PTR };
    CHECK(ffi_bind_func(ctx, "get_sz", "t", "test_get_size", JBO_VAL_VOID, -1, 3, k_sz, NULL, 0) == 1);
    void *wb = ffi_alloc_buffer(4), *hb = ffi_alloc_buffer(4);
    JboValue szargs[3] = { jbo_val_c_ptr(NULL), jbo_val_c_ptr(wb), jbo_val_c_ptr(hb) };
    CHECK(ffi_call_func(ctx, "get_sz", 3, szargs, NULL) == 1);
    int32_t w = 0, ht = 0;
    ffi_read_i32(wb, 0, &w); ffi_read_i32(hb, 0, &ht);
    CHECK(w == 800 && ht == 600);
    ffi_free_buffer(wb); ffi_free_buffer(hb);

    /* Struct by value */
    JboValueKind k_pt[1] = { JBO_VAL_STRUCT };
    int s_pt[1] = { pt_id };
    CHECK(ffi_bind_func(ctx, "pt_sum", "t", "test_point_sum", JBO_VAL_I32, -1, 1, k_pt, s_pt, 0) == 1);
    void *pbuf = ffi_alloc_buffer(8);
    ffi_write_i32(pbuf, 0, 15);
    ffi_write_i32(pbuf, 4, 27);
    JboValue ptv = jbo_val_void();
    ptv.kind = JBO_VAL_STRUCT;
    ptv.as.st.data = pbuf; ptv.as.st.size = 8; ptv.as.st.type_id = pt_id;
    CHECK(ffi_call_func(ctx, "pt_sum", 1, &ptv, &ret) == 1 && ret.as.i32 == 42);
    ffi_free_buffer(pbuf);

    /* C-to-JBO callbacks via libffi closure */
    int cb_id = 0;
    JboValueKind cb_args[1] = { JBO_VAL_I32 };
    void *cb_ptr = ffi_create_callback(ctx, JBO_VAL_I32, 1, cb_args, cb_double_i32, NULL, &cb_id);
    CHECK(cb_ptr != NULL && cb_id > 0);
    JboValueKind k_cb[2] = { JBO_VAL_PTR, JBO_VAL_I32 };
    CHECK(ffi_bind_func(ctx, "inv_cb", "t", "test_invoke_cb", JBO_VAL_I32, -1, 2, k_cb, NULL, 0) == 1);
    JboValue cba[2] = { jbo_val_c_ptr(cb_ptr), jbo_val_i32(21) };
    CHECK(ffi_call_func(ctx, "inv_cb", 2, cba, &ret) == 1 && ret.as.i32 == 42);
    CHECK(ffi_free_callback(ctx, cb_id) == 1);

    int saw_from_c = 0;
    int cb_id2 = 0;
    JboValueKind ptr_args[1] = { JBO_VAL_PTR };
    void *cb_ptr2 = ffi_create_callback(ctx, JBO_VAL_I32, 1, ptr_args, cb_check_c_ptr, &saw_from_c, &cb_id2);
    CHECK(cb_ptr2 != NULL);
    JboValueKind k_pcb[2] = { JBO_VAL_PTR, JBO_VAL_PTR };
    CHECK(ffi_bind_func(ctx, "inv_pcb", "t", "test_invoke_ptr_cb", JBO_VAL_I32, -1, 2, k_pcb, NULL, 0) == 1);
    JboValue pcba[2] = { jbo_val_c_ptr(cb_ptr2), jbo_val_c_ptr((void *)&saw_from_c) };
    CHECK(ffi_call_func(ctx, "inv_pcb", 2, pcba, &ret) == 1 && ret.as.i32 == 77);
    CHECK(saw_from_c == 1);
    CHECK(ffi_free_callback(ctx, cb_id2) == 1);
    printf("test_ffi PASSED (libffi=ENABLED)\n");
#else
    (void)k_i32;
    /* Without libffi, ffi_call_func and callbacks return clear diagnostics. */
    JboValue a2[2] = { jbo_val_i32(1), jbo_val_i32(2) };
    CHECK(ffi_call_func(ctx, "test_add_i32", 2, a2, NULL) == 0);
    CHECK(strstr(ffi_last_error(ctx), "libffi") != NULL);
    printf("test_ffi PASSED (libffi=DISABLED, fallback diagnostics verified)\n");
#endif

    /* Static FFI dispatch table (used by Emscripten/WASM & embedded hosts) */
    CHECK(ffi_register_static_func(ctx, "slib", "static_Mul", static_mul_i32, NULL) == 1);
    CHECK(ffi_stmt(ctx, "extern-fn slib static_Mul i32 i32 -> i32") == NULL);
    JboValue sm_args[2] = { jbo_val_i32(6), jbo_val_i32(7) };
    JboValue sm_ret = jbo_val_void();
    CHECK(ffi_call_func(ctx, "static_mul", 2, sm_args, &sm_ret) == 1 && sm_ret.as.i32 == 42);

    ffi_ctx_destroy(ctx);
    return 0;
}
