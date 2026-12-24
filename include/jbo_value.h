#ifndef JBO_VALUE_H
#define JBO_VALUE_H

#include <stddef.h>
#include <stdint.h>

/*
 * Shared tagged runtime value representation used by both:
 *  - Ticket 0009: Runtime C FFI (include/ffi_runtime.h)
 *  - Ticket 0010: Embedded Scripting VM (include/jbo_script.h)
 *
 * Pure strict C11 with zero mandatory OS dependencies.
 */

typedef enum {
    JBO_VAL_VOID = 0,
    JBO_VAL_I8,
    JBO_VAL_I16,
    JBO_VAL_I32,
    JBO_VAL_I64,
    JBO_VAL_U8,
    JBO_VAL_U16,
    JBO_VAL_U32,
    JBO_VAL_U64,
    JBO_VAL_F32,
    JBO_VAL_F64,
    JBO_VAL_BOOL,
    JBO_VAL_STR,
    JBO_VAL_PTR,
    JBO_VAL_STRUCT
} JboValueKind;

typedef struct JboValue {
    JboValueKind kind;
    unsigned char from_c;      /* 1 if value/pointer originated in C code */
    unsigned char gc_enabled;  /* 0 for borrowed / C-owned handles */
    unsigned char owned;       /* 1 if caller/runtime owns heap buffer */
    unsigned char _pad;
    union {
        int8_t   i8;
        int16_t  i16;
        int32_t  i32;
        int64_t  i64;
        uint8_t  u8;
        uint16_t u16;
        uint32_t u32;
        uint64_t u64;
        float    f32;
        double   f64;
        int      b;
        const char *str;
        void    *ptr;
        struct {
            void  *data;
            size_t size;
            int    type_id;
        } st;
    } as;
} JboValue;

static inline JboValue jbo_val_void(void) {
    JboValue v;
    v.kind = JBO_VAL_VOID;
    v.from_c = 0; v.gc_enabled = 0; v.owned = 0; v._pad = 0;
    v.as.u64 = 0;
    return v;
}

static inline JboValue jbo_val_i32(int32_t x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_I32; v.as.i32 = x; return v;
}

static inline JboValue jbo_val_u32(uint32_t x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_U32; v.as.u32 = x; return v;
}

static inline JboValue jbo_val_i64(int64_t x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_I64; v.as.i64 = x; return v;
}

static inline JboValue jbo_val_u64(uint64_t x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_U64; v.as.u64 = x; return v;
}

static inline JboValue jbo_val_f32(float x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_F32; v.as.f32 = x; return v;
}

static inline JboValue jbo_val_f64(double x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_F64; v.as.f64 = x; return v;
}

static inline JboValue jbo_val_bool(int x) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_BOOL; v.as.b = x ? 1 : 0; return v;
}

static inline JboValue jbo_val_str(const char *s) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_STR; v.as.str = s; return v;
}

static inline JboValue jbo_val_c_ptr(void *p) {
    JboValue v = jbo_val_void();
    v.kind = JBO_VAL_PTR;
    v.from_c = 1;
    v.gc_enabled = 0;
    v.owned = 0;
    v.as.ptr = p;
    return v;
}

static inline double jbo_val_to_double(JboValue v) {
    switch (v.kind) {
    case JBO_VAL_I8:   return (double)v.as.i8;
    case JBO_VAL_I16:  return (double)v.as.i16;
    case JBO_VAL_I32:  return (double)v.as.i32;
    case JBO_VAL_I64:  return (double)v.as.i64;
    case JBO_VAL_U8:   return (double)v.as.u8;
    case JBO_VAL_U16:  return (double)v.as.u16;
    case JBO_VAL_U32:  return (double)v.as.u32;
    case JBO_VAL_U64:  return (double)v.as.u64;
    case JBO_VAL_F32:  return (double)v.as.f32;
    case JBO_VAL_F64:  return v.as.f64;
    case JBO_VAL_BOOL: return v.as.b ? 1.0 : 0.0;
    case JBO_VAL_PTR:  return (double)(uintptr_t)v.as.ptr;
    default:           return 0.0;
    }
}

static inline int jbo_val_is_truthy(JboValue v) {
    switch (v.kind) {
    case JBO_VAL_VOID:   return 0;
    case JBO_VAL_BOOL:   return v.as.b != 0;
    case JBO_VAL_PTR:    return v.as.ptr != NULL;
    case JBO_VAL_STR:    return v.as.str != NULL && v.as.str[0] != '\0';
    case JBO_VAL_F32:    return v.as.f32 != 0.0f;
    case JBO_VAL_F64:    return v.as.f64 != 0.0;
    case JBO_VAL_STRUCT: return v.as.st.data != NULL;
    default:             return v.as.u64 != 0;
    }
}

#endif /* JBO_VALUE_H */
