#ifndef LOJBAN_THREADS_H
#define LOJBAN_THREADS_H

#include <stddef.h>
#include <stdint.h>

#if !defined(__STDC_NO_ATOMICS__) && !defined(_MSC_VER)
#include <stdatomic.h>
#define JBO_ATOMIC_U8 _Atomic uint8_t
#else
#define JBO_ATOMIC_U8 volatile uint8_t
#endif

#if defined(_WIN32)
#define JBO_HAS_WIN32_THREADS 1
#elif !defined(__EMSCRIPTEN__) && !defined(JBOCC_MCU)
#define JBO_HAS_PTHREADS 1
#include <pthread.h>
#endif

/*
 * UNSAFE native raw threads and bidirectional mailboxes (JB-OCC-THREAD-002).
 *
 * WARNING: All payloads are raw void* values. No implicit copying, ownership
 * transfer, serialization, or pointee synchronization is performed.
 *
 * Each direction uses:
 *   - One single-slot mailbox (void *slot)
 *   - Two explicit atomic signaling bits (send_bit, recv_bit) — 4 bits total
 *     across both directions, separate from native mutex internals.
 *   - Equal bits = empty; unequal bits = published message.
 *   - Sender writes payload, then toggles send_bit (release).
 *   - Receiver reads payload, explicitly zeroes slot, then sets recv_bit = send_bit.
 *   - Native mutex (pthread_mutex_t / CRITICAL_SECTION) guards mailbox + queue.
 */

void threads_reset(void);
int threads_is_stmt(const char *line);
const char *threads_stmt(const char *line, size_t depth);
void threads_scope_leave(size_t level);

typedef struct JboChannel {
    void *slot;
    JBO_ATOMIC_U8 send_bit;
    JBO_ATOMIC_U8 recv_bit;
    JBO_ATOMIC_U8 queued_flag; /* lock-free poll hint for non-empty backing queue */
    void **queue;
    size_t q_len;
    size_t q_cap;
    int closed;
    int lock_init;
#if defined(JBO_HAS_PTHREADS)
    pthread_mutex_t lock;
#elif defined(JBO_HAS_WIN32_THREADS)
    void *win_cs; /* CRITICAL_SECTION* allocated lazily to avoid pulling windows.h */
#endif
} JboChannel;

struct JboThreadHandle;
typedef void (*JboWorkerFn)(int thread_id, JboChannel *in_ch, JboChannel *out_ch, void *ctx);

typedef struct JboThreadHandle {
    int id;
    int alive;
    int joined;
    int started;
    int open_refs;
    size_t scope_level;
    JboChannel p2w; /* parent -> worker */
    JboChannel w2p; /* worker -> parent */
    JboWorkerFn fn;
    void *ctx;
#if defined(JBO_HAS_PTHREADS)
    pthread_t os_thread;
#elif defined(JBO_HAS_WIN32_THREADS)
    void *os_thread;
#endif
} JboThreadHandle;

int jbo_chan_init(JboChannel *ch);
int jbo_chan_write(JboChannel *ch, void *payload);
int jbo_chan_poll(const JboChannel *ch);
int jbo_chan_read(JboChannel *ch, void **out_payload);
void jbo_chan_free(JboChannel *ch);

int jbo_thread_spawn(JboThreadHandle *h, int thread_id, JboWorkerFn fn, void *ctx);
int jbo_thread_join(JboThreadHandle *h);

#endif
