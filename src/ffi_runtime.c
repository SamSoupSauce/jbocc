#if defined(__EMSCRIPTEN__)
/* No dlopen/dlclose required on Emscripten/WASM; uses static/host dispatch table. */
#elif !defined(_WIN32)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dlfcn.h>
#else
#include <windows.h>
#endif

#include "ffi_runtime.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef JBOCC_HAS_LIBFFI
#include <ffi.h>
#endif

typedef struct {
    char alias[64];
    char path[256];
    void *handle;
    int is_static;
    int used;
} FfiLib;

typedef struct {
    char lib_alias[64];
    char sym_name[128];
    JboFfiStaticFn fn;
    void *user_ctx;
    int used;
} FfiStaticFunc;

typedef struct {
    char name[64];
    size_t nfields;
    JboValueKind field_types[JBO_FFI_MAX_FIELDS];
    char field_names[JBO_FFI_MAX_FIELDS][64];
    size_t field_offsets[JBO_FFI_MAX_FIELDS];
    size_t size;
    size_t align;
    int used;
#ifdef JBOCC_HAS_LIBFFI
    ffi_type ffi_st;
    ffi_type *ffi_elems[JBO_FFI_MAX_FIELDS + 1];
#endif
} FfiStruct;

typedef struct {
    char alias[64];
    char lib_alias[64];
    char sym_name[128];
    void *sym;
    JboValueKind ret_type;
    int ret_struct_id;
    size_t nargs;
    JboValueKind arg_types[JBO_FFI_MAX_ARGS];
    int arg_struct_ids[JBO_FFI_MAX_ARGS];
    int is_variadic;
    int used;
    JboFfiStaticFn static_fn;
    void *static_user_ctx;
#ifdef JBOCC_HAS_LIBFFI
    ffi_cif cif;
    ffi_type *ffi_args[JBO_FFI_MAX_ARGS];
    int cif_ready;
#endif
} FfiFunc;

typedef struct {
    int id;
    int used;
    JboValueKind ret_type;
    size_t nargs;
    JboValueKind arg_types[JBO_FFI_MAX_ARGS];
    JboFfiCallbackFn fn;
    void *user_ctx;
    void *code_ptr;
#ifdef JBOCC_HAS_LIBFFI
    ffi_closure *closure;
    ffi_cif cif;
    ffi_type *ffi_args[JBO_FFI_MAX_ARGS];
#endif
} FfiCallback;

struct FfiContext {
    FfiLib libs[JBO_FFI_MAX_LIBS];
    FfiStaticFunc static_funcs[JBO_FFI_MAX_STATIC_FUNCS];
    FfiStruct structs[JBO_FFI_MAX_STRUCTS];
    FfiFunc funcs[JBO_FFI_MAX_FUNCS];
    FfiCallback callbacks[JBO_FFI_MAX_CALLBACKS];
    JboValue handles[JBO_FFI_MAX_HANDLES];
    unsigned char handle_used[JBO_FFI_MAX_HANDLES];
    int next_cb_id;
    char last_error[256];
};

static void ffi_set_error(FfiContext *ctx, const char *fmt, ...) {
    if (!ctx) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(ctx->last_error, sizeof ctx->last_error, fmt, ap);
    va_end(ap);
}

static size_t scalar_size(JboValueKind k) {
    switch (k) {
    case JBO_VAL_I8:
    case JBO_VAL_U8:   return 1;
    case JBO_VAL_I16:
    case JBO_VAL_U16:  return 2;
    case JBO_VAL_I32:
    case JBO_VAL_U32:
    case JBO_VAL_F32:
    case JBO_VAL_BOOL: return 4;
    case JBO_VAL_I64:
    case JBO_VAL_U64:
    case JBO_VAL_F64:
    case JBO_VAL_STR:
    case JBO_VAL_PTR:  return sizeof(void *);
    default:           return 0;
    }
}

#ifdef JBOCC_HAS_LIBFFI
static ffi_type *kind_to_ffi_type(FfiContext *ctx, JboValueKind k, int struct_id) {
    switch (k) {
    case JBO_VAL_VOID:   return &ffi_type_void;
    case JBO_VAL_I8:     return &ffi_type_sint8;
    case JBO_VAL_U8:     return &ffi_type_uint8;
    case JBO_VAL_I16:    return &ffi_type_sint16;
    case JBO_VAL_U16:    return &ffi_type_uint16;
    case JBO_VAL_I32:
    case JBO_VAL_BOOL:   return &ffi_type_sint32;
    case JBO_VAL_U32:    return &ffi_type_uint32;
    case JBO_VAL_I64:    return &ffi_type_sint64;
    case JBO_VAL_U64:    return &ffi_type_uint64;
    case JBO_VAL_F32:    return &ffi_type_float;
    case JBO_VAL_F64:    return &ffi_type_double;
    case JBO_VAL_STR:
    case JBO_VAL_PTR:    return &ffi_type_pointer;
    case JBO_VAL_STRUCT:
        if (ctx && struct_id >= 0 && struct_id < JBO_FFI_MAX_STRUCTS && ctx->structs[struct_id].used)
            return &ctx->structs[struct_id].ffi_st;
        return NULL;
    default: return NULL;
    }
}

static void ffi_closure_trampoline(ffi_cif *cif, void *ret, void **args, void *user_data) {
    (void)cif;
    FfiCallback *cb = (FfiCallback *)user_data;
    JboValue jargs[JBO_FFI_MAX_ARGS];
    for (size_t i = 0; i < cb->nargs && i < JBO_FFI_MAX_ARGS; ++i) {
        JboValue v = jbo_val_void();
        v.kind = cb->arg_types[i];
        switch (cb->arg_types[i]) {
        case JBO_VAL_I8:   v.as.i8  = *(int8_t *)args[i]; break;
        case JBO_VAL_U8:   v.as.u8  = *(uint8_t *)args[i]; break;
        case JBO_VAL_I16:  v.as.i16 = *(int16_t *)args[i]; break;
        case JBO_VAL_U16:  v.as.u16 = *(uint16_t *)args[i]; break;
        case JBO_VAL_I32:  v.as.i32 = *(int32_t *)args[i]; break;
        case JBO_VAL_U32:  v.as.u32 = *(uint32_t *)args[i]; break;
        case JBO_VAL_I64:  v.as.i64 = *(int64_t *)args[i]; break;
        case JBO_VAL_U64:  v.as.u64 = *(uint64_t *)args[i]; break;
        case JBO_VAL_F32:  v.as.f32 = *(float *)args[i]; break;
        case JBO_VAL_F64:  v.as.f64 = *(double *)args[i]; break;
        case JBO_VAL_BOOL: v.as.b   = (*(int32_t *)args[i]) != 0; break;
        case JBO_VAL_STR:
            v.as.str = *(const char **)args[i];
            v.from_c = 1;
            v.gc_enabled = 0;
            break;
        case JBO_VAL_PTR:
            v.as.ptr = *(void **)args[i];
            v.from_c = 1;
            v.gc_enabled = 0;
            break;
        default: break;
        }
        jargs[i] = v;
    }
    JboValue out = cb->fn ? cb->fn(cb->nargs, jargs, cb->user_ctx) : jbo_val_void();
    if (!ret) return;
    switch (cb->ret_type) {
    case JBO_VAL_VOID: break;
    case JBO_VAL_I8:   *(ffi_sarg *)ret = (ffi_sarg)out.as.i8; break;
    case JBO_VAL_U8:   *(ffi_arg *)ret  = (ffi_arg)out.as.u8; break;
    case JBO_VAL_I16:  *(ffi_sarg *)ret = (ffi_sarg)out.as.i16; break;
    case JBO_VAL_U16:  *(ffi_arg *)ret  = (ffi_arg)out.as.u16; break;
    case JBO_VAL_I32:  *(ffi_sarg *)ret = (ffi_sarg)((out.kind == JBO_VAL_F64) ? (int32_t)out.as.f64 : out.as.i32); break;
    case JBO_VAL_U32:  *(ffi_arg *)ret  = (ffi_arg)out.as.u32; break;
    case JBO_VAL_I64:  *(ffi_sarg *)ret = (ffi_sarg)out.as.i64; break;
    case JBO_VAL_U64:  *(ffi_arg *)ret  = (ffi_arg)out.as.u64; break;
    case JBO_VAL_F32:  *(float *)ret    = out.as.f32; break;
    case JBO_VAL_F64:  *(double *)ret   = jbo_val_to_double(out); break;
    case JBO_VAL_BOOL: *(ffi_sarg *)ret = jbo_val_is_truthy(out) ? 1 : 0; break;
    case JBO_VAL_STR:  *(const char **)ret = out.as.str; break;
    case JBO_VAL_PTR:  *(void **)ret    = out.as.ptr; break;
    default: break;
    }
}
#endif

#ifdef __EMSCRIPTEN__
extern void ffi_web_register_defaults(FfiContext *ctx);
#endif

FfiContext *ffi_ctx_create(void) {
    FfiContext *ctx = (FfiContext *)calloc(1, sizeof *ctx);
    if (ctx) {
        ctx->next_cb_id = 1;
#ifdef __EMSCRIPTEN__
        ffi_web_register_defaults(ctx);
#endif
    }
    return ctx;
}

void ffi_ctx_destroy(FfiContext *ctx) {
    if (!ctx) return;
#ifdef JBOCC_HAS_LIBFFI
    for (int i = 0; i < JBO_FFI_MAX_CALLBACKS; ++i) {
        if (ctx->callbacks[i].used && ctx->callbacks[i].closure) {
            ffi_closure_free(ctx->callbacks[i].closure);
            ctx->callbacks[i].closure = NULL;
        }
    }
#endif
    for (int i = 0; i < JBO_FFI_MAX_LIBS; ++i) {
        if (ctx->libs[i].used && !ctx->libs[i].is_static && ctx->libs[i].handle) {
#if defined(__EMSCRIPTEN__)
            /* static only */
#elif !defined(_WIN32)
            dlclose(ctx->libs[i].handle);
#else
            FreeLibrary((HMODULE)ctx->libs[i].handle);
#endif
            ctx->libs[i].handle = NULL;
        }
    }
    free(ctx);
}

const char *ffi_last_error(const FfiContext *ctx) {
    return ctx ? ctx->last_error : "null FFI context";
}

int ffi_has_libffi(void) {
#ifdef JBOCC_HAS_LIBFFI
    return 1;
#else
    return 0;
#endif
}

static FfiLib *find_lib(FfiContext *ctx, const char *alias) {
    if (!ctx || !alias) return NULL;
    for (int i = 0; i < JBO_FFI_MAX_LIBS; ++i) {
        if (ctx->libs[i].used && !strcmp(ctx->libs[i].alias, alias))
            return &ctx->libs[i];
    }
    return NULL;
}

int ffi_register_static_lib(FfiContext *ctx, const char *alias) {
    if (!ctx || !alias || !alias[0]) {
        ffi_set_error(ctx, "invalid static library alias");
        return 0;
    }
    if (find_lib(ctx, alias)) return 1;
    FfiLib *slot = NULL;
    for (int i = 0; i < JBO_FFI_MAX_LIBS; ++i) {
        if (!ctx->libs[i].used) { slot = &ctx->libs[i]; break; }
    }
    if (!slot) {
        ffi_set_error(ctx, "FFI library table full (max %d)", JBO_FFI_MAX_LIBS);
        return 0;
    }
    snprintf(slot->alias, sizeof slot->alias, "%s", alias);
    snprintf(slot->path, sizeof slot->path, "static:%s", alias);
    slot->handle = NULL;
    slot->is_static = 1;
    slot->used = 1;
    ctx->last_error[0] = 0;
    return 1;
}

static int ffi_streq_ci(const char *a, const char *b);

static FfiStaticFunc *find_static_func(FfiContext *ctx, const char *lib_alias, const char *sym_name) {
    if (!ctx || !lib_alias || !sym_name) return NULL;
    for (int i = 0; i < JBO_FFI_MAX_STATIC_FUNCS; ++i) {
        if (ctx->static_funcs[i].used &&
            !strcmp(ctx->static_funcs[i].lib_alias, lib_alias) &&
            !strcmp(ctx->static_funcs[i].sym_name, sym_name))
            return &ctx->static_funcs[i];
    }
    for (int i = 0; i < JBO_FFI_MAX_STATIC_FUNCS; ++i) {
        if (ctx->static_funcs[i].used &&
            ffi_streq_ci(ctx->static_funcs[i].lib_alias, lib_alias) &&
            ffi_streq_ci(ctx->static_funcs[i].sym_name, sym_name))
            return &ctx->static_funcs[i];
    }
    return NULL;
}

int ffi_register_static_func(FfiContext *ctx,
                             const char *lib_alias,
                             const char *sym_name,
                             JboFfiStaticFn fn,
                             void *user_ctx) {
    if (!ctx || !lib_alias || !lib_alias[0] || !sym_name || !sym_name[0] || !fn) {
        ffi_set_error(ctx, "invalid static FFI function registration");
        return 0;
    }
    if (!ffi_register_static_lib(ctx, lib_alias)) return 0;
    FfiStaticFunc *slot = find_static_func(ctx, lib_alias, sym_name);
    if (!slot) {
        for (int i = 0; i < JBO_FFI_MAX_STATIC_FUNCS; ++i) {
            if (!ctx->static_funcs[i].used) { slot = &ctx->static_funcs[i]; break; }
        }
    }
    if (!slot) {
        ffi_set_error(ctx, "static FFI function table full (max %d)", JBO_FFI_MAX_STATIC_FUNCS);
        return 0;
    }
    snprintf(slot->lib_alias, sizeof slot->lib_alias, "%s", lib_alias);
    snprintf(slot->sym_name, sizeof slot->sym_name, "%s", sym_name);
    slot->fn = fn;
    slot->user_ctx = user_ctx;
    slot->used = 1;
    ctx->last_error[0] = 0;
    return 1;
}

int ffi_load_lib(FfiContext *ctx, const char *alias, const char *path) {
    if (!ctx || !alias || !alias[0] || !path || !path[0]) {
        ffi_set_error(ctx, "invalid library alias or path");
        return 0;
    }
    FfiLib *existing = find_lib(ctx, alias);
    if (existing) {
        if (existing->is_static) { ctx->last_error[0] = 0; return 1; }
        ffi_set_error(ctx, "library alias already loaded: %s", alias);
        return 0;
    }
#ifdef __EMSCRIPTEN__
    (void)path;
    return ffi_register_static_lib(ctx, alias);
#else
    FfiLib *slot = NULL;
    for (int i = 0; i < JBO_FFI_MAX_LIBS; ++i) {
        if (!ctx->libs[i].used) { slot = &ctx->libs[i]; break; }
    }
    if (!slot) {
        ffi_set_error(ctx, "FFI library table full (max %d)", JBO_FFI_MAX_LIBS);
        return 0;
    }
#ifndef _WIN32
    dlerror();
    void *h = dlopen(path, RTLD_LAZY | RTLD_LOCAL);
    if (!h) {
        const char *err = dlerror();
        ffi_set_error(ctx, "dlopen failed for '%s': %s", path, err ? err : "unknown error");
        return 0;
    }
#else
    HMODULE h = LoadLibraryA(path);
    if (!h) {
        ffi_set_error(ctx, "LoadLibrary failed for '%s'", path);
        return 0;
    }
#endif
    snprintf(slot->alias, sizeof slot->alias, "%s", alias);
    snprintf(slot->path, sizeof slot->path, "%s", path);
    slot->handle = (void *)h;
    slot->is_static = 0;
    slot->used = 1;
    ctx->last_error[0] = 0;
    return 1;
#endif
}

int ffi_unload_lib(FfiContext *ctx, const char *alias) {
    FfiLib *lib = find_lib(ctx, alias);
    if (!lib) {
        ffi_set_error(ctx, "library alias not found: %s", alias ? alias : "(null)");
        return 0;
    }
    if (!lib->is_static && lib->handle) {
#if defined(__EMSCRIPTEN__)
        /* no-op */
#elif !defined(_WIN32)
        dlclose(lib->handle);
#else
        FreeLibrary((HMODULE)lib->handle);
#endif
    }
    memset(lib, 0, sizeof *lib);
    return 1;
}

void *ffi_find_symbol(FfiContext *ctx, const char *lib_alias, const char *sym_name) {
    if (!ctx || !sym_name || !sym_name[0]) {
        ffi_set_error(ctx, "invalid symbol name");
        return NULL;
    }
    FfiLib *lib = find_lib(ctx, lib_alias);
    if (!lib) {
        ffi_set_error(ctx, "unknown library alias '%s' resolving '%s'",
                      lib_alias ? lib_alias : "(null)", sym_name);
        return NULL;
    }
    if (lib->is_static) {
        FfiStaticFunc *sf = find_static_func(ctx, lib_alias, sym_name);
        if (!sf) {
            ffi_set_error(ctx, "static FFI symbol '%s' not registered in '%s'", sym_name, lib_alias);
            return NULL;
        }
        return (void *)(uintptr_t)sf->fn;
    }
#if defined(__EMSCRIPTEN__)
    ffi_set_error(ctx, "dynamic symbol lookup unavailable on Emscripten for '%s'", sym_name);
    return NULL;
#elif !defined(_WIN32)
    dlerror();
    void *sym = dlsym(lib->handle, sym_name);
    const char *err = dlerror();
    if (err) {
        ffi_set_error(ctx, "dlsym failed for '%s' in '%s': %s", sym_name, lib->path, err);
        return NULL;
    }
    return sym;
#else
    void *sym = (void *)GetProcAddress((HMODULE)lib->handle, sym_name);
    if (!sym) {
        ffi_set_error(ctx, "GetProcAddress failed for '%s' in '%s'", sym_name, lib->path);
        return NULL;
    }
    return sym;
#endif
}

int ffi_define_struct(FfiContext *ctx, const char *name,
                      size_t nfields, const JboValueKind *field_types,
                      const char *const *field_names) {
    if (!ctx || !name || !name[0] || nfields == 0 || nfields > JBO_FFI_MAX_FIELDS || !field_types) {
        ffi_set_error(ctx, "invalid struct definition for '%s'", name ? name : "(null)");
        return -1;
    }
    int existing = ffi_find_struct(ctx, name);
    if (existing >= 0) return existing;
    int slot_idx = -1;
    for (int i = 0; i < JBO_FFI_MAX_STRUCTS; ++i) {
        if (!ctx->structs[i].used) { slot_idx = i; break; }
    }
    if (slot_idx < 0) {
        ffi_set_error(ctx, "FFI struct table full (max %d)", JBO_FFI_MAX_STRUCTS);
        return -1;
    }
    FfiStruct *st = &ctx->structs[slot_idx];
    memset(st, 0, sizeof *st);
    snprintf(st->name, sizeof st->name, "%s", name);
    st->nfields = nfields;
    size_t offset = 0;
    size_t max_align = 1;
    for (size_t i = 0; i < nfields; ++i) {
        st->field_types[i] = field_types[i];
        if (field_names && field_names[i])
            snprintf(st->field_names[i], sizeof st->field_names[i], "%s", field_names[i]);
        size_t sz = scalar_size(field_types[i]);
        if (sz == 0) sz = sizeof(void *);
        size_t al = sz > sizeof(void *) ? sizeof(void *) : sz;
        if (al > max_align) max_align = al;
        if (offset % al != 0) offset += al - (offset % al);
        st->field_offsets[i] = offset;
        offset += sz;
#ifdef JBOCC_HAS_LIBFFI
        st->ffi_elems[i] = kind_to_ffi_type(ctx, field_types[i], -1);
        if (!st->ffi_elems[i]) {
            ffi_set_error(ctx, "unsupported field type in struct '%s'", name);
            return -1;
        }
#endif
    }
    if (offset % max_align != 0) offset += max_align - (offset % max_align);
    st->size = offset;
    st->align = max_align;
#ifdef JBOCC_HAS_LIBFFI
    st->ffi_elems[nfields] = NULL;
    st->ffi_st.size = 0;
    st->ffi_st.alignment = 0;
    st->ffi_st.type = FFI_TYPE_STRUCT;
    st->ffi_st.elements = st->ffi_elems;
#endif
    st->used = 1;
    return slot_idx;
}

int ffi_find_struct(const FfiContext *ctx, const char *name) {
    if (!ctx || !name) return -1;
    for (int i = 0; i < JBO_FFI_MAX_STRUCTS; ++i) {
        if (ctx->structs[i].used && !strcmp(ctx->structs[i].name, name))
            return i;
    }
    return -1;
}

size_t ffi_struct_size(const FfiContext *ctx, int struct_id) {
    if (!ctx || struct_id < 0 || struct_id >= JBO_FFI_MAX_STRUCTS || !ctx->structs[struct_id].used)
        return 0;
    return ctx->structs[struct_id].size;
}

size_t ffi_struct_field_offset(const FfiContext *ctx, int struct_id, size_t field_idx) {
    if (!ctx || struct_id < 0 || struct_id >= JBO_FFI_MAX_STRUCTS || !ctx->structs[struct_id].used)
        return 0;
    if (field_idx >= ctx->structs[struct_id].nfields) return 0;
    return ctx->structs[struct_id].field_offsets[field_idx];
}

int ffi_bind_func(FfiContext *ctx,
                  const char *alias,
                  const char *lib_alias,
                  const char *sym_name,
                  JboValueKind ret_type,
                  int ret_struct_id,
                  size_t nargs,
                  const JboValueKind *arg_types,
                  const int *arg_struct_ids,
                  int is_variadic) {
    if (!ctx || !alias || !alias[0] || !lib_alias || !sym_name || nargs > JBO_FFI_MAX_ARGS) {
        ffi_set_error(ctx, "invalid FFI function binding for '%s'", alias ? alias : "(null)");
        return 0;
    }
    FfiStaticFunc *sf = find_static_func(ctx, lib_alias, sym_name);
    void *sym = sf ? (void *)(uintptr_t)sf->fn : ffi_find_symbol(ctx, lib_alias, sym_name);
    if (!sf && !sym) return 0;

    FfiFunc *fn = NULL;
    for (int i = 0; i < JBO_FFI_MAX_FUNCS; ++i) {
        if (ctx->funcs[i].used && !strcmp(ctx->funcs[i].alias, alias)) {
            fn = &ctx->funcs[i];
            break;
        }
    }
    if (!fn) {
        for (int i = 0; i < JBO_FFI_MAX_FUNCS; ++i) {
            if (!ctx->funcs[i].used) { fn = &ctx->funcs[i]; break; }
        }
    }
    if (!fn) {
        ffi_set_error(ctx, "FFI function table full (max %d)", JBO_FFI_MAX_FUNCS);
        return 0;
    }
    memset(fn, 0, sizeof *fn);
    snprintf(fn->alias, sizeof fn->alias, "%s", alias);
    snprintf(fn->lib_alias, sizeof fn->lib_alias, "%s", lib_alias);
    snprintf(fn->sym_name, sizeof fn->sym_name, "%s", sym_name);
    fn->sym = sym;
    fn->static_fn = sf ? sf->fn : NULL;
    fn->static_user_ctx = sf ? sf->user_ctx : NULL;
    fn->ret_type = ret_type;
    fn->ret_struct_id = ret_struct_id;
    fn->nargs = nargs;
    fn->is_variadic = is_variadic;
    for (size_t i = 0; i < nargs; ++i) {
        fn->arg_types[i] = arg_types[i];
        fn->arg_struct_ids[i] = arg_struct_ids ? arg_struct_ids[i] : -1;
    }
#ifdef JBOCC_HAS_LIBFFI
    if (!sf && !is_variadic) {
        ffi_type *rt = kind_to_ffi_type(ctx, ret_type, ret_struct_id);
        if (!rt) {
            ffi_set_error(ctx, "unsupported return type for '%s'", alias);
            return 0;
        }
        for (size_t i = 0; i < nargs; ++i) {
            fn->ffi_args[i] = kind_to_ffi_type(ctx, arg_types[i], fn->arg_struct_ids[i]);
            if (!fn->ffi_args[i]) {
                ffi_set_error(ctx, "unsupported argument %zu type for '%s'", i, alias);
                return 0;
            }
        }
        if (ffi_prep_cif(&fn->cif, FFI_DEFAULT_ABI, (unsigned)nargs, rt, fn->ffi_args) != FFI_OK) {
            ffi_set_error(ctx, "ffi_prep_cif failed for '%s'", alias);
            return 0;
        }
        fn->cif_ready = 1;
    }
#endif
    fn->used = 1;
    ctx->last_error[0] = 0;
    return 1;
}

static int ffi_streq_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        ++a; ++b;
    }
    return *a == *b;
}

static FfiFunc *find_func(const FfiContext *ctx, const char *alias) {
    if (!ctx || !alias) return NULL;
    for (int i = 0; i < JBO_FFI_MAX_FUNCS; ++i) {
        if (ctx->funcs[i].used && !strcmp(ctx->funcs[i].alias, alias))
            return (FfiFunc *)&ctx->funcs[i];
    }
    for (int i = 0; i < JBO_FFI_MAX_FUNCS; ++i) {
        if (ctx->funcs[i].used && ffi_streq_ci(ctx->funcs[i].alias, alias))
            return (FfiFunc *)&ctx->funcs[i];
    }
    return NULL;
}

int ffi_has_func(const FfiContext *ctx, const char *alias) {
    return find_func(ctx, alias) != NULL;
}

int ffi_call_func(FfiContext *ctx,
                  const char *alias,
                  size_t nargs,
                  const JboValue *args,
                  JboValue *out_ret) {
    if (!ctx || !alias) {
        ffi_set_error(ctx, "invalid FFI call");
        return 0;
    }
    FfiFunc *fn = find_func(ctx, alias);
    if (!fn) {
        ffi_set_error(ctx, "unbound FFI function '%s'", alias);
        return 0;
    }
    if (fn->static_fn) {
        if ((!fn->is_variadic && nargs != fn->nargs) || (fn->is_variadic && nargs < fn->nargs) || nargs > JBO_FFI_MAX_ARGS) {
            ffi_set_error(ctx, "arity mismatch calling '%s': expected %s%zu, got %zu",
                          alias, fn->is_variadic ? ">=" : "", fn->nargs, nargs);
            return 0;
        }
        JboValue rv = fn->static_fn(nargs, args, fn->static_user_ctx);
        if (out_ret) *out_ret = rv;
        ctx->last_error[0] = 0;
        return 1;
    }
#ifndef JBOCC_HAS_LIBFFI
    (void)nargs;
    (void)args;
    (void)out_ret;
    ffi_set_error(ctx, "jbocc was built without libffi support; install libffi-dev and rebuild to call '%s'", alias);
    return 0;
#else
    if ((!fn->is_variadic && nargs != fn->nargs) || (fn->is_variadic && nargs < fn->nargs) || nargs > JBO_FFI_MAX_ARGS) {
        ffi_set_error(ctx, "arity mismatch calling '%s': expected %s%zu, got %zu",
                      alias, fn->is_variadic ? ">=" : "", fn->nargs, nargs);
        return 0;
    }
    typedef union {
        int8_t i8; uint8_t u8; int16_t i16; uint16_t u16;
        int32_t i32; uint32_t u32; int64_t i64; uint64_t u64;
        float f32; double f64; const char *str; void *ptr;
    } ArgSlot;
    ArgSlot slots[JBO_FFI_MAX_ARGS];
    void *avalues[JBO_FFI_MAX_ARGS];
    ffi_type *vtypes[JBO_FFI_MAX_ARGS];
    memset(slots, 0, sizeof slots);

    for (size_t i = 0; i < nargs; ++i) {
        JboValueKind expected = (i < fn->nargs) ? fn->arg_types[i] : args[i].kind;
        int sid = (i < fn->nargs) ? fn->arg_struct_ids[i] : args[i].as.st.type_id;
        vtypes[i] = kind_to_ffi_type(ctx, expected, sid);
        if (!vtypes[i]) {
            ffi_set_error(ctx, "unsupported argument %zu type in call to '%s'", i, alias);
            return 0;
        }
        switch (expected) {
        case JBO_VAL_I8:   slots[i].i8  = (int8_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].i8; break;
        case JBO_VAL_U8:   slots[i].u8  = (uint8_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].u8; break;
        case JBO_VAL_I16:  slots[i].i16 = (int16_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].i16; break;
        case JBO_VAL_U16:  slots[i].u16 = (uint16_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].u16; break;
        case JBO_VAL_I32:  slots[i].i32 = (args[i].kind == JBO_VAL_I32) ? args[i].as.i32 : (int32_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].i32; break;
        case JBO_VAL_U32:  slots[i].u32 = (args[i].kind == JBO_VAL_U32) ? args[i].as.u32 : (uint32_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].u32; break;
        case JBO_VAL_I64:  slots[i].i64 = (args[i].kind == JBO_VAL_I64) ? args[i].as.i64 : (int64_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].i64; break;
        case JBO_VAL_U64:  slots[i].u64 = (args[i].kind == JBO_VAL_U64) ? args[i].as.u64 : (uint64_t)jbo_val_to_double(args[i]); avalues[i] = &slots[i].u64; break;
        case JBO_VAL_F32:  slots[i].f32 = (args[i].kind == JBO_VAL_F32) ? args[i].as.f32 : (float)jbo_val_to_double(args[i]); avalues[i] = &slots[i].f32; break;
        case JBO_VAL_F64:  slots[i].f64 = jbo_val_to_double(args[i]); avalues[i] = &slots[i].f64; break;
        case JBO_VAL_BOOL: slots[i].i32 = jbo_val_is_truthy(args[i]) ? 1 : 0; avalues[i] = &slots[i].i32; break;
        case JBO_VAL_STR:  slots[i].str = args[i].as.str; avalues[i] = &slots[i].str; break;
        case JBO_VAL_PTR:  slots[i].ptr = args[i].as.ptr; avalues[i] = &slots[i].ptr; break;
        case JBO_VAL_STRUCT: avalues[i] = args[i].as.st.data; break;
        default:
            ffi_set_error(ctx, "unsupported argument %zu kind in call to '%s'", i, alias);
            return 0;
        }
    }

    ffi_cif var_cif;
    ffi_cif *use_cif = &fn->cif;
    if (fn->is_variadic) {
        ffi_type *rt = kind_to_ffi_type(ctx, fn->ret_type, fn->ret_struct_id);
        if (ffi_prep_cif_var(&var_cif, FFI_DEFAULT_ABI, (unsigned)fn->nargs, (unsigned)nargs, rt, vtypes) != FFI_OK) {
            ffi_set_error(ctx, "ffi_prep_cif_var failed for '%s'", alias);
            return 0;
        }
        use_cif = &var_cif;
    }

    void *rptr = NULL;
    ffi_arg r_u = 0;
    ffi_sarg r_s = 0;
    float r_f32 = 0.0f;
    double r_f64 = 0.0;
    void *r_p = NULL;
    void *r_struct = NULL;

    switch (fn->ret_type) {
    case JBO_VAL_VOID: rptr = NULL; break;
    case JBO_VAL_I8: case JBO_VAL_I16: case JBO_VAL_I32: case JBO_VAL_I64: case JBO_VAL_BOOL: rptr = &r_s; break;
    case JBO_VAL_U8: case JBO_VAL_U16: case JBO_VAL_U32: case JBO_VAL_U64: rptr = &r_u; break;
    case JBO_VAL_F32: rptr = &r_f32; break;
    case JBO_VAL_F64: rptr = &r_f64; break;
    case JBO_VAL_STR: case JBO_VAL_PTR: rptr = &r_p; break;
    case JBO_VAL_STRUCT: {
        size_t sz = ffi_struct_size(ctx, fn->ret_struct_id);
        r_struct = calloc(1, sz ? sz : 1);
        if (!r_struct) { ffi_set_error(ctx, "OOM allocating struct return buffer"); return 0; }
        rptr = r_struct;
        break;
    }
    default: break;
    }

    ffi_call(use_cif, FFI_FN(fn->sym), rptr, avalues);

    if (out_ret) {
        JboValue rv = jbo_val_void();
        rv.kind = fn->ret_type;
        rv.from_c = 1;
        rv.gc_enabled = 0;
        switch (fn->ret_type) {
        case JBO_VAL_VOID: break;
        case JBO_VAL_I8:   rv.as.i8  = (int8_t)r_s; break;
        case JBO_VAL_I16:  rv.as.i16 = (int16_t)r_s; break;
        case JBO_VAL_I32:  rv.as.i32 = (int32_t)r_s; break;
        case JBO_VAL_I64:  rv.as.i64 = (int64_t)r_s; break;
        case JBO_VAL_U8:   rv.as.u8  = (uint8_t)r_u; break;
        case JBO_VAL_U16:  rv.as.u16 = (uint16_t)r_u; break;
        case JBO_VAL_U32:  rv.as.u32 = (uint32_t)r_u; break;
        case JBO_VAL_U64:  rv.as.u64 = (uint64_t)r_u; break;
        case JBO_VAL_F32:  rv.as.f32 = r_f32; break;
        case JBO_VAL_F64:  rv.as.f64 = r_f64; break;
        case JBO_VAL_BOOL: rv.as.b   = r_s != 0; break;
        case JBO_VAL_STR:  rv.as.str = (const char *)r_p; break;
        case JBO_VAL_PTR:  rv.as.ptr = r_p; break;
        case JBO_VAL_STRUCT:
            rv.as.st.data = r_struct;
            rv.as.st.size = ffi_struct_size(ctx, fn->ret_struct_id);
            rv.as.st.type_id = fn->ret_struct_id;
            rv.owned = 1;
            r_struct = NULL;
            break;
        default: break;
        }
        *out_ret = rv;
    }
    free(r_struct);
    ctx->last_error[0] = 0;
    return 1;
#endif
}

void *ffi_create_callback(FfiContext *ctx,
                          JboValueKind ret_type,
                          size_t nargs,
                          const JboValueKind *arg_types,
                          JboFfiCallbackFn fn,
                          void *user_ctx,
                          int *out_cb_id) {
    if (!ctx || !fn || nargs > JBO_FFI_MAX_ARGS) {
        ffi_set_error(ctx, "invalid callback specification");
        return NULL;
    }
#ifndef JBOCC_HAS_LIBFFI
    (void)ret_type; (void)arg_types; (void)user_ctx; (void)out_cb_id;
    ffi_set_error(ctx, "jbocc was built without libffi support; callbacks require libffi-dev");
    return NULL;
#else
    FfiCallback *slot = NULL;
    for (int i = 0; i < JBO_FFI_MAX_CALLBACKS; ++i) {
        if (!ctx->callbacks[i].used) { slot = &ctx->callbacks[i]; break; }
    }
    if (!slot) {
        ffi_set_error(ctx, "callback registry full (max %d)", JBO_FFI_MAX_CALLBACKS);
        return NULL;
    }
    memset(slot, 0, sizeof *slot);
    slot->ret_type = ret_type;
    slot->nargs = nargs;
    slot->fn = fn;
    slot->user_ctx = user_ctx;
    ffi_type *rt = kind_to_ffi_type(ctx, ret_type, -1);
    if (!rt) {
        ffi_set_error(ctx, "unsupported callback return type");
        return NULL;
    }
    for (size_t i = 0; i < nargs; ++i) {
        slot->arg_types[i] = arg_types[i];
        slot->ffi_args[i] = kind_to_ffi_type(ctx, arg_types[i], -1);
        if (!slot->ffi_args[i]) {
            ffi_set_error(ctx, "unsupported callback argument %zu type", i);
            return NULL;
        }
    }
    if (ffi_prep_cif(&slot->cif, FFI_DEFAULT_ABI, (unsigned)nargs, rt, slot->ffi_args) != FFI_OK) {
        ffi_set_error(ctx, "ffi_prep_cif failed for callback");
        return NULL;
    }
    void *code_ptr = NULL;
    slot->closure = (ffi_closure *)ffi_closure_alloc(sizeof(ffi_closure), &code_ptr);
    if (!slot->closure) {
        ffi_set_error(ctx, "ffi_closure_alloc failed");
        return NULL;
    }
    if (ffi_prep_closure_loc(slot->closure, &slot->cif, ffi_closure_trampoline, slot, code_ptr) != FFI_OK) {
        ffi_closure_free(slot->closure);
        slot->closure = NULL;
        ffi_set_error(ctx, "ffi_prep_closure_loc failed");
        return NULL;
    }
    slot->id = ctx->next_cb_id++;
    slot->code_ptr = code_ptr;
    slot->used = 1;
    if (out_cb_id) *out_cb_id = slot->id;
    return code_ptr;
#endif
}

int ffi_free_callback(FfiContext *ctx, int cb_id) {
    if (!ctx || cb_id <= 0) return 0;
    for (int i = 0; i < JBO_FFI_MAX_CALLBACKS; ++i) {
        if (ctx->callbacks[i].used && ctx->callbacks[i].id == cb_id) {
#ifdef JBOCC_HAS_LIBFFI
            if (ctx->callbacks[i].closure)
                ffi_closure_free(ctx->callbacks[i].closure);
#endif
            memset(&ctx->callbacks[i], 0, sizeof ctx->callbacks[i]);
            return 1;
        }
    }
    return 0;
}

void *ffi_alloc_buffer(size_t size) { return calloc(1, size ? size : 1); }
void ffi_free_buffer(void *buf) { free(buf); }

int ffi_write_ptr(void *buf, size_t offset, void *val) {
    if (!buf) return 0;
    memcpy((char *)buf + offset, &val, sizeof val);
    return 1;
}

int ffi_read_ptr(const void *buf, size_t offset, void **out) {
    if (!buf || !out) return 0;
    memcpy(out, (const char *)buf + offset, sizeof *out);
    return 1;
}

int ffi_write_str(void *buf, size_t offset, const char *val) {
    return val && ffi_write_ptr(buf, offset, (void *)val);
}

int ffi_read_i32(const void *buf, size_t offset, int32_t *out) {
    if (!buf || !out) return 0;
    memcpy(out, (const unsigned char *)buf + offset, sizeof(*out));
    return 1;
}

int ffi_write_i32(void *buf, size_t offset, int32_t val) {
    if (!buf) return 0;
    memcpy((unsigned char *)buf + offset, &val, sizeof(val));
    return 1;
}

int ffi_read_f32(const void *buf, size_t offset, float *out) {
    if (!buf || !out) return 0;
    memcpy(out, (const unsigned char *)buf + offset, sizeof(*out));
    return 1;
}

int ffi_write_f32(void *buf, size_t offset, float val) {
    if (!buf) return 0;
    memcpy((unsigned char *)buf + offset, &val, sizeof(val));
    return 1;
}

int ffi_read_f64(const void *buf, size_t offset, double *out) {
    if (!buf || !out) return 0;
    memcpy(out, (const unsigned char *)buf + offset, sizeof(*out));
    return 1;
}

int ffi_write_f64(void *buf, size_t offset, double val) {
    if (!buf) return 0;
    memcpy((unsigned char *)buf + offset, &val, sizeof(val));
    return 1;
}

int ffi_handle_store(FfiContext *ctx, JboValue val) {
    if (!ctx) return -1;
    for (int i = 0; i < JBO_FFI_MAX_HANDLES; ++i) {
        if (!ctx->handle_used[i]) {
            ctx->handle_used[i] = 1;
            ctx->handles[i] = val;
            return i + 1;
        }
    }
    return -1;
}

int ffi_handle_get(const FfiContext *ctx, int handle_id, JboValue *out_val) {
    if (!ctx || handle_id <= 0 || handle_id > JBO_FFI_MAX_HANDLES) return 0;
    if (!ctx->handle_used[handle_id - 1]) return 0;
    if (out_val) *out_val = ctx->handles[handle_id - 1];
    return 1;
}

void ffi_handle_release(FfiContext *ctx, int handle_id) {
    if (!ctx || handle_id <= 0 || handle_id > JBO_FFI_MAX_HANDLES) return;
    int idx = handle_id - 1;
    if (ctx->handle_used[idx] && ctx->handles[idx].owned && ctx->handles[idx].kind == JBO_VAL_STRUCT)
        free(ctx->handles[idx].as.st.data);
    ctx->handle_used[idx] = 0;
    memset(&ctx->handles[idx], 0, sizeof ctx->handles[idx]);
}

int ffi_parse_type(const char *name, JboValueKind *out_kind) {
    if (!name || !out_kind) return 0;
    while (isspace((unsigned char)*name)) ++name;
    if (!strcmp(name, "void") || !strcmp(name, "noda"))   { *out_kind = JBO_VAL_VOID; return 1; }
    if (!strcmp(name, "i8"))                              { *out_kind = JBO_VAL_I8; return 1; }
    if (!strcmp(name, "u8"))                              { *out_kind = JBO_VAL_U8; return 1; }
    if (!strcmp(name, "i16"))                             { *out_kind = JBO_VAL_I16; return 1; }
    if (!strcmp(name, "u16"))                             { *out_kind = JBO_VAL_U16; return 1; }
    if (!strcmp(name, "i32") || !strcmp(name, "int"))     { *out_kind = JBO_VAL_I32; return 1; }
    if (!strcmp(name, "u32"))                             { *out_kind = JBO_VAL_U32; return 1; }
    if (!strcmp(name, "i64") || !strcmp(name, "long"))    { *out_kind = JBO_VAL_I64; return 1; }
    if (!strcmp(name, "u64") || !strcmp(name, "size_t"))  { *out_kind = JBO_VAL_U64; return 1; }
    if (!strcmp(name, "f32") || !strcmp(name, "float"))   { *out_kind = JBO_VAL_F32; return 1; }
    if (!strcmp(name, "f64") || !strcmp(name, "double"))  { *out_kind = JBO_VAL_F64; return 1; }
    if (!strcmp(name, "bool") || !strcmp(name, "jetnu"))  { *out_kind = JBO_VAL_BOOL; return 1; }
    if (!strcmp(name, "str") || !strcmp(name, ".lerfu") || !strcmp(name, "lerfu")) { *out_kind = JBO_VAL_STR; return 1; }
    if (!strcmp(name, "ptr") || !strcmp(name, "void*"))   { *out_kind = JBO_VAL_PTR; return 1; }
    return 0;
}

const char *ffi_type_name(JboValueKind kind) {
    switch (kind) {
    case JBO_VAL_VOID:   return "void";
    case JBO_VAL_I8:     return "i8";
    case JBO_VAL_I16:    return "i16";
    case JBO_VAL_I32:    return "i32";
    case JBO_VAL_I64:    return "i64";
    case JBO_VAL_U8:     return "u8";
    case JBO_VAL_U16:    return "u16";
    case JBO_VAL_U32:    return "u32";
    case JBO_VAL_U64:    return "u64";
    case JBO_VAL_F32:    return "f32";
    case JBO_VAL_F64:    return "f64";
    case JBO_VAL_BOOL:   return "bool";
    case JBO_VAL_STR:    return "str";
    case JBO_VAL_PTR:    return "ptr";
    case JBO_VAL_STRUCT: return "struct";
    default:             return "unknown";
    }
}

/* Inline JBO FFI statement matcher (canonical Lojban tokens after lang mapping). */
int ffi_is_stmt(const char *line) {
    if (!line) return 0;
    if (!strncmp(line, "cpacu_sorcu", 11) && (!line[11] || isspace((unsigned char)line[11]))) return 1;
    if (!strncmp(line, "bartu_fancu", 11) && (!line[11] || isspace((unsigned char)line[11]))) return 1;
    if (!strncmp(line, "load-lib", 8) && (!line[8] || isspace((unsigned char)line[8]))) return 1;
    if (!strncmp(line, "extern-fn", 9) && (!line[9] || isspace((unsigned char)line[9]))) return 1;
    return 0;
}

const char *ffi_stmt(FfiContext *ctx, const char *line) {
    if (!ctx || !line) return "invalid FFI statement";
    char buf[512];
    snprintf(buf, sizeof buf, "%s", line);
    char *toks[64];
    int nt = 0;
    char *p = buf;
    while (*p && nt < 64) {
        while (isspace((unsigned char)*p)) ++p;
        if (!*p) break;
        if (*p == '"') {
            ++p;
            toks[nt++] = p;
            while (*p && *p != '"') ++p;
            if (*p == '"') *p++ = 0;
        } else {
            toks[nt++] = p;
            while (*p && !isspace((unsigned char)*p)) ++p;
            if (*p) *p++ = 0;
        }
    }
    if (nt == 0) return "empty FFI statement";
    if (!strcmp(toks[0], "load-lib") || !strcmp(toks[0], "cpacu_sorcu")) {
        if (nt < 3) return "usage: load-lib <alias> \"<path>\"";
        if (!ffi_load_lib(ctx, toks[1], toks[2])) return ffi_last_error(ctx);
        return NULL;
    }
    if (!strcmp(toks[0], "extern-fn") || !strcmp(toks[0], "bartu_fancu")) {
        /* extern-fn <lib> <sym> (<arg_type> ...) -> <ret_type> */
        if (nt < 5) return "usage: extern-fn <lib> <sym> [<arg_types>...] -> <ret_type>";
        const char *lib_alias = toks[1];
        const char *sym = toks[2];
        int arrow = -1;
        for (int i = 3; i < nt; ++i) {
            if (!strcmp(toks[i], "->") || !strcmp(toks[i], "jalge")) { arrow = i; break; }
        }
        if (arrow < 0 || arrow + 1 >= nt) return "extern-fn missing '-> <ret_type>'";
        JboValueKind ret_kind = JBO_VAL_VOID;
        if (!ffi_parse_type(toks[arrow + 1], &ret_kind)) return "unknown return type in extern-fn";
        JboValueKind arg_kinds[JBO_FFI_MAX_ARGS];
        size_t na = 0;
        for (int i = 3; i < arrow && na < JBO_FFI_MAX_ARGS; ++i) {
            if (!ffi_parse_type(toks[i], &arg_kinds[na])) return "unknown argument type in extern-fn";
            ++na;
        }
        if (!ffi_bind_func(ctx, sym, lib_alias, sym, ret_kind, -1, na, arg_kinds, NULL, 0))
            return ffi_last_error(ctx);
        return NULL;
    }
    return "unrecognized FFI statement";
}
