#ifndef LOJBAN_MEMPOOL_H
#define LOJBAN_MEMPOOL_H

#include <stddef.h>
#include <stdint.h>

/*
 * Global unified memory pool with per-type memory tables.
 * Every variable/allocation is backed by a real C heap pointer (void *ptr),
 * registered in the TypeMemTable for its data type, and reclaimed by full
 * cycle-safe recursive garbage collection on de-allocation.
 */

enum {
    JBO_MAX_MEM_TYPES = 256,
    JBO_MAX_MEM_ENTRIES = 2048,
    JBO_MAX_MEM_CHILDREN = 32
};

typedef struct MemEntry {
    void *ptr;                                /* real C heap pointer */
    size_t len;                               /* active bytes */
    size_t cap;                               /* allocated bytes */
    int type_id;                              /* owning TypeMemTable id */
    int ref_count;                            /* reference count */
    int alive;                                /* 1 while allocated, 0 after free */
    int from_c;                               /* hidden flag: 1 if originated from C */
    int gc_enabled;                           /* 1 = auto-GC (default), 0 = no auto-GC */
    int marking;                              /* cycle guard for recursive GC */
    struct MemEntry *children[JBO_MAX_MEM_CHILDREN];
    size_t nchildren;
} MemEntry;

typedef struct TypeMemTable {
    int type_id;
    int initialized;
    MemEntry *entries[JBO_MAX_MEM_ENTRIES];
    size_t count;
    size_t live_count;
    size_t total_bytes;
} TypeMemTable;

typedef struct GlobalMemPool {
    TypeMemTable tables[JBO_MAX_MEM_TYPES];
    size_t ntables;
    size_t live_count;
    size_t total_bytes;
    size_t peak_bytes;
    size_t alloc_count;
    size_t free_count;
    size_t gc_sweeps;
    size_t max_bytes; /* 0 = unlimited by default */
} GlobalMemPool;

void jbo_pool_reset(void);
void jbo_pool_set_limit(size_t max_bytes);
size_t jbo_pool_get_limit(void);
size_t jbo_pool_peak_bytes(void);
size_t jbo_pool_alloc_count(void);
size_t jbo_pool_free_count(void);
TypeMemTable *jbo_type_table(int type_id);
MemEntry *jbo_malloc(int type_id, size_t bytes);
MemEntry *jbo_calloc(int type_id, size_t count, size_t elem_size);
void *jbo_realloc(MemEntry *e, size_t new_len, size_t new_cap);
void jbo_retain(MemEntry *e);
size_t jbo_release(MemEntry *e);
size_t jbo_free(MemEntry *e);
void jbo_add_child(MemEntry *parent, MemEntry *child);
void jbo_set_gc_flags(MemEntry *e, int from_c, int gc_enabled);
MemEntry *jbo_find_by_ptr(uintptr_t addr);
size_t jbo_gc_collect(int type_id);
size_t jbo_type_live_count(int type_id);
size_t jbo_pool_live_count(void);
size_t jbo_pool_total_bytes(void);
size_t jbo_pool_gc_sweeps(void);

#endif
