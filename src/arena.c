#include "arena.h"
#include <stdlib.h>
#include <string.h>

enum { MAX_ALLOCS = 1024 };

typedef struct {
    uint64_t addr;
    size_t len;      /* active bytes */
    size_t cap;      /* allocated bytes */
    uint8_t *data;
    int in_use;
} ArenaBlock;

static ArenaBlock blocks[MAX_ALLOCS];
static size_t nblocks;
static uint64_t next_addr = ARENA_BASE_ADDR;

void arena_reset(void) {
    for (size_t i = 0; i < nblocks; ++i) {
        free(blocks[i].data);
        blocks[i].data = NULL;
        blocks[i].in_use = 0;
    }
    nblocks = 0;
    next_addr = ARENA_BASE_ADDR;
}

static ArenaBlock *find_block(uint64_t ptr) {
    if (!ptr) return NULL;
    for (size_t i = 0; i < nblocks; ++i) {
        if (blocks[i].in_use && blocks[i].addr == ptr)
            return &blocks[i];
    }
    return NULL;
}

static uint64_t align16(uint64_t v) {
    return (v + 15ULL) & ~15ULL;
}

uint64_t arena_alloc(size_t bytes, size_t cap_bytes) {
    if (nblocks >= MAX_ALLOCS) return 0;
    if (cap_bytes < bytes) cap_bytes = bytes;
    if (cap_bytes < 1) cap_bytes = 1;
    uint8_t *buf = calloc(cap_bytes, 1);
    if (!buf) return 0;
    ArenaBlock *b = &blocks[nblocks++];
    b->addr = align16(next_addr);
    next_addr = align16(b->addr + cap_bytes);
    b->len = bytes;
    b->cap = cap_bytes;
    b->data = buf;
    b->in_use = 1;
    return b->addr;
}

uint64_t arena_reserve(uint64_t ptr, size_t min_cap) {
    ArenaBlock *b = find_block(ptr);
    if (!b) return arena_alloc(0, min_cap);
    if (min_cap <= b->cap) return b->addr;
    size_t new_cap = b->cap ? b->cap : 1;
    while (new_cap < min_cap) new_cap *= 2;
    uint8_t *nbuf = realloc(b->data, new_cap);
    if (!nbuf) return 0;
    if (new_cap > b->cap) memset(nbuf + b->cap, 0, new_cap - b->cap);
    b->data = nbuf;
    b->cap = new_cap;
    return b->addr;
}

uint64_t arena_realloc(uint64_t ptr, size_t new_len, size_t new_cap) {
    if (new_cap < new_len) new_cap = new_len;
    ArenaBlock *b = find_block(ptr);
    if (!b) return arena_alloc(new_len, new_cap);
    if (new_cap > b->cap) {
        if (!arena_reserve(ptr, new_cap)) return 0;
    }
    if (new_len > b->len) {
        memset(b->data + b->len, 0, new_len - b->len);
    }
    b->len = new_len;
    return b->addr;
}

size_t arena_len(uint64_t ptr) {
    ArenaBlock *b = find_block(ptr);
    return b ? b->len : 0;
}

size_t arena_cap(uint64_t ptr) {
    ArenaBlock *b = find_block(ptr);
    return b ? b->cap : 0;
}

int arena_set_len(uint64_t ptr, size_t new_len) {
    return arena_realloc(ptr, new_len, new_len) != 0;
}

int arena_grow(uint64_t ptr, int64_t delta, size_t elem_size) {
    ArenaBlock *b = find_block(ptr);
    if (!b || elem_size == 0) return 0;
    int64_t cur = (int64_t)(b->len / elem_size);
    int64_t next = cur + delta;
    if (next < 0) next = 0;
    return arena_realloc(ptr, (size_t)next * elem_size, (size_t)next * elem_size) != 0;
}

int arena_free(uint64_t ptr) {
    ArenaBlock *b = find_block(ptr);
    if (!b) return 0;
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
    b->in_use = 0;
    return 1;
}

size_t arena_live_count(void) {
    size_t live = 0;
    for (size_t i = 0; i < nblocks; ++i)
        if (blocks[i].in_use) ++live;
    return live;
}

uint8_t *arena_raw(uint64_t ptr, size_t *out_cap) {
    ArenaBlock *b = find_block(ptr);
    if (!b) return NULL;
    if (out_cap) *out_cap = b->cap;
    return b->data;
}
