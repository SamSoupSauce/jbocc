/*
 * Concurrent stress test for JB-OCC-THREAD-002 (real OS threads, mutex +
 * atomic alternating-bit mailbox, exact-fit elastic FIFO, explicit zeroing).
 */
#include "threads.h"
#include "compiler.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

/* Minimal stub satisfying threads.c's compile-time emit helper */
Instruction *code;
char (*messages)[128];
size_t count;
int reserve_instruction(void) { return 0; }
const char *eval_expr(const char *e, size_t d, double *o, int *b) {
    (void)e; (void)d; (void)o; (void)b;
    return "unused";
}

enum { TOTAL_MSGS = 10000 };

typedef struct {
    int seen_id;
    int count_received;
} WorkerCtx;

static void echo_worker(int thread_id, JboChannel *in_ch, JboChannel *out_ch, void *ctx) {
    WorkerCtx *wc = (WorkerCtx *)ctx;
    wc->seen_id = thread_id;
    int got = 0;
    while (got < TOTAL_MSGS) {
        if (!jbo_chan_poll(in_ch)) continue;
        void *payload = NULL;
        if (jbo_chan_read(in_ch, &payload)) {
            uintptr_t expected = (got % 7 == 0) ? 0 : (uintptr_t)(got + 1);
            CHECK((uintptr_t)payload == expected);
            CHECK(jbo_chan_write(out_ch, payload));
            ++got;
        }
    }
    wc->count_received = got;
}

int main(void) {
    JboThreadHandle h;
    WorkerCtx wc = {0, 0};

    CHECK(jbo_thread_spawn(&h, 42, echo_worker, &wc));

    /* Burst send TOTAL_MSGS including NULL (0) payloads while worker echoes concurrently */
    for (int i = 0; i < TOTAL_MSGS; ++i) {
        void *payload = (i % 7 == 0) ? NULL : (void *)(uintptr_t)(i + 1);
        CHECK(jbo_chan_write(&h.p2w, payload));
    }

    int echoed = 0;
    while (echoed < TOTAL_MSGS) {
        if (!jbo_chan_poll(&h.w2p)) continue;
        void *payload = NULL;
        if (jbo_chan_read(&h.w2p, &payload)) {
            uintptr_t expected = (echoed % 7 == 0) ? 0 : (uintptr_t)(echoed + 1);
            CHECK((uintptr_t)payload == expected);
            ++echoed;
        }
    }

    CHECK(jbo_thread_join(&h));
    CHECK(wc.seen_id == 42);
    CHECK(wc.count_received == TOTAL_MSGS);

    /* After draining, both mailbox slots and queues must be zeroed and empty */
    CHECK(h.p2w.slot == NULL && h.p2w.q_len == 0 && h.p2w.queue == NULL);
    CHECK(h.w2p.slot == NULL && h.w2p.q_len == 0 && h.w2p.queue == NULL);
    CHECK(!jbo_chan_poll(&h.p2w) && !jbo_chan_poll(&h.w2p));

    jbo_chan_free(&h.p2w);
    jbo_chan_free(&h.w2p);
    printf("threads_stress PASSED (%d bidirectional concurrent messages)\n", TOTAL_MSGS);
    return 0;
}
