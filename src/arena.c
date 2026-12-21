#include "arena.h"
#include "mempool.h"
#include <string.h>

/* Default type id for untyped raw arena byte buffers inside the global mempool. */
enum { ARENA_DEFAULT_TYPE = 0 };

void arena_reset(void) {
    jbo_pool_reset();
}

uint64_t arena_alloc(size_t bytes, size_t cap_bytes) {
    if (cap_bytes < bytes) cap_bytes = bytes;
    if (cap_bytes < 1) cap_bytes = 1;
    MemEntry *e = jbo_malloc(ARENA_DEFAULT_TYPE, cap_bytes);
    if (!e) return 0;
    e->len = bytes;
    return (uint64_t)(uintptr_t)e->ptr;
}

uint64_t arena_reserve(uint64_t ptr, size_t min_cap) {
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    if (!e) return arena_alloc(0, min_cap);
    if (min_cap <= e->cap) return (uint64_t)(uintptr_t)e->ptr;
    void *np = jbo_realloc(e, e->len, min_cap);
    return np ? (uint64_t)(uintptr_t)np : 0;
}

uint64_t arena_realloc(uint64_t ptr, size_t new_len, size_t new_cap) {
    if (new_cap < new_len) new_cap = new_len;
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    if (!e) return arena_alloc(new_len, new_cap);
    void *np = jbo_realloc(e, new_len, new_cap);
    return np ? (uint64_t)(uintptr_t)np : 0;
}

size_t arena_len(uint64_t ptr) {
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    return e ? e->len : 0;
}

size_t arena_cap(uint64_t ptr) {
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    return e ? e->cap : 0;
}

int arena_set_len(uint64_t ptr, size_t new_len) {
    return arena_realloc(ptr, new_len, new_len) != 0;
}

int arena_grow(uint64_t ptr, int64_t delta, size_t elem_size) {
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    if (!e || elem_size == 0) return 0;
    int64_t cur = (int64_t)(e->len / elem_size);
    int64_t next = cur + delta;
    if (next < 0) next = 0;
    return arena_realloc(ptr, (size_t)next * elem_size, (size_t)next * elem_size) != 0;
}

int arena_free(uint64_t ptr) {
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    if (!e) return 0;
    return jbo_free(e) > 0;
}

size_t arena_live_count(void) {
    return jbo_pool_live_count();
}

uint8_t *arena_raw(uint64_t ptr, size_t *out_cap) {
    MemEntry *e = jbo_find_by_ptr((uintptr_t)ptr);
    if (!e) return NULL;
    if (out_cap) *out_cap = e->cap;
    return (uint8_t *)e->ptr;
}
