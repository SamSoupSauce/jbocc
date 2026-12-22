#include "types.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

int type_parse(const char *w) {
    if (!w) return -1;
    if (!strcmp(w, "i8")) return TY_I8;
    if (!strcmp(w, "i16")) return TY_I16;
    if (!strcmp(w, "i32")) return TY_I32;
    if (!strcmp(w, "i64") || !strcmp(w, "int")) return TY_I64;
    if (!strcmp(w, "u8")) return TY_U8;
    if (!strcmp(w, "u16")) return TY_U16;
    if (!strcmp(w, "u32")) return TY_U32;
    if (!strcmp(w, "u64") || !strcmp(w, "uint")) return TY_U64;
    if (!strcmp(w, "f32") || !strcmp(w, "float")) return TY_F32;
    if (!strcmp(w, "f64") || !strcmp(w, "double") || !strcmp(w, "namcu") || !strcmp(w, "number") || !strcmp(w, "numbers")) return TY_F64;
    if (!strcmp(w, "jetnu") || !strcmp(w, "bool") || !strcmp(w, "bools") || !strcmp(w, "boolean") || !strcmp(w, "booleans")) return TY_BOOL;
    if (!strcmp(w, "lerfu") || !strcmp(w, "string") || !strcmp(w, "strings") || !strcmp(w, "text")) return TY_STR;
    if (!strcmp(w, "noda") || !strcmp(w, "void") || !strcmp(w, "none")) return TY_VOID;
    if (!strcmp(w, "kampu") || !strcmp(w, "any")) return TY_ANY;
    if (!strcmp(w, "klesi") || !strcmp(w, "type")) return TY_TYPE;
    return -1;
}

const char *type_name(int kind) {
    static const char *names[TY_COUNT] = {
        "i8", "i16", "i32", "i64",
        "u8", "u16", "u32", "u64",
        "f32", "f64", "jetnu", "lerfu", "noda",
        "kampu", "klesi"
    };
    return (kind >= 0 && kind < TY_COUNT) ? names[kind] : "unknown";
}

int type_is_numeric(int kind) { return kind >= TY_I8 && kind <= TY_F64; }
/* Only numbers (and u8-backed boolean jetnu) are primitives; strings are stura .lerfu. */
int type_is_primitive(int kind) { return kind >= TY_I8 && kind <= TY_BOOL; }
int type_is_int(int kind) { return kind >= TY_I8 && kind <= TY_U64; }
int type_is_signed(int kind) { return kind >= TY_I8 && kind <= TY_I64; }

const char *type_check_and_cast(int kind, double in, int in_bool, double *out) {
    if (kind == TY_BOOL) {
        *out = in > 0 ? 1.0 : 0.0;
        return NULL;
    }
    if (in_bool && type_is_numeric(kind)) {
        return "type mismatch: cannot assign boolean to numeric type";
    }
    if (!isfinite(in)) return "non-finite value";
    switch (kind) {
    case TY_I8:
        if (trunc(in) != in || in < -128.0 || in > 127.0) return "value out of range for i8 (-128..127)";
        *out = in; return NULL;
    case TY_I16:
        if (trunc(in) != in || in < -32768.0 || in > 32767.0) return "value out of range for i16 (-32768..32767)";
        *out = in; return NULL;
    case TY_I32:
        if (trunc(in) != in || in < (double)INT32_MIN || in > (double)INT32_MAX) return "value out of range for i32";
        *out = in; return NULL;
    case TY_I64:
        if (trunc(in) != in) return "value must be an integer for i64";
        *out = in; return NULL;
    case TY_U8:
        if (trunc(in) != in || in < 0.0 || in > 255.0) return "value out of range for u8 (0..255)";
        *out = in; return NULL;
    case TY_U16:
        if (trunc(in) != in || in < 0.0 || in > 65535.0) return "value out of range for u16 (0..65535)";
        *out = in; return NULL;
    case TY_U32:
        if (trunc(in) != in || in < 0.0 || in > (double)UINT32_MAX) return "value out of range for u32";
        *out = in; return NULL;
    case TY_U64:
        if (trunc(in) != in || in < 0.0) return "value out of range for u64";
        *out = in; return NULL;
    case TY_F32:
        *out = (double)(float)in;
        if (!isfinite(*out)) return "value out of range for f32";
        return NULL;
    case TY_F64:
        *out = in;
        return NULL;
    default:
        return "invalid target type";
    }
}
