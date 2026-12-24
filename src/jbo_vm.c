#include "jbo_vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

const char *jbo_vm_run(const JboVmProgram *p, const JboVmLimits *lim, FfiContext *ffi, JboValue *out) {
    if (!p || p->entry >= p->nfuncs) return "invalid program";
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

    for (size_t i = 0; i < p->nlibs; ++i) {
        if (!ffi || !ffi_load_lib(ffi, p->libs[i].alias, p->libs[i].path)) {
            snprintf(err_buf, sizeof err_buf, "cannot load library %s (%s)", p->libs[i].alias, ffi ? ffi_last_error(ffi) : "no FFI context");
            err = err_buf; goto done;
        }
    }
    for (size_t i = 0; i < p->nbinds; ++i) {
        const JboVmBind *b = &p->binds[i];
        JboValueKind k[8]; int ids[8] = {0};
        for (size_t j = 0; j < b->nargs && j < 8; ++j) k[j] = b->args[j];
        if (!ffi || !ffi_bind_func(ffi, b->alias, b->lib, b->symbol, b->ret, 0, b->nargs, k, ids, 0)) {
            snprintf(err_buf, sizeof err_buf, "cannot bind %s", b->symbol);
            err = err_buf; goto done;
        }
    }

    frames[0] = (Frame){p->entry, 0, 0};
    nframes = 1;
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
            size_t n = kind_size(k);
            if (!n || !a.as.ptr) FAIL("bad memory write");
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
        case VM_HALT: goto done;
        default: FAIL("unknown opcode");
        }
    }
done:
    if (!err && out) *out = result;
    free(stack); free(locals); free(globals); free(frames);
    return err;
}
