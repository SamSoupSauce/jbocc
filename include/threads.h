#ifndef LOJBAN_THREADS_H
#define LOJBAN_THREADS_H

#include <stddef.h>
#include <stdint.h>

/*
 * UNSAFE native raw threads and bidirectional mailboxes (JB-OCC-THREAD-002).
 *
 * WARNING: All payloads are raw void* values. No implicit copying, ownership
 * transfer, serialization, or pointee synchronization is performed.
 *
 * Each direction uses:
 *   - One single-slot mailbox (void *slot)
 *   - Two explicit signaling bits (send_bit, recv_bit) — 4 bits total across
 *     both directions, separate from native mutex internals.
 *   - Equal bits = empty; unequal bits = published message.
 *   - Sender writes payload, then toggles send_bit.
 *   - Receiver reads payload, explicitly zeroes slot, then sets recv_bit = send_bit.
 *   - Elastic FIFO backing queue (exact-fit grow, greedy shrink, respecting
 *     mempool --max-memory limit). Consumed queue slots are explicitly zeroed.
 */

void threads_reset(void);
int threads_is_stmt(const char *line);
const char *threads_stmt(const char *line, size_t depth);
void threads_scope_leave(size_t level);

/* C runtime API for stress tests and direct host usage. */
typedef struct JboChannel {
    void *slot;
    uint8_t send_bit;
    uint8_t recv_bit;
    void **queue;
    size_t q_len;
    size_t q_cap;
    int closed;
} JboChannel;

typedef struct JboThreadHandle {
    int id;
    int alive;
    int joined;
    int open_refs;
    size_t scope_level;
    JboChannel p2w; /* parent -> worker */
    JboChannel w2p; /* worker -> parent */
} JboThreadHandle;

int jbo_chan_write(JboChannel *ch, void *payload);
int jbo_chan_poll(const JboChannel *ch);
int jbo_chan_read(JboChannel *ch, void **out_payload);
void jbo_chan_free(JboChannel *ch);

#endif
