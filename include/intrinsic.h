#ifndef LOJBAN_INTRINSIC_H
#define LOJBAN_INTRINSIC_H

#include "types.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Intrinsic `any` (kampu) and `type` (klesi) — RFC-011.
 *
 * Conceptual English IL representation:
 *   struct any has
 *       .value is boolean array
 *       .type is type
 *   end struct
 *
 * Protection mode discriminates representation strictly:
 *   - Unprotected (default, protected_mode = 0): owns bit-packed payload block;
 *     deep-copied on assignment, moved on return/escape, freed blindly once on
 *     scope exit (no destructors, no recursive traversal).
 *   - Protected (protected_mode = 1): opaque C void* handle (from_c = 1);
 *     never auto-freed or collected on scope exit; released only through an
 *     explicit resource-appropriate destructor callback.
 */

typedef struct JboTypeRef {
    int kind;          /* canonical TypeKind (or custom type id >= TY_COUNT) */
    size_t bit_width;  /* canonical width in bits (0 if opaque/unsized) */
    const char *name;  /* static canonical name (valid for program lifetime) */
} JboTypeRef;

typedef void (*JboAnyAllocFn)(size_t bytes);
typedef void (*JboAnyFreeFn)(size_t bytes);
typedef void (*JboResourceReleaseFn)(void *c_ptr);

typedef struct JboAny {
    uint8_t *bits;      /* bit-packed owned payload (unprotected mode only) */
    size_t bit_len;     /* exact payload length in bits (may be non-byte-aligned) */
    JboTypeRef type;    /* first-class type identity */
    int protected_mode; /* strict representation discriminator (immutable after init) */
    int from_c;         /* hidden flag: 1 when wrapping a C void* */
    int alive;          /* 1 while valid, 0 after release/move/scope exit */
    void *c_ptr;        /* opaque C void* (protected mode only) */
} JboAny;

/* First-class `type` operations */
JboTypeRef jbo_type_from_kind(int kind);
JboTypeRef jbo_type_from_name(const char *il_name);
int jbo_type_eq(JboTypeRef a, JboTypeRef b);

/* Optional instrumentation hooks for allocator verification tests */
void jbo_any_set_hooks(JboAnyAllocFn on_alloc, JboAnyFreeFn on_free);

/* Unprotected bit-packed mode (default) */
const char *jbo_any_pack(JboAny *out, JboTypeRef type, const void *src, size_t bit_len);
const char *jbo_any_unpack(const JboAny *a, JboTypeRef expected, void *dst, size_t expected_bits);
const char *jbo_any_copy(JboAny *dst, const JboAny *src);
const char *jbo_any_move(JboAny *dst, JboAny *src);

/* Protected opaque C pointer mode */
const char *jbo_any_wrap_ptr(JboAny *out, JboTypeRef type, void *c_ptr);
const char *jbo_any_unwrap_ptr(const JboAny *a, JboTypeRef expected, void **out_ptr);
const char *jbo_any_release_with(JboAny *a, JboResourceReleaseFn release_fn);

/* Strict representation discriminator safeguard (always rejects mode flips) */
const char *jbo_any_set_protected(JboAny *a, int flag);

/* Deterministic scope exit (frees unprotected payload blindly; never frees protected) */
void jbo_any_scope_exit(JboAny *a);

/*
 * RFC-012: Deferred Type Resolution, Unions and Optional Fields.
 *
 * A JboTypeDesc describes either:
 *   - JBO_TYPE_SIMPLE: a single concrete type (or `nothing` / TY_VOID)
 *   - JBO_TYPE_UNION:  a constrained choice `union(T1, T2, ...)`
 *   - JBO_TYPE_OPTIONAL: an initially absent `optional of T1 or T2 ...`
 *
 * Normalization:
 *   - Empty unions/optionals are rejected.
 *   - Nested unions/optionals are flattened into the outer descriptor.
 *   - Duplicate alternatives are removed preserving first-seen order.
 */
enum {
    JBO_TYPE_MAX_ALTS = 16,
    JBO_TYPE_SIMPLE = 0,
    JBO_TYPE_UNION = 1,
    JBO_TYPE_OPTIONAL = 2
};

typedef struct JboTypeDesc {
    int form;                        /* JBO_TYPE_SIMPLE / UNION / OPTIONAL */
    int kind;                        /* concrete TypeKind when form == SIMPLE */
    int alt_count;                   /* number of normalized alternatives */
    int alts[JBO_TYPE_MAX_ALTS];     /* permitted alternative TypeKinds */
} JboTypeDesc;

const char *jbo_type_desc_simple(JboTypeDesc *out, int kind);
const char *jbo_type_desc_make_union(JboTypeDesc *out, const JboTypeDesc *items, size_t n);
const char *jbo_type_desc_make_optional(JboTypeDesc *out, const JboTypeDesc *items, size_t n);
int jbo_type_desc_allows(const JboTypeDesc *d, int kind);
int jbo_type_desc_eq(const JboTypeDesc *a, const JboTypeDesc *b);
void jbo_type_desc_format(const JboTypeDesc *d, char *out, size_t cap);

#endif
