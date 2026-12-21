# Real OS Threads and Concurrent Mailbox Stress Tests

## Summary
Upgrade `src/threads.c` (`JB-OCC-THREAD-002`) from single-threaded mailbox testing to real OS threads (`pthread` on Linux/macOS, Win32 threads on Windows) with mutex + atomic signaling bits and concurrent stress tests.

## Requirements
- Spawn real OS worker threads via `pthread_create` (POSIX) / `CreateThread` (Win32) passing each worker its integer thread ID and worker-side `JboChannel` endpoint.
- Protect mailbox slot and elastic FIFO backing queue operations with a native mutex (`pthread_mutex_t` / `CRITICAL_SECTION`) separate from the 4 explicit alternating signaling bits (`send_bit`, `recv_bit` per direction).
- Use C11 `_Atomic` (with acquire/release ordering) for lock-free `poll` status inspection outside the mutex.
- Compile-time error or clean unsupported diagnostic on bare-metal targets without OS threading.
- Preserve exact-fit growth, greedy shrinking, explicit zeroing before acknowledgment, and `--max-memory` enforcement.

## Verification & Acceptance Criteria
- [ ] Worker receives its own integer ID and communicates bidirectionally with parent concurrently.
- [ ] Repeated alternating-bit cycles never overwrite unconsumed payloads or lose acknowledgments.
- [ ] Mailbox slot and consumed queue slots are explicitly zeroed before acknowledgment.
- [ ] Stress test concurrent `poll`/`read`/`write` and queue promotion under high message rates.
- [ ] Clean build and passing CTest on Linux/macOS/Windows.

---
<!-- Questions and clarifications log -->
