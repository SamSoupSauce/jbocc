#ifndef JBO_FFI_RUNTIME_H
#define JBO_FFI_RUNTIME_H

#include "jbo_value.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Real runtime C FFI (dlopen/dlsym + libffi + C-to-JBO closures).
 * Compiles cleanly even when libffi is absent; calls return a clear error
 * diagnostic when JBOCC_HAS_LIBFFI is not defined.
 */

enum {
    JBO_FFI_MAX_LIBS      = 64,
    JBO_FFI_MAX_FUNCS     = 256,
    JBO_FFI_MAX_STRUCTS   = 64,
    JBO_FFI_MAX_FIELDS    = 32,
    JBO_FFI_MAX_ARGS      = 32,
    JBO_FFI_MAX_CALLBACKS    = 64,
    JBO_FFI_MAX_HANDLES      = 1024,
    JBO_FFI_MAX_STATIC_FUNCS = 256
};

typedef struct FfiContext FfiContext;

/* C-to-JBO callback trampoline target. */
typedef JboValue (*JboFfiCallbackFn)(size_t nargs, const JboValue *args, void *user_ctx);

/* Host/static FFI function handler (works without dlopen/libffi on Emscripten/WASM and embedded hosts). */
typedef JboValue (*JboFfiStaticFn)(size_t nargs, const JboValue *args, void *user_ctx);

/* Lifecycle */
FfiContext *ffi_ctx_create(void);
void ffi_ctx_destroy(FfiContext *ctx);
const char *ffi_last_error(const FfiContext *ctx);
int ffi_has_libffi(void);

/* Library loading & static registration (Emscripten / embedded hosts) */
int ffi_load_lib(FfiContext *ctx, const char *alias, const char *path);
int ffi_unload_lib(FfiContext *ctx, const char *alias);
void *ffi_find_symbol(FfiContext *ctx, const char *lib_alias, const char *sym_name);
int ffi_register_static_lib(FfiContext *ctx, const char *alias);
int ffi_register_static_func(FfiContext *ctx,
                             const char *lib_alias,
                             const char *sym_name,
                             JboFfiStaticFn fn,
                             void *user_ctx);

/* Struct type registration */
int ffi_define_struct(FfiContext *ctx, const char *name,
                      size_t nfields, const JboValueKind *field_types,
                      const char *const *field_names);
int ffi_find_struct(const FfiContext *ctx, const char *name);
size_t ffi_struct_size(const FfiContext *ctx, int struct_id);
size_t ffi_struct_field_offset(const FfiContext *ctx, int struct_id, size_t field_idx);

/* Function binding & invocation */
int ffi_bind_func(FfiContext *ctx,
                  const char *alias,
                  const char *lib_alias,
                  const char *sym_name,
                  JboValueKind ret_type,
                  int ret_struct_id,
                  size_t nargs,
                  const JboValueKind *arg_types,
                  const int *arg_struct_ids,
                  int is_variadic);

int ffi_has_func(const FfiContext *ctx, const char *alias);
int ffi_call_func(FfiContext *ctx,
                  const char *alias,
                  size_t nargs,
                  const JboValue *args,
                  JboValue *out_ret);

/* C-to-JBO callback closures (requires JBOCC_HAS_LIBFFI) */
void *ffi_create_callback(FfiContext *ctx,
                          JboValueKind ret_type,
                          size_t nargs,
                          const JboValueKind *arg_types,
                          JboFfiCallbackFn fn,
                          void *user_ctx,
                          int *out_cb_id);
int ffi_free_callback(FfiContext *ctx, int cb_id);

/* Out-param / scratch buffer helpers */
void *ffi_alloc_buffer(size_t size);
void ffi_free_buffer(void *buf);
/* Pointer slots borrow their targets. C callers must keep strings alive. */
int ffi_write_ptr(void *buf, size_t offset, void *val);
int ffi_read_ptr(const void *buf, size_t offset, void **out);
int ffi_write_str(void *buf, size_t offset, const char *val);
int ffi_read_i32(const void *buf, size_t offset, int32_t *out);
int ffi_write_i32(void *buf, size_t offset, int32_t val);
int ffi_read_f32(const void *buf, size_t offset, float *out);
int ffi_write_f32(void *buf, size_t offset, float val);
int ffi_read_f64(const void *buf, size_t offset, double *out);
int ffi_write_f64(void *buf, size_t offset, double val);

/* Opaque handle table for evaluator interoperability (preserves full 64-bit ptrs) */
int ffi_handle_store(FfiContext *ctx, JboValue val);
int ffi_handle_get(const FfiContext *ctx, int handle_id, JboValue *out_val);
void ffi_handle_release(FfiContext *ctx, int handle_id);

/* Type name parsing helper ("i32", "f64", "ptr", "str", "void", etc.) */
int ffi_parse_type(const char *name, JboValueKind *out_kind);
const char *ffi_type_name(JboValueKind kind);

/* Statement helper for JBO inline FFI declarations */
int ffi_is_stmt(const char *line);
const char *ffi_stmt(FfiContext *ctx, const char *line);

#endif /* JBO_FFI_RUNTIME_H */
