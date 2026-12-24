#ifndef _WIN32
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include "jbo_vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

enum { STACK_MAX = 1024, FRAME_LOCALS_MAX = 64, DEFAULT_DEPTH = 256 };

static char err_buf[256];

static int is_float(JboValue v) { return v.kind == JBO_VAL_F32 || v.kind == JBO_VAL_F64; }

static int64_t to_i64(JboValue v) {
    switch (v.kind) {
    case JBO_VAL_I8: return v.as.i8;   case JBO_VAL_I16: return v.as.i16;
    case JBO_VAL_I32: return v.as.i32; case JBO_VAL_I64: return v.as.i64;
    case JBO_VAL_U8: return v.as.u8;   case JBO_VAL_U16: return v.as.u16;
    case JBO_VAL_U32: return v.as.u32; case JBO_VAL_U64: return (int64_t)v.as.u64;
    case JBO_VAL_F32: return (int64_t)v.as.f32;
    case JBO_VAL_F64: return (int64_t)v.as.f64;
    case JBO_VAL_BOOL: return v.as.b;
    case JBO_VAL_PTR: return (int64_t)(intptr_t)v.as.ptr;
    default: return 0;
    }
}

static JboValue coerce(JboValue v, JboValueKind k) {
    if (v.kind == k) return v;
    JboValue r = jbo_val_void();
    r.kind = k;
    double d = jbo_val_to_double(v);
    int64_t i = to_i64(v);
    int f = is_float(v);
    switch (k) {
    case JBO_VAL_I8: r.as.i8 = (int8_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_I16: r.as.i16 = (int16_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_I32: r.as.i32 = (int32_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_I64: r.as.i64 = f ? (int64_t)d : i; break;
    case JBO_VAL_U8: r.as.u8 = (uint8_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_U16: r.as.u16 = (uint16_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_U32: r.as.u32 = (uint32_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_U64: r.as.u64 = (uint64_t)(f ? (int64_t)d : i); break;
    case JBO_VAL_F32: r.as.f32 = (float)d; break;
    case JBO_VAL_F64: r.as.f64 = d; break;
    case JBO_VAL_BOOL: r.as.b = f ? d != 0.0 : i != 0; break;
    case JBO_VAL_PTR: r.as.ptr = (void *)(intptr_t)i; break;
    default: return v;
    }
    return r;
}

static int truthy(JboValue v) { return is_float(v) ? jbo_val_to_double(v) != 0.0 : to_i64(v) != 0; }

static JboValue arith(int op, JboValue a, JboValue b, const char **err) {
    if (is_float(a) || is_float(b)) {
        double x = jbo_val_to_double(a), y = jbo_val_to_double(b);
        switch (op) {
        case VM_ADD: return jbo_val_f64(x + y);
        case VM_SUB: return jbo_val_f64(x - y);
        case VM_MUL: return jbo_val_f64(x * y);
        case VM_DIV: if (y == 0.0) { *err = "division by zero"; break; } return jbo_val_f64(x / y);
        case VM_EQ: return jbo_val_bool(x == y);  case VM_NE: return jbo_val_bool(x != y);
        case VM_LT: return jbo_val_bool(x < y);   case VM_LE: return jbo_val_bool(x <= y);
        case VM_GT: return jbo_val_bool(x > y);   case VM_GE: return jbo_val_bool(x >= y);
        default: *err = "invalid float operation";
        }
        return jbo_val_void();
    }
    int64_t x = to_i64(a), y = to_i64(b);
    switch (op) {
    case VM_ADD: return jbo_val_i64((int64_t)((uint64_t)x + (uint64_t)y));
    case VM_SUB: return jbo_val_i64((int64_t)((uint64_t)x - (uint64_t)y));
    case VM_MUL: return jbo_val_i64((int64_t)((uint64_t)x * (uint64_t)y));
    case VM_DIV: if (!y) { *err = "division by zero"; break; } return jbo_val_i64(y == -1 ? (int64_t)(0 - (uint64_t)x) : x / y);
    case VM_MOD: if (!y) { *err = "division by zero"; break; } return jbo_val_i64(y == -1 ? 0 : x % y);
    case VM_EQ: return jbo_val_bool(x == y);  case VM_NE: return jbo_val_bool(x != y);
    case VM_LT: return jbo_val_bool(x < y);   case VM_LE: return jbo_val_bool(x <= y);
    case VM_GT: return jbo_val_bool(x > y);   case VM_GE: return jbo_val_bool(x >= y);
    default: *err = "invalid operation";
    }
    return jbo_val_void();
}

typedef struct { size_t func, pc, base; } Frame; /* base = index of locals in `locals` */

static size_t kind_size(JboValueKind k) {
    switch (k) {
    case JBO_VAL_I8: case JBO_VAL_U8: return 1;
    case JBO_VAL_I16: case JBO_VAL_U16: return 2;
    case JBO_VAL_I32: case JBO_VAL_U32: case JBO_VAL_F32: return 4;
    case JBO_VAL_I64: case JBO_VAL_U64: case JBO_VAL_F64: return 8;
    case JBO_VAL_PTR: return sizeof(void *);
    default: return 0;
    }
}

typedef struct { const JboVmProgram *p; FfiContext *ffi; size_t fn; } VmCbCtx;

static const char *vm_exec(const JboVmProgram *p, const JboVmLimits *lim, FfiContext *ffi,
                           size_t entry, size_t nargs, const JboValue *args, JboValue *out);

static JboValue vm_cb_trampoline(size_t nargs, const JboValue *args, void *user_ctx) {
    VmCbCtx *ctx = (VmCbCtx *)user_ctx;
    JboValue ret = jbo_val_void();
    vm_exec(ctx->p, NULL, ctx->ffi, ctx->fn, nargs, args, &ret);
    return ret;
}

static int get_exe_dir(char *buf, size_t cap) {
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, buf, (DWORD)cap);
    if (!n || n >= cap) return 0;
#elif defined(__APPLE__)
    uint32_t sz = (uint32_t)cap;
    if (_NSGetExecutablePath(buf, &sz) != 0) return 0;
#else
    ssize_t n = readlink("/proc/self/exe", buf, cap - 1);
    if (n <= 0) return 0;
    buf[n] = 0;
#endif
    char *slash = strrchr(buf, '/');
#ifdef _WIN32
    char *bslash = strrchr(buf, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
#endif
    if (!slash) return 0;
    *slash = 0;
    return 1;
}

const char *jbo_vm_run(const JboVmProgram *p, const JboVmLimits *lim, FfiContext *ffi, JboValue *out) {
    if (!p || p->entry >= p->nfuncs) return "invalid program";
    char exe_dir[512];
    int has_exe_dir = get_exe_dir(exe_dir, sizeof exe_dir);
    for (size_t i = 0; i < p->nlibs; ++i) {
        const char *lpath = p->libs[i].path;
        char next_to_me[1024];
        if (has_exe_dir && lpath && lpath[0] != '/') {
            const char *base = strrchr(lpath, '/');
            base = base ? base + 1 : lpath;
            snprintf(next_to_me, sizeof next_to_me, "%s/%s", exe_dir, base);
            FILE *probe = fopen(next_to_me, "rb");
            if (probe) { fclose(probe); lpath = next_to_me; }
        }
        if (!ffi || !ffi_load_lib(ffi, p->libs[i].alias, lpath)) {
            snprintf(err_buf, sizeof err_buf, "cannot load library %s (%s)", p->libs[i].alias, ffi ? ffi_last_error(ffi) : "no FFI context");
            return err_buf;
        }
    }
    for (size_t i = 0; i < p->nstructs; ++i) {
        const JboVmStruct *st = &p->structs[i];
        if (!ffi || ffi_define_struct(ffi, st->name, st->nfields, st->field_types, st->field_names) < 0) {
            snprintf(err_buf, sizeof err_buf, "cannot define struct %s", st->name);
            return err_buf;
        }
    }
    for (size_t i = 0; i < p->nbinds; ++i) {
        const JboVmBind *b = &p->binds[i];
        JboValueKind k[8]; int ids[8] = {0};
        for (size_t j = 0; j < b->nargs && j < 8; ++j) { k[j] = b->args[j]; ids[j] = b->arg_struct_ids[j]; }
        if (!ffi || !ffi_bind_func(ffi, b->alias, b->lib, b->symbol, b->ret, b->ret_struct_id, b->nargs, k, ids, 0)) {
            snprintf(err_buf, sizeof err_buf, "cannot bind %s", b->symbol);
            return err_buf;
        }
    }
    return vm_exec(p, lim, ffi, p->entry, 0, NULL, out);
}

static const char *vm_exec(const JboVmProgram *p, const JboVmLimits *lim, FfiContext *ffi,
                           size_t entry, size_t nargs, const JboValue *args, JboValue *out) {
    if (!p || entry >= p->nfuncs) return "invalid program";
    uint32_t max_depth = lim && lim->max_depth ? lim->max_depth : DEFAULT_DEPTH;
    uint64_t fuel = lim ? lim->max_fuel : 0;
    int limited = fuel != 0;
    JboValue *stack = calloc(STACK_MAX, sizeof *stack);
    JboValue *locals = calloc((size_t)max_depth * FRAME_LOCALS_MAX, sizeof *locals);
    JboValue *globals = calloc(p->nglobals ? p->nglobals : 1, sizeof *globals);
    Frame *frames = calloc(max_depth, sizeof *frames);
    const char *err = NULL;
    size_t sp = 0, nframes = 0;
    if (!stack || !locals || !globals || !frames) { err = "out of memory"; goto done; }

    frames[0] = (Frame){entry, 0, 0};
    nframes = 1;
    for (size_t i = 0; i < nargs && i < FRAME_LOCALS_MAX; ++i) locals[i] = args[i];
    JboValue result = jbo_val_void();
#define FAIL(m) do { err = (m); goto done; } while (0)
#define PUSH(v) do { if (sp >= STACK_MAX) FAIL("stack overflow"); stack[sp++] = (v); } while (0)
#define POPV(var) do { if (!sp) FAIL("stack underflow"); (var) = stack[--sp]; } while (0)
    for (;;) {
        Frame *fr = &frames[nframes - 1];
        const JboVmFunc *fn = &p->funcs[fr->func];
        if (fr->pc >= fn->ncode) FAIL("fell off end of function");
        if (limited) { if (!fuel) FAIL("fuel exhausted"); --fuel; }
        JboVmInsn in = fn->code[fr->pc++];
        JboValue a, b;
        switch (in.op) {
        case VM_PUSH_CONST: if ((size_t)in.a >= p->nconsts) FAIL("bad constant"); PUSH(p->consts[in.a]); break;
        case VM_POP: POPV(a); break;
        case VM_DUP: POPV(a); PUSH(a); PUSH(a); break;
        case VM_LOAD: if ((size_t)in.a >= fn->nlocals) FAIL("bad local"); PUSH(locals[fr->base + in.a]); break;
        case VM_STORE: if ((size_t)in.a >= fn->nlocals) FAIL("bad local"); POPV(a); locals[fr->base + in.a] = a; break;
        case VM_LOAD_G: if ((size_t)in.a >= p->nglobals) FAIL("bad global"); PUSH(globals[in.a]); break;
        case VM_STORE_G: if ((size_t)in.a >= p->nglobals) FAIL("bad global"); POPV(a); globals[in.a] = a; break;
        case VM_ADD: case VM_SUB: case VM_MUL: case VM_DIV: case VM_MOD:
        case VM_EQ: case VM_NE: case VM_LT: case VM_LE: case VM_GT: case VM_GE: {
            const char *e = NULL;
            POPV(b); POPV(a);
            JboValue r = arith(in.op, a, b, &e);
            if (e) FAIL(e);
            PUSH(r);
            break;
        }
        case VM_NEG: POPV(a); PUSH(is_float(a) ? jbo_val_f64(-jbo_val_to_double(a)) : jbo_val_i64((int64_t)(0 - (uint64_t)to_i64(a)))); break;
        case VM_NOT: POPV(a); PUSH(jbo_val_bool(!truthy(a))); break;
        case VM_JMP: fr->pc = (size_t)in.a; break;
        case VM_JZ: POPV(a); if (!truthy(a)) fr->pc = (size_t)in.a; break;
        case VM_JNZ: POPV(a); if (truthy(a)) fr->pc = (size_t)in.a; break;
        case VM_CALL: {
            if ((size_t)in.a >= p->nfuncs) FAIL("bad function");
            const JboVmFunc *callee = &p->funcs[in.a];
            if (nframes >= max_depth) FAIL("call depth exceeded");
            if (callee->nlocals > FRAME_LOCALS_MAX || callee->nargs > callee->nlocals) FAIL("too many locals");
            if (sp < callee->nargs) FAIL("stack underflow");
            Frame *nf = &frames[nframes];
            nf->func = (size_t)in.a; nf->pc = 0; nf->base = (size_t)nframes * FRAME_LOCALS_MAX;
            memset(&locals[nf->base], 0, callee->nlocals * sizeof(JboValue));
            for (size_t i = callee->nargs; i > 0; --i) locals[nf->base + i - 1] = stack[--sp];
            ++nframes;
            break;
        }
        case VM_RET: {
            JboValue r = sp ? stack[--sp] : jbo_val_void();
            if (--nframes == 0) { result = r; goto done; }
            PUSH(r);
            break;
        }
        case VM_ALLOC: {
            POPV(a);
            void *buf = ffi_alloc_buffer((size_t)to_i64(a));
            if (!buf) FAIL("allocation failed");
            PUSH(jbo_val_c_ptr(buf));
            break;
        }
        case VM_FREE: POPV(a); ffi_free_buffer(a.as.ptr); break;
        case VM_MEM_READ: {
            JboValue off; JboValueKind k = (JboValueKind)in.a;
            POPV(off); POPV(a);
            size_t n = kind_size(k);
            if (!n || !a.as.ptr) FAIL("bad memory read");
            JboValue r = jbo_val_void(); r.kind = k;
            memcpy(&r.as, (unsigned char *)a.as.ptr + to_i64(off), n);
            PUSH(r);
            break;
        }
        case VM_MEM_WRITE: {
            JboValue off, val; JboValueKind k = (JboValueKind)in.a;
            POPV(val); POPV(off); POPV(a);
            if (!a.as.ptr) FAIL("bad memory write");
            if (k == JBO_VAL_STR) {
                if (val.kind != JBO_VAL_STR || !val.as.str) FAIL("bad string write");
                strcpy((char *)a.as.ptr + to_i64(off), val.as.str);
                break;
            }
            size_t n = kind_size(k);
            if (!n) FAIL("bad memory write");
            val = coerce(val, k);
            memcpy((unsigned char *)a.as.ptr + to_i64(off), &val.as, n);
            break;
        }
        case VM_FFI_CALL: {
            if ((size_t)in.a >= p->nbinds || !ffi) FAIL("bad FFI call");
            const JboVmBind *bd = &p->binds[in.a];
            JboValue args[8], ret = jbo_val_void();
            if (bd->nargs > 8 || sp < bd->nargs) FAIL("bad FFI arguments");
            for (size_t i = bd->nargs; i > 0; --i) args[i - 1] = coerce(stack[--sp], bd->args[i - 1]);
            if (!ffi_call_func(ffi, bd->alias, bd->nargs, args, &ret)) {
                snprintf(err_buf, sizeof err_buf, "FFI call %s failed: %s", bd->symbol, ffi_last_error(ffi));
                FAIL(err_buf);
            }
            if (bd->ret != JBO_VAL_VOID) PUSH(ret);
            break;
        }
        case VM_PRINT:
            POPV(a);
            if (a.kind == JBO_VAL_STR) printf("%s\n", a.as.str);
            else if (is_float(a)) printf("%g\n", jbo_val_to_double(a));
            else printf("%lld\n", (long long)to_i64(a));
            break;
        case VM_CALLBACK: {
            if ((size_t)in.a >= p->nfuncs || !ffi) FAIL("bad callback");
            const JboVmFunc *callee = &p->funcs[in.a];
            if (callee->nargs > 8) FAIL("too many callback args");
            JboValueKind cb_args[8];
            for (size_t j = 0; j < callee->nargs; ++j) cb_args[j] = JBO_VAL_I32;
            VmCbCtx *ctx = malloc(sizeof *ctx);
            if (!ctx) FAIL("out of memory");
            ctx->p = p; ctx->ffi = ffi; ctx->fn = (size_t)in.a;
            int cb_id = 0;
            void *cb = ffi_create_callback(ffi, JBO_VAL_I32, callee->nargs, cb_args, vm_cb_trampoline, ctx, &cb_id);
            if (!cb) { free(ctx); FAIL("cannot create callback"); }
            PUSH(jbo_val_c_ptr(cb));
            break;
        }
        case VM_HALT: goto done;
        default: FAIL("unknown opcode");
        }
    }
done:
    if (!err && out) *out = result;
    free(stack); free(locals); free(globals); free(frames);
    return err;
}

/* ---- Serialized image ---- */

typedef struct { unsigned char *d; size_t n, cap; int bad; } Wr;
static void w_bytes(Wr *w, const void *p, size_t n) {
    if (w->bad) return;
    if (w->n + n > w->cap) {
        size_t cap = w->cap ? w->cap * 2 : 256;
        while (cap < w->n + n) cap *= 2;
        unsigned char *d = realloc(w->d, cap);
        if (!d) { w->bad = 1; return; }
        w->d = d; w->cap = cap;
    }
    memcpy(w->d + w->n, p, n); w->n += n;
}
static void w_u32(Wr *w, uint32_t v) { unsigned char b[4] = {v, v >> 8, v >> 16, v >> 24}; w_bytes(w, b, 4); }
static void w_u64(Wr *w, uint64_t v) { w_u32(w, (uint32_t)v); w_u32(w, (uint32_t)(v >> 32)); }
static void w_str(Wr *w, const char *s) { size_t n = strlen(s); w_u32(w, (uint32_t)n); w_bytes(w, s, n); }

int jbo_vm_image_save(const JboVmProgram *p, unsigned char **out, size_t *out_len) {
    Wr w = {0};
    w_bytes(&w, "JBVM", 4); w_u32(&w, 1);
    w_u32(&w, (uint32_t)p->entry); w_u32(&w, (uint32_t)p->nglobals);
    w_u32(&w, (uint32_t)p->nconsts);
    for (size_t i = 0; i < p->nconsts; ++i) {
        JboValue v = p->consts[i];
        unsigned char k = (unsigned char)v.kind;
        if (v.kind == JBO_VAL_VOID || v.kind == JBO_VAL_STRUCT || (v.kind == JBO_VAL_PTR && v.as.ptr)) { free(w.d); return 0; }
        w_bytes(&w, &k, 1);
        if (v.kind == JBO_VAL_STR) w_str(&w, v.as.str);
        else w_u64(&w, v.as.u64);
    }
    w_u32(&w, (uint32_t)p->nlibs);
    for (size_t i = 0; i < p->nlibs; ++i) { w_str(&w, p->libs[i].alias); w_str(&w, p->libs[i].path); }
    w_u32(&w, (uint32_t)p->nbinds);
    for (size_t i = 0; i < p->nbinds; ++i) {
        const JboVmBind *b = &p->binds[i];
        if (b->nargs > 8) { free(w.d); return 0; }
        w_str(&w, b->alias); w_str(&w, b->lib); w_str(&w, b->symbol);
        w_u32(&w, (uint32_t)b->ret); w_u32(&w, (uint32_t)b->nargs);
        for (size_t j = 0; j < b->nargs; ++j) w_u32(&w, (uint32_t)b->args[j]);
    }
    w_u32(&w, (uint32_t)p->nfuncs);
    for (size_t i = 0; i < p->nfuncs; ++i) {
        const JboVmFunc *f = &p->funcs[i];
        w_u32(&w, (uint32_t)f->nargs); w_u32(&w, (uint32_t)f->nlocals); w_u32(&w, (uint32_t)f->ncode);
        for (size_t j = 0; j < f->ncode; ++j) { unsigned char o = f->code[j].op; w_bytes(&w, &o, 1); w_u32(&w, (uint32_t)f->code[j].a); }
    }
    if (w.bad) { free(w.d); return 0; }
    *out = w.d; *out_len = w.n;
    return 1;
}

struct JboVmImage {
    JboVmProgram prog;
    JboValue *consts; JboVmLib *libs; JboVmBind *binds; JboVmFunc *funcs;
    JboVmInsn **codes;
    char **strs; size_t nstrs, cap_strs;
};

typedef struct { const unsigned char *d; size_t n, pos; int bad; } Rd;
static uint32_t r_u32(Rd *r) {
    if (r->pos + 4 > r->n) { r->bad = 1; return 0; }
    const unsigned char *b = r->d + r->pos; r->pos += 4;
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}
static uint64_t r_u64(Rd *r) { uint64_t lo = r_u32(r); return lo | (uint64_t)r_u32(r) << 32; }
static const char *r_str(Rd *r, JboVmImage *img) {
    uint32_t n = r_u32(r);
    if (r->bad || r->pos + n > r->n) { r->bad = 1; return ""; }
    char *s = malloc((size_t)n + 1);
    if (!s) { r->bad = 1; return ""; }
    memcpy(s, r->d + r->pos, n); s[n] = 0; r->pos += n;
    if (img->nstrs == img->cap_strs) {
        size_t cap = img->cap_strs ? img->cap_strs * 2 : 16;
        char **ns = realloc(img->strs, cap * sizeof *ns);
        if (!ns) { free(s); r->bad = 1; return ""; }
        img->strs = ns; img->cap_strs = cap;
    }
    img->strs[img->nstrs++] = s;
    return s;
}

void jbo_vm_image_free(JboVmImage *img) {
    if (!img) return;
    for (size_t i = 0; i < img->nstrs; ++i) free(img->strs[i]);
    free(img->strs);
    if (img->codes) for (size_t i = 0; i < img->prog.nfuncs; ++i) free(img->codes[i]);
    free(img->codes); free(img->consts); free(img->libs); free(img->binds); free(img->funcs);
    free(img);
}

const JboVmProgram *jbo_vm_image_program(const JboVmImage *img) { return img ? &img->prog : NULL; }

JboVmImage *jbo_vm_image_load(const unsigned char *data, size_t len, const char **err) {
    static const char *bad_msg = "corrupt or unsupported program image";
    Rd r = {data, len, 0, 0};
    JboVmImage *img = calloc(1, sizeof *img);
    if (!img) { *err = "out of memory"; return NULL; }
    if (len < 8 || memcmp(data, "JBVM", 4)) goto bad;
    r.pos = 4;
    if (r_u32(&r) != 1) goto bad;
    img->prog.entry = r_u32(&r); img->prog.nglobals = r_u32(&r);
    uint32_t n = r_u32(&r);
    if (r.bad || n > len) goto bad;
    img->consts = calloc(n ? n : 1, sizeof *img->consts);
    if (!img->consts) goto bad;
    for (uint32_t i = 0; i < n; ++i) {
        if (r.pos >= r.n) goto bad;
        JboValueKind k = (JboValueKind)r.d[r.pos++];
        if (k > JBO_VAL_PTR) goto bad;
        JboValue v = jbo_val_void(); v.kind = k;
        if (k == JBO_VAL_STR) v.as.str = r_str(&r, img); else v.as.u64 = r_u64(&r);
        img->consts[i] = v;
    }
    img->prog.consts = img->consts; img->prog.nconsts = n;
    n = r_u32(&r); if (r.bad || n > len) goto bad;
    img->libs = calloc(n ? n : 1, sizeof *img->libs);
    if (!img->libs) goto bad;
    for (uint32_t i = 0; i < n; ++i) { img->libs[i].alias = r_str(&r, img); img->libs[i].path = r_str(&r, img); }
    img->prog.libs = img->libs; img->prog.nlibs = n;
    n = r_u32(&r); if (r.bad || n > len) goto bad;
    img->binds = calloc(n ? n : 1, sizeof *img->binds);
    if (!img->binds) goto bad;
    for (uint32_t i = 0; i < n; ++i) {
        JboVmBind *b = &img->binds[i];
        b->alias = r_str(&r, img); b->lib = r_str(&r, img); b->symbol = r_str(&r, img);
        b->ret = (JboValueKind)r_u32(&r); b->nargs = r_u32(&r);
        if (b->nargs > 8) goto bad;
        for (size_t j = 0; j < b->nargs; ++j) b->args[j] = (JboValueKind)r_u32(&r);
    }
    img->prog.binds = img->binds; img->prog.nbinds = n;
    n = r_u32(&r); if (r.bad || n > len) goto bad;
    img->funcs = calloc(n ? n : 1, sizeof *img->funcs);
    img->codes = calloc(n ? n : 1, sizeof *img->codes);
    if (!img->funcs || !img->codes) goto bad;
    img->prog.funcs = img->funcs; img->prog.nfuncs = n;
    for (uint32_t i = 0; i < n; ++i) {
        JboVmFunc *f = &img->funcs[i];
        f->nargs = r_u32(&r); f->nlocals = r_u32(&r); f->ncode = r_u32(&r);
        if (r.bad || f->ncode > len) goto bad;
        img->codes[i] = calloc(f->ncode ? f->ncode : 1, sizeof(JboVmInsn));
        if (!img->codes[i]) goto bad;
        for (size_t j = 0; j < f->ncode; ++j) {
            if (r.pos >= r.n) goto bad;
            img->codes[i][j].op = r.d[r.pos++];
            img->codes[i][j].a = (int32_t)r_u32(&r);
        }
        f->code = img->codes[i];
    }
    if (r.bad || r.pos != r.n) goto bad;
    return img;
bad:
    jbo_vm_image_free(img);
    *err = bad_msg;
    return NULL;
}
