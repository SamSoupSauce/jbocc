#include "mempool.h"
#include <stdlib.h>
#include <string.h>

static GlobalMemPool g_pool;
static MemEntry entry_storage[JBO_MAX_MEM_ENTRIES];
static size_t entry_cursor;

static TypeMemTable *find_or_create_table(int type_id) {
    for (size_t i = 0; i < g_pool.ntables; ++i) {
        if (g_pool.tables[i].initialized && g_pool.tables[i].type_id == type_id)
            return &g_pool.tables[i];
    }
    if (g_pool.ntables >= JBO_MAX_MEM_TYPES) return NULL;
    TypeMemTable *t = &g_pool.tables[g_pool.ntables++];
    memset(t, 0, sizeof *t);
    t->type_id = type_id;
    t->initialized = 1;
    return t;
}

TypeMemTable *jbo_type_table(int type_id) {
    return find_or_create_table(type_id);
}

static MemEntry *alloc_entry_slot(void) {
    /* Reuse freed slots first, then grow cursor. */
    for (size_t i = 0; i < entry_cursor; ++i) {
        if (!entry_storage[i].alive && !entry_storage[i].ptr)
            return &entry_storage[i];
    }
    if (entry_cursor >= JBO_MAX_MEM_ENTRIES) return NULL;
    return &entry_storage[entry_cursor++];
}

MemEntry *jbo_malloc(int type_id, size_t bytes) {
    if (bytes == 0) bytes = 1;
    return jbo_calloc(type_id, 1, bytes);
}

MemEntry *jbo_calloc(int type_id, size_t count, size_t elem_size) {
    size_t total = count * elem_size;
    if (total == 0) total = 1;
    if (g_pool.max_bytes > 0 && g_pool.total_bytes + total > g_pool.max_bytes) {
        jbo_gc_collect(-1);
        if (g_pool.total_bytes + total > g_pool.max_bytes) return NULL;
    }
    TypeMemTable *t = find_or_create_table(type_id);
    if (!t || t->count >= JBO_MAX_MEM_ENTRIES) return NULL;
    MemEntry *e = alloc_entry_slot();
    if (!e) return NULL;
    void *p = calloc(total, 1);
    if (!p) return NULL;

    memset(e, 0, sizeof *e);
    e->ptr = p;
    e->len = 0;
    e->cap = total;
    e->type_id = type_id;
    e->ref_count = 1;
    e->alive = 1;
    e->from_c = 0;
    e->gc_enabled = 1;
    e->marking = 0;
    e->nchildren = 0;

    t->entries[t->count++] = e;
    t->live_count++;
    t->total_bytes += total;
    g_pool.live_count++;
    g_pool.total_bytes += total;
    g_pool.alloc_count++;
    if (g_pool.total_bytes > g_pool.peak_bytes) g_pool.peak_bytes = g_pool.total_bytes;
    return e;
}

void *jbo_realloc(MemEntry *e, size_t new_len, size_t new_cap) {
    if (!e || !e->alive) return NULL;
    if (new_cap < new_len) new_cap = new_len;
    if (new_cap < 1) new_cap = 1;
    if (new_cap > e->cap) {
        size_t delta = new_cap - e->cap;
        if (g_pool.max_bytes > 0 && g_pool.total_bytes + delta > g_pool.max_bytes) {
            jbo_gc_collect(-1);
            if (g_pool.total_bytes + delta > g_pool.max_bytes) return NULL;
        }
        void *np = realloc(e->ptr, new_cap);
        if (!np) return NULL;
        memset((uint8_t *)np + e->cap, 0, delta);
        e->ptr = np;
        e->cap = new_cap;
        TypeMemTable *t = find_or_create_table(e->type_id);
        if (t) t->total_bytes += delta;
        g_pool.total_bytes += delta;
        if (g_pool.total_bytes > g_pool.peak_bytes) g_pool.peak_bytes = g_pool.total_bytes;
    } else if (new_cap < e->cap) {
        /* Greedily shrink and return unused bytes immediately */
        size_t saved = e->cap - new_cap;
        void *np = realloc(e->ptr, new_cap);
        if (np) {
            e->ptr = np;
            e->cap = new_cap;
            TypeMemTable *t = find_or_create_table(e->type_id);
            if (t && t->total_bytes >= saved) t->total_bytes -= saved;
            if (g_pool.total_bytes >= saved) g_pool.total_bytes -= saved;
        }
    }
    if (new_len > e->len) {
        memset((uint8_t *)e->ptr + e->len, 0, new_len - e->len);
    }
    e->len = new_len;
    return e->ptr;
}

void jbo_retain(MemEntry *e) {
    if (e && e->alive) e->ref_count++;
}

void jbo_set_gc_flags(MemEntry *e, int from_c, int gc_enabled) {
    if (!e || !e->alive) return;
    e->from_c = from_c ? 1 : 0;
    e->gc_enabled = (from_c ? 0 : (gc_enabled ? 1 : 0));
}

void jbo_add_child(MemEntry *parent, MemEntry *child) {
    if (!parent || !child || !parent->alive || !child->alive) return;
    if (parent == child) return;
    for (size_t i = 0; i < parent->nchildren; ++i)
        if (parent->children[i] == child) return;
    if (parent->nchildren >= JBO_MAX_MEM_CHILDREN) return;
    parent->children[parent->nchildren++] = child;
    jbo_retain(child);
}

static size_t free_recursive(MemEntry *e) {
    if (!e || !e->alive || e->marking) return 0;
    e->marking = 1;
    size_t freed = 0;

    /* Recursively drop and garbage-collect all owned child entries first. */
    size_t nc = e->nchildren;
    e->nchildren = 0;
    for (size_t i = 0; i < nc; ++i) {
        MemEntry *ch = e->children[i];
        e->children[i] = NULL;
        if (ch && ch->alive) {
            if (ch->ref_count > 0) ch->ref_count--;
            if (ch->ref_count <= 0 && !ch->from_c && ch->gc_enabled)
                freed += free_recursive(ch);
        }
    }

    TypeMemTable *t = find_or_create_table(e->type_id);
    if (t) {
        for (size_t i = 0; i < t->count; ++i) {
            if (t->entries[i] == e) {
                t->entries[i] = t->entries[t->count - 1];
                t->entries[t->count - 1] = NULL;
                t->count--;
                break;
            }
        }
        if (t->live_count > 0) t->live_count--;
        if (t->total_bytes >= e->cap) t->total_bytes -= e->cap;
        else t->total_bytes = 0;
    }
    if (g_pool.live_count > 0) g_pool.live_count--;
    if (g_pool.total_bytes >= e->cap) g_pool.total_bytes -= e->cap;
    else g_pool.total_bytes = 0;

    free(e->ptr);
    e->ptr = NULL;
    e->len = 0;
    e->cap = 0;
    e->ref_count = 0;
    e->alive = 0;
    e->marking = 0;
    g_pool.free_count++;
    g_pool.gc_sweeps++;
    return freed + 1;
}

size_t jbo_free(MemEntry *e) {
    if (!e || !e->alive) return 0;
    e->ref_count = 0;
    return free_recursive(e);
}

size_t jbo_release(MemEntry *e) {
    if (!e || !e->alive) return 0;
    if (e->ref_count > 0) e->ref_count--;
    if (e->ref_count <= 0 && !e->from_c && e->gc_enabled) return free_recursive(e);
    return 0;
}

MemEntry *jbo_find_by_ptr(uintptr_t addr) {
    if (!addr) return NULL;
    for (size_t i = 0; i < entry_cursor; ++i) {
        if (entry_storage[i].alive && (uintptr_t)entry_storage[i].ptr == addr)
            return &entry_storage[i];
    }
    return NULL;
}

size_t jbo_gc_collect(int type_id) {
    size_t swept = 0;
    int progress = 1;
    while (progress) {
        progress = 0;
        for (size_t i = 0; i < entry_cursor; ++i) {
            MemEntry *e = &entry_storage[i];
            if (!e->alive) continue;
            if (e->from_c || !e->gc_enabled) continue;
            if (type_id >= 0 && e->type_id != type_id) continue;
            if (e->ref_count <= 0) {
                swept += free_recursive(e);
                progress = 1;
                break;
            }
        }
    }
    return swept;
}

size_t jbo_type_live_count(int type_id) {
    for (size_t i = 0; i < g_pool.ntables; ++i) {
        if (g_pool.tables[i].initialized && g_pool.tables[i].type_id == type_id)
            return g_pool.tables[i].live_count;
    }
    return 0;
}

size_t jbo_pool_live_count(void) { return g_pool.live_count; }
size_t jbo_pool_total_bytes(void) { return g_pool.total_bytes; }
size_t jbo_pool_peak_bytes(void) { return g_pool.peak_bytes; }
size_t jbo_pool_alloc_count(void) { return g_pool.alloc_count; }
size_t jbo_pool_free_count(void) { return g_pool.free_count; }
size_t jbo_pool_gc_sweeps(void) { return g_pool.gc_sweeps; }
void jbo_pool_set_limit(size_t max_bytes) { g_pool.max_bytes = max_bytes; }
size_t jbo_pool_get_limit(void) { return g_pool.max_bytes; }

void jbo_pool_reset(void) {
    size_t saved_limit = g_pool.max_bytes;
    for (size_t i = 0; i < entry_cursor; ++i) {
        if (entry_storage[i].ptr) {
            free(entry_storage[i].ptr);
            entry_storage[i].ptr = NULL;
        }
        memset(&entry_storage[i], 0, sizeof entry_storage[i]);
    }
    entry_cursor = 0;
    memset(&g_pool, 0, sizeof g_pool);
    g_pool.max_bytes = saved_limit;
}
