#ifndef LOJBAN_ARENA_H
#define LOJBAN_ARENA_H

#include <stddef.h>
#include <stdint.h>

/* Compile-time managed memory arena giving every sized type a real byte address. */
#define ARENA_BASE_ADDR 0x10000ULL

void arena_reset(void);
uint64_t arena_alloc(size_t bytes, size_t cap_bytes);
uint64_t arena_realloc(uint64_t ptr, size_t new_len, size_t new_cap);
uint64_t arena_reserve(uint64_t ptr, size_t min_cap);
size_t arena_len(uint64_t ptr);
size_t arena_cap(uint64_t ptr);
int arena_set_len(uint64_t ptr, size_t new_len);
int arena_grow(uint64_t ptr, int64_t delta, size_t elem_size);
int arena_free(uint64_t ptr);
size_t arena_live_count(void);
uint8_t *arena_raw(uint64_t ptr, size_t *out_cap);

#endif
