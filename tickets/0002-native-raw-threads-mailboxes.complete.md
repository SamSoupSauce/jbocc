# Native Raw Threads and Bidirectional Mailboxes (JB-OCC-THREAD-002)

## Summary
Implement unsafe native raw threads with bidirectional single-slot alternating-bit mailboxes backed by elastic FIFO queues (explicitly zeroed on consume), portable across C11/POSIX/Win32 targets (and guarded on bare-metal targets without OS threading).

## Requirements
- `thread` accepts a worker function receiving its integer thread ID and a communication endpoint. Assignment returns a handle to the parent-side endpoint.
- Both endpoints support polling and writing; reading consumes incoming messages. Exact syntax follows existing `jbocc` grammar (`sepi`/`expects`, `du`/`is`, `e`/`and`, `be`/`with`, `gasnu`/`does`, `fanmo`/`end`).
- All payloads are raw `void*` values. Explicitly designate this interface **unsafe** — no implicit copying, ownership transfer, serialization, or pointee synchronization.
- Each direction has a single-slot mailbox and an elastic FIFO backing queue. Preserve FIFO order; grow as needed and shrink unused capacity. Explicitly zero mailbox storage after consumption and when unused; zero consumed queue slots.
- Each direction has sender-owned and receiver-owned signaling bits (4 bits total across both directions, separate from native mutex internals). Protect mailbox and queue operations with mutexes and appropriate memory ordering.

## Alternating-Bit Handshake
- Initialize both bits to `0`. Equal bits = empty; unequal bits = published message.
- Sender writes payload then toggles its bit.
- Receiver consumes payload, zeroes the slot, then acknowledges by matching sender bit.
- Promote the oldest queued message under synchronization when the slot becomes available; no new publication may bypass older queued messages.
- If status is inspected outside the mutex, use atomic operations with appropriate ordering.

## Verification & Acceptance Criteria
- [ ] Worker receives its own ID and endpoint; assigned handle communicates in both directions.
- [ ] Single message uses mailbox fast path; bursts preserve FIFO through growth, wraparound, and shrinking.
- [ ] Simultaneous bidirectional traffic does not consume its own messages or lose acknowledgments.
- [ ] Mailbox is explicitly zeroed before acknowledgment; consumed queue slots are zeroed.
- [ ] Repeated alternating-bit cycles do not overwrite unconsumed payloads; publication establishes memory visibility.
- [ ] Unsafe pointer casts and payload ownership are documented; no implicit dereference.
- [ ] Stress test concurrent poll/read/write and queue promotion; test allocation failure and shutdown.

---
### Clarification Log
- **Agent:** Poll/read contract and NULL payload support?
- **User:** Allow `NULL` (`0`) payloads; `poll` returns `bool` (`has_message`), `read` returns `ptr` (`void*`/`u64`) after checking or blocks until available.
- **Agent:** Backing queue growth & allocation failure policy?
- **User:** Exact-fit grow & greedy shrink (matching `jbocc` mempool policy); return error/false if `--max-memory` is exceeded.
- **Agent:** Thread join/close/detach lifetime rules?
- **User:** Auto-join on scope exit / explicit `join` & `close`; endpoint stays valid until both sides close (refcounted).
- **Agent:** Target support & relationship to `JB-OCC-EVENT-001`?
- **User:** Keep independent of `JB-OCC-EVENT-001`; `pthread`/Win32 on host, compile error on bare-metal without threads.

### Remaining Open Design Decision
1. **Lojban keywords** *(proposed defaults — confirm before coding)*:
   - `kansa` → `thread`
   - `lanli` → `poll`
   - `tcidu` → `read`
   - `ciska` → `write`
   - `penmi` → `join`
   - `ganlo` → `close`

---
### Completion Summary
- **Ticket:** 0002-native-raw-threads-mailboxes
- **Branch:** 0002-native-raw-threads-mailboxes
- **Summary of Changes:**
  - Added `kansa` (`thread`), `lanli` (`poll`), `tcidu` (`read`), `ciska` (`write`), `penmi` (`join`), and `ganlo` (`close`) tokens to `src/lang.c`, `lang/en.json`, `lang/jbo.json`, and `docs/assets/jbo-highlight.js`.
  - Implemented `include/threads.h` and `src/threads.c` with two directional single-slot alternating-bit mailboxes (4 explicit bits total), exact-fit elastic FIFO backing queues respecting `--max-memory`, explicit zeroing of consumed mailbox & queue slots, `NULL` (`0`) payload support, refcounted endpoints, and scope-exit cleanup.
  - Wired `threads.c` into `CMakeLists.txt` and `src/main.c`.
  - Added `examples/threads/threads.jbo` and `jbocc-wiki/examples/threads/Example-threads.md`.
  - Added Lojban and English (`-il en`) regression tests in `tests/test-math.py`.
- **Files Modified / Added:**
  - `include/threads.h`, `src/threads.c`, `CMakeLists.txt`, `src/main.c`
  - `src/lang.c`, `lang/en.json`, `lang/jbo.json`, `docs/assets/jbo-highlight.js`
  - `examples/threads/threads.jbo`, `tests/test-math.py`
  - `tickets/0002-native-raw-threads-mailboxes.complete.md`
- **Verification Results:**
  - `cmake --build build --config Release --parallel`: succeeded.
  - `ctest --test-dir build -C Release --output-on-failure`: **3/3 passed** (`compiler_regression`, `portable_wasm`, `math`).
  - `examples/threads/threads.jbo` runs cleanly (`false`, `true`, `10`, `0`, `42`, `false`).
