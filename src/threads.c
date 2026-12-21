#include "threads.h"
#include "compiler.h"
#include "mempool.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(JBO_HAS_WIN32_THREADS)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { MAX_THREADS = 64 };

#if !defined(__STDC_NO_ATOMICS__) && !defined(_MSC_VER)
#define bit_load(p)       atomic_load_explicit((p), memory_order_acquire)
#define bit_store(p, v)   atomic_store_explicit((p), (v), memory_order_release)
#else
#define bit_load(p)       (*(p))
#define bit_store(p, v)   (*(p) = (v))
#endif

static void chan_lock_init(JboChannel *ch) {
    if (ch->lock_init) return;
#if defined(JBO_HAS_PTHREADS)
    pthread_mutex_init(&ch->lock, NULL);
#elif defined(JBO_HAS_WIN32_THREADS)
    CRITICAL_SECTION *cs = calloc(1, sizeof *cs);
    if (cs) InitializeCriticalSection(cs);
    ch->win_cs = cs;
#endif
    ch->lock_init = 1;
}

static void chan_lock(JboChannel *ch) {
    if (!ch->lock_init) chan_lock_init(ch);
#if defined(JBO_HAS_PTHREADS)
    pthread_mutex_lock(&ch->lock);
#elif defined(JBO_HAS_WIN32_THREADS)
    if (ch->win_cs) EnterCriticalSection((CRITICAL_SECTION *)ch->win_cs);
#endif
}

static void chan_unlock(JboChannel *ch) {
#if defined(JBO_HAS_PTHREADS)
    pthread_mutex_unlock(&ch->lock);
#elif defined(JBO_HAS_WIN32_THREADS)
    if (ch->win_cs) LeaveCriticalSection((CRITICAL_SECTION *)ch->win_cs);
#endif
}

static void chan_lock_destroy(JboChannel *ch) {
    if (!ch->lock_init) return;
#if defined(JBO_HAS_PTHREADS)
    pthread_mutex_destroy(&ch->lock);
#elif defined(JBO_HAS_WIN32_THREADS)
    if (ch->win_cs) {
        DeleteCriticalSection((CRITICAL_SECTION *)ch->win_cs);
        free(ch->win_cs);
        ch->win_cs = NULL;
    }
#endif
    ch->lock_init = 0;
}

int jbo_chan_init(JboChannel *ch) {
    if (!ch) return 0;
    memset(ch, 0, sizeof *ch);
    bit_store(&ch->send_bit, 0);
    bit_store(&ch->recv_bit, 0);
    bit_store(&ch->queued_flag, 0);
    chan_lock_init(ch);
    return 1;
}

static int chan_is_full_locked(const JboChannel *ch) {
    return bit_load(&ch->send_bit) != bit_load(&ch->recv_bit);
}

/* Lock-free atomic status inspection outside the mutex. */
int jbo_chan_poll(const JboChannel *ch) {
    if (!ch) return 0;
    return (bit_load(&ch->send_bit) != bit_load(&ch->recv_bit)) ||
           (bit_load(&ch->queued_flag) != 0);
}

static int chan_push_queue_locked(JboChannel *ch, void *payload) {
    size_t new_len = ch->q_len + 1;
    size_t new_bytes = new_len * sizeof(void *);
    size_t limit = jbo_pool_get_limit();
    if (limit > 0 && jbo_pool_total_bytes() + sizeof(void *) > limit) {
        jbo_gc_collect(-1);
        if (jbo_pool_total_bytes() + sizeof(void *) > limit) return 0;
    }
    void **nq = realloc(ch->queue, new_bytes);
    if (!nq) return 0;
    ch->queue = nq;
    ch->q_cap = new_len;
    ch->queue[ch->q_len] = payload;
    ch->q_len = new_len;
    bit_store(&ch->queued_flag, 1);
    return 1;
}

static int chan_pop_queue_locked(JboChannel *ch, void **out_payload) {
    if (!ch->q_len) return 0;
    *out_payload = ch->queue[0];
    ch->queue[0] = NULL; /* explicitly zero consumed slot */
    if (ch->q_len > 1) {
        memmove(ch->queue, ch->queue + 1, (ch->q_len - 1) * sizeof(void *));
    }
    ch->q_len--;
    ch->queue[ch->q_len] = NULL; /* explicitly zero vacated tail slot */
    if (ch->q_len == 0) {
        free(ch->queue);
        ch->queue = NULL;
        ch->q_cap = 0;
        bit_store(&ch->queued_flag, 0);
    } else {
        void **nq = realloc(ch->queue, ch->q_len * sizeof(void *));
        if (nq) {
            ch->queue = nq;
            ch->q_cap = ch->q_len;
        }
    }
    return 1;
}

int jbo_chan_write(JboChannel *ch, void *payload) {
    if (!ch) return 0;
    chan_lock(ch);
    if (ch->closed) { chan_unlock(ch); return 0; }
    int ok = 0;
    if (!chan_is_full_locked(ch) && ch->q_len == 0) {
        ch->slot = payload;
        bit_store(&ch->send_bit, (uint8_t)(bit_load(&ch->send_bit) ^ 1));
        ok = 1;
    } else {
        ok = chan_push_queue_locked(ch, payload);
    }
    chan_unlock(ch);
    return ok;
}

int jbo_chan_read(JboChannel *ch, void **out_payload) {
    if (!ch || !out_payload) return 0;
    chan_lock(ch);
    if (!chan_is_full_locked(ch)) {
        if (ch->q_len == 0) { chan_unlock(ch); return 0; }
        int ok = chan_pop_queue_locked(ch, out_payload);
        chan_unlock(ch);
        return ok;
    }
    /* Consume published payload, explicitly zero slot, then ack by matching bit */
    *out_payload = ch->slot;
    ch->slot = NULL;
    uint8_t sb = bit_load(&ch->send_bit);
    bit_store(&ch->recv_bit, sb);
    /* Promote oldest queued message so FIFO ordering holds across bursts */
    if (ch->q_len > 0) {
        void *promoted = NULL;
        if (chan_pop_queue_locked(ch, &promoted)) {
            ch->slot = promoted;
            bit_store(&ch->send_bit, (uint8_t)(sb ^ 1));
        }
    }
    chan_unlock(ch);
    return 1;
}

void jbo_chan_free(JboChannel *ch) {
    if (!ch) return;
    chan_lock(ch);
    ch->slot = NULL;
    bit_store(&ch->send_bit, 0);
    bit_store(&ch->recv_bit, 0);
    bit_store(&ch->queued_flag, 0);
    if (ch->queue) {
        memset(ch->queue, 0, ch->q_cap * sizeof(void *));
        free(ch->queue);
        ch->queue = NULL;
    }
    ch->q_len = 0;
    ch->q_cap = 0;
    ch->closed = 1;
    chan_unlock(ch);
    chan_lock_destroy(ch);
}

#if defined(JBO_HAS_PTHREADS)
static void *os_thread_entry(void *arg) {
    JboThreadHandle *h = (JboThreadHandle *)arg;
    h->fn(h->id, &h->p2w, &h->w2p, h->ctx);
    return NULL;
}
#elif defined(JBO_HAS_WIN32_THREADS)
static DWORD WINAPI os_thread_entry(LPVOID arg) {
    JboThreadHandle *h = (JboThreadHandle *)arg;
    h->fn(h->id, &h->p2w, &h->w2p, h->ctx);
    return 0;
}
#endif

int jbo_thread_spawn(JboThreadHandle *h, int thread_id, JboWorkerFn fn, void *ctx) {
    if (!h || !fn) return 0;
    memset(h, 0, sizeof *h);
    h->id = thread_id;
    h->alive = 1;
    h->open_refs = 2;
    h->fn = fn;
    h->ctx = ctx;
    jbo_chan_init(&h->p2w);
    jbo_chan_init(&h->w2p);
#if defined(JBO_HAS_PTHREADS)
    if (pthread_create(&h->os_thread, NULL, os_thread_entry, h) != 0) {
        jbo_chan_free(&h->p2w);
        jbo_chan_free(&h->w2p);
        h->alive = 0;
        return 0;
    }
    h->started = 1;
    return 1;
#elif defined(JBO_HAS_WIN32_THREADS)
    HANDLE th = CreateThread(NULL, 0, os_thread_entry, h, 0, NULL);
    if (!th) {
        jbo_chan_free(&h->p2w);
        jbo_chan_free(&h->w2p);
        h->alive = 0;
        return 0;
    }
    h->os_thread = th;
    h->started = 1;
    return 1;
#else
    return 0;
#endif
}

int jbo_thread_join(JboThreadHandle *h) {
    if (!h || !h->started || h->joined) return 0;
#if defined(JBO_HAS_PTHREADS)
    pthread_join(h->os_thread, NULL);
#elif defined(JBO_HAS_WIN32_THREADS)
    if (h->os_thread) {
        WaitForSingleObject((HANDLE)h->os_thread, INFINITE);
        CloseHandle((HANDLE)h->os_thread);
        h->os_thread = NULL;
    }
#endif
    h->joined = 1;
    return 1;
}

typedef struct {
    char name[64];
    int handle_id;
    int is_worker;
    int alive;
    size_t scope_level;
} EndpointBinding;

static JboThreadHandle handles[MAX_THREADS];
static size_t nhandles;
static int next_thread_id = 1;

static EndpointBinding ep_bindings[MAX_THREADS * 2];
static size_t nep_bindings;

void threads_reset(void) {
    for (size_t i = 0; i < nhandles; ++i) {
        if (handles[i].alive) {
            if (handles[i].started && !handles[i].joined) jbo_thread_join(&handles[i]);
            jbo_chan_free(&handles[i].p2w);
            jbo_chan_free(&handles[i].w2p);
            handles[i].alive = 0;
        }
    }
    nhandles = 0;
    nep_bindings = 0;
    next_thread_id = 1;
}

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static EndpointBinding *find_ep(const char *name) {
    if (*name == '.') ++name;
    for (size_t i = nep_bindings; i > 0; --i)
        if (ep_bindings[i - 1].alive && !strcmp(ep_bindings[i - 1].name, name))
            return &ep_bindings[i - 1];
    return NULL;
}

static int emit_print_str(const char *text) {
    if (!reserve_instruction()) return 0;
    snprintf(messages[count], sizeof messages[0], "%s", text);
    code[count++] = (Instruction){PRINT, 0, 0, 0};
    return 1;
}

static int emit_print_u64(uint64_t v) {
    char buf[64];
    snprintf(buf, sizeof buf, "%llu", (unsigned long long)v);
    return emit_print_str(buf);
}

void threads_scope_leave(size_t level) {
    for (size_t i = nhandles; i > 0; --i) {
        JboThreadHandle *h = &handles[i - 1];
        if (!h->alive || h->scope_level < level) continue;
        if (h->started && !h->joined) jbo_thread_join(h);
        h->joined = 1;
        h->open_refs = 0;
        jbo_chan_free(&h->p2w);
        jbo_chan_free(&h->w2p);
        h->alive = 0;
    }
    for (size_t i = nep_bindings; i > 0; --i) {
        if (ep_bindings[i - 1].alive && ep_bindings[i - 1].scope_level >= level)
            ep_bindings[i - 1].alive = 0;
    }
}

int threads_is_stmt(const char *line) {
    if (!strncmp(line, "kansa", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "ciska", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "lanli", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "tcidu", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "penmi", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "ganlo", 5) && isspace((unsigned char)line[5])) return 1;
    return 0;
}

const char *threads_stmt(const char *line, size_t depth) {
    if (!strncmp(line, "kansa", 5) && isspace((unsigned char)line[5])) {
        if (nhandles >= MAX_THREADS || nep_bindings + 2 > MAX_THREADS * 2)
            return "too many thread handles";
        char hname[64];
        snprintf(hname, sizeof hname, "%s", line + 5);
        trim_ws(hname);
        if (hname[0] == '.') memmove(hname, hname + 1, strlen(hname));
        if (!hname[0]) return "expected handle name after kansa/thread";
        int hid = (int)nhandles++;
        JboThreadHandle *h = &handles[hid];
        memset(h, 0, sizeof *h);
        h->id = next_thread_id++;
        h->alive = 1;
        h->open_refs = 2;
        h->scope_level = depth;
        jbo_chan_init(&h->p2w);
        jbo_chan_init(&h->w2p);

        EndpointBinding *ep = &ep_bindings[nep_bindings++];
        memset(ep, 0, sizeof *ep);
        snprintf(ep->name, sizeof ep->name, "%s", hname);
        ep->handle_id = hid;
        ep->is_worker = 0;
        ep->alive = 1;
        ep->scope_level = depth;
        return NULL;
    }

    if (!strncmp(line, "ciska", 5) && isspace((unsigned char)line[5])) {
        const char *p = line + 5;
        while (isspace((unsigned char)*p)) ++p;
        const char *sp = p;
        while (*sp && !isspace((unsigned char)*sp)) ++sp;
        char name[64];
        size_t nl = (size_t)(sp - p);
        if (!nl || nl >= sizeof name) return "invalid endpoint name after ciska/write";
        memcpy(name, p, nl); name[nl] = 0;
        EndpointBinding *ep = find_ep(name);
        if (!ep) return "undefined thread endpoint in ciska/write";
        double val = 0;
        int is_bool = 0;
        const char *err = eval_expr(sp, depth, &val, &is_bool);
        if (err) return err;
        void *payload = (void *)(uintptr_t)(uint64_t)val;
        JboThreadHandle *h = &handles[ep->handle_id];
        JboChannel *ch = ep->is_worker ? &h->w2p : &h->p2w;
        if (!jbo_chan_write(ch, payload))
            return "thread mailbox write failed (closed or --max-memory exceeded)";
        return NULL;
    }

    if (!strncmp(line, "lanli", 5) && isspace((unsigned char)line[5])) {
        char name[64];
        snprintf(name, sizeof name, "%s", line + 5);
        trim_ws(name);
        EndpointBinding *ep = find_ep(name);
        if (!ep) return "undefined thread endpoint in lanli/poll";
        JboThreadHandle *h = &handles[ep->handle_id];
        JboChannel *ch = ep->is_worker ? &h->w2p : &h->p2w;
        return emit_print_str(jbo_chan_poll(ch) ? "true" : "false") ? NULL : "instruction storage exhausted";
    }

    if (!strncmp(line, "tcidu", 5) && isspace((unsigned char)line[5])) {
        char name[64];
        snprintf(name, sizeof name, "%s", line + 5);
        trim_ws(name);
        EndpointBinding *ep = find_ep(name);
        if (!ep) return "undefined thread endpoint in tcidu/read";
        JboThreadHandle *h = &handles[ep->handle_id];
        JboChannel *ch = ep->is_worker ? &h->w2p : &h->p2w;
        void *out = NULL;
        if (!jbo_chan_read(ch, &out)) return "thread mailbox is empty";
        return emit_print_u64((uint64_t)(uintptr_t)out) ? NULL : "instruction storage exhausted";
    }

    if (!strncmp(line, "penmi", 5) && isspace((unsigned char)line[5])) {
        char name[64];
        snprintf(name, sizeof name, "%s", line + 5);
        trim_ws(name);
        EndpointBinding *ep = find_ep(name);
        if (!ep) return "undefined thread endpoint in penmi/join";
        JboThreadHandle *h = &handles[ep->handle_id];
        if (h->started && !h->joined) jbo_thread_join(h);
        h->joined = 1;
        return NULL;
    }

    if (!strncmp(line, "ganlo", 5) && isspace((unsigned char)line[5])) {
        char name[64];
        snprintf(name, sizeof name, "%s", line + 5);
        trim_ws(name);
        EndpointBinding *ep = find_ep(name);
        if (!ep) return "undefined thread endpoint in ganlo/close";
        JboThreadHandle *h = &handles[ep->handle_id];
        ep->alive = 0;
        if (h->open_refs > 0) h->open_refs--;
        if (h->open_refs == 0 || !ep->is_worker) {
            if (h->started && !h->joined) jbo_thread_join(h);
            jbo_chan_free(&h->p2w);
            jbo_chan_free(&h->w2p);
            h->alive = 0;
        }
        return NULL;
    }

    return "invalid thread statement";
}
