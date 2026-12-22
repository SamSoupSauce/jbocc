#include "intrinsic.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

static size_t alloc_count, free_count, bytes_alloc, bytes_freed;
static int resource_released;
static void *released_ptr;

static void on_alloc(size_t b) { alloc_count++; bytes_alloc += b; }
static void on_free(size_t b)  { free_count++; bytes_freed += b; }
static void custom_release(void *p) { resource_released++; released_ptr = p; }

int main(void) {
    jbo_any_set_hooks(on_alloc, on_free);

    /* 1. Equivalent IL spellings resolve to identical type identity */
    JboTypeRef t_num1 = jbo_type_from_name("namcu");
    JboTypeRef t_num2 = jbo_type_from_name("number");
    JboTypeRef t_num3 = jbo_type_from_name("f64");
    JboTypeRef t_bool1 = jbo_type_from_name("jetnu");
    JboTypeRef t_bool2 = jbo_type_from_name("bool");
    JboTypeRef t_any1 = jbo_type_from_name("kampu");
    JboTypeRef t_any2 = jbo_type_from_name("any");
    JboTypeRef t_type1 = jbo_type_from_name("klesi");
    JboTypeRef t_type2 = jbo_type_from_name("type");
    CHECK(jbo_type_eq(t_num1, t_num2) && jbo_type_eq(t_num2, t_num3));
    CHECK(jbo_type_eq(t_bool1, t_bool2));
    CHECK(jbo_type_eq(t_any1, t_any2));
    CHECK(jbo_type_eq(t_type1, t_type2));
    CHECK(!jbo_type_eq(t_num1, t_bool1));

    /* 2. Non-byte-aligned 5-bit payload preserves exact bit extent & masks high bits */
    uint8_t raw5 = 0xFFu;
    uint8_t out5 = 0;
    JboAny a5;
    CHECK(jbo_any_pack(&a5, jbo_type_from_kind(TY_U8), &raw5, 5) == NULL);
    CHECK(a5.bit_len == 5 && a5.bits[0] == 0x1Fu);
    CHECK(jbo_any_unpack(&a5, jbo_type_from_kind(TY_U8), &out5, 5) == NULL && out5 == 0x1Fu);
    /* Mismatched bit extent or type must fail */
    CHECK(jbo_any_unpack(&a5, jbo_type_from_kind(TY_U8), &out5, 8) != NULL);
    CHECK(jbo_any_unpack(&a5, jbo_type_from_kind(TY_BOOL), &out5, 5) != NULL);

    /* 3. Deep copy & move semantics (no double frees, no dangling payloads) */
    JboAny copy5, moved5;
    CHECK(jbo_any_copy(&copy5, &a5) == NULL);
    CHECK(copy5.bits != a5.bits && copy5.bits[0] == 0x1Fu);
    CHECK(jbo_any_move(&moved5, &copy5) == NULL);
    CHECK(!copy5.alive && moved5.alive);

    /* 4. Representation discriminator forbids flipping unprotected <-> protected */
    CHECK(jbo_any_set_protected(&a5, 1) != NULL);

    /* 5. Unprotected scope exit frees blindly exactly once */
    jbo_any_scope_exit(&a5);
    jbo_any_scope_exit(&copy5); /* already moved -> no-op */
    jbo_any_scope_exit(&moved5);
    CHECK(alloc_count == free_count && bytes_alloc == bytes_freed);

    /* 6. Protected C void* mode survives scope exit & uses explicit release callback */
    int sentinel = 99;
    JboAny p;
    CHECK(jbo_any_wrap_ptr(&p, jbo_type_from_kind(TY_ANY), &sentinel) == NULL);
    CHECK(p.protected_mode == 1 && p.from_c == 1);
    CHECK(jbo_any_set_protected(&p, 0) != NULL);
    jbo_any_scope_exit(&p);
    CHECK(p.alive && resource_released == 0);
    void *unwrapped = NULL;
    CHECK(jbo_any_unwrap_ptr(&p, jbo_type_from_kind(TY_ANY), &unwrapped) == NULL);
    CHECK(unwrapped == &sentinel);
    CHECK(jbo_any_release_with(&p, custom_release) == NULL);
    CHECK(!p.alive && resource_released == 1 && released_ptr == &sentinel);

    printf("test_any_type PASSED (alloc=%zu free=%zu bytes=%zu)\n",
           alloc_count, free_count, bytes_alloc);
    return 0;
}
