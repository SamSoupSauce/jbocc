#include "intrinsic.h"
#include <stdlib.h>
#include <string.h>

static JboAnyAllocFn hook_alloc;
static JboAnyFreeFn hook_free;

void jbo_any_set_hooks(JboAnyAllocFn on_alloc, JboAnyFreeFn on_free) {
    hook_alloc = on_alloc;
    hook_free = on_free;
}

static size_t type_default_bits(int kind) {
    switch (kind) {
    case TY_I8:
    case TY_U8:   return 8;
    case TY_I16:
    case TY_U16:  return 16;
    case TY_I32:
    case TY_U32:
    case TY_F32:  return 32;
    case TY_I64:
    case TY_U64:
    case TY_F64:  return 64;
    case TY_BOOL: return 1;
    default:      return 0;
    }
}

JboTypeRef jbo_type_from_kind(int kind) {
    JboTypeRef r = {kind, type_default_bits(kind), type_name(kind)};
    return r;
}

JboTypeRef jbo_type_from_name(const char *il_name) {
    int k = type_parse(il_name);
    if (k < 0) {
        JboTypeRef bad = {-1, 0, "unknown"};
        return bad;
    }
    return jbo_type_from_kind(k);
}

int jbo_type_eq(JboTypeRef a, JboTypeRef b) {
    return a.kind >= 0 && b.kind >= 0 && a.kind == b.kind;
}

static size_t bits_to_bytes(size_t bit_len) {
    return bit_len ? (bit_len + 7u) / 8u : 0u;
}

const char *jbo_any_pack(JboAny *out, JboTypeRef type, const void *src, size_t bit_len) {
    if (!out) return "null JboAny destination";
    if (type.kind < 0) return "invalid type reference for any";
    if (bit_len > 0 && !src) return "null source buffer for non-empty any payload";
    memset(out, 0, sizeof *out);
    size_t nbytes = bits_to_bytes(bit_len);
    if (nbytes > 0) {
        out->bits = calloc(nbytes, 1);
        if (!out->bits) return "out of memory allocating bit-packed any payload";
        memcpy(out->bits, src, nbytes);
        /* Mask off unused high bits in the final byte for exact non-byte-aligned extent */
        size_t rem = bit_len % 8u;
        if (rem != 0) {
            uint8_t mask = (uint8_t)((1u << rem) - 1u);
            out->bits[nbytes - 1] &= mask;
        }
        if (hook_alloc) hook_alloc(nbytes);
    }
    out->bit_len = bit_len;
    out->type = type;
    out->protected_mode = 0;
    out->from_c = 0;
    out->alive = 1;
    out->c_ptr = NULL;
    return NULL;
}

const char *jbo_any_unpack(const JboAny *a, JboTypeRef expected, void *dst, size_t expected_bits) {
    if (!a || !a->alive) return "any instance is not alive";
    if (a->protected_mode) return "cannot unpack bit payload from protected C pointer any";
    if (!jbo_type_eq(a->type, expected)) return "type mismatch unpacking any";
    if (a->bit_len != expected_bits) return "bit extent mismatch unpacking any";
    size_t nbytes = bits_to_bytes(expected_bits);
    if (nbytes > 0) {
        if (!dst || !a->bits) return "invalid destination buffer unpacking any";
        memcpy(dst, a->bits, nbytes);
    }
    return NULL;
}

/* Deep-copy unprotected bit block; never traverses embedded references. */
const char *jbo_any_copy(JboAny *dst, const JboAny *src) {
    if (!dst || !src || !src->alive) return "invalid any copy operand";
    if (src->protected_mode) {
        memset(dst, 0, sizeof *dst);
        dst->type = src->type;
        dst->protected_mode = 1;
        dst->from_c = src->from_c;
        dst->alive = 1;
        dst->c_ptr = src->c_ptr;
        return NULL;
    }
    return jbo_any_pack(dst, src->type, src->bits, src->bit_len);
}

/* Transfer ownership on return/escape; source becomes inactive cleanly. */
const char *jbo_any_move(JboAny *dst, JboAny *src) {
    if (!dst || !src || !src->alive) return "invalid any move operand";
    *dst = *src;
    memset(src, 0, sizeof *src);
    return NULL;
}

const char *jbo_any_wrap_ptr(JboAny *out, JboTypeRef type, void *c_ptr) {
    if (!out) return "null JboAny destination";
    if (type.kind < 0) return "invalid type reference for protected any";
    memset(out, 0, sizeof *out);
    out->bits = NULL;
    out->bit_len = sizeof(void *) * 8u;
    out->type = type;
    out->protected_mode = 1;
    out->from_c = 1;
    out->alive = 1;
    out->c_ptr = c_ptr;
    return NULL;
}

const char *jbo_any_unwrap_ptr(const JboAny *a, JboTypeRef expected, void **out_ptr) {
    if (!a || !a->alive) return "protected any instance is not alive";
    if (!a->protected_mode) return "cannot unwrap C pointer from unprotected bit-array any";
    if (!jbo_type_eq(a->type, expected)) return "type mismatch unwrapping protected any";
    if (out_ptr) *out_ptr = a->c_ptr;
    return NULL;
}

const char *jbo_any_release_with(JboAny *a, JboResourceReleaseFn release_fn) {
    if (!a || !a->alive) return "any instance is not alive";
    if (!a->protected_mode) return "use scope exit for unprotected any (not explicit C release)";
    if (!release_fn) return "explicit resource release callback is required";
    void *p = a->c_ptr;
    a->c_ptr = NULL;
    a->alive = 0;
    release_fn(p);
    return NULL;
}

const char *jbo_any_set_protected(JboAny *a, int flag) {
    if (!a || !a->alive) return "any instance is not alive";
    if ((flag ? 1 : 0) != a->protected_mode)
        return "cannot flip any representation between unprotected bit-array and protected C pointer";
    return NULL;
}

void jbo_any_scope_exit(JboAny *a) {
    if (!a || !a->alive) return;
    if (a->protected_mode) {
        /* Protected C pointers are NEVER automatically freed or collected on scope exit. */
        return;
    }
    if (a->bits) {
        size_t nbytes = bits_to_bytes(a->bit_len);
        free(a->bits);
        a->bits = NULL;
        if (hook_free) hook_free(nbytes);
    }
    a->bit_len = 0;
    a->alive = 0;
}
