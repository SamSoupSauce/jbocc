# Native Event Handling (JB-OCC-EVENT-001)

## Summary
Implement typed, deterministic, speakable event handling in `jbocc`, portable through the C backend and supporting both Lojban and English (`-il en`) input languages.

## Proposed Syntax (aligned with existing `jbocc` tokens)
Reuses existing tokens: `sepi`/`expects`, `du`/`is`, `e`/`and`, `be`/`with`, `gasnu`/`does`, `fanmo`/`end`. Adds 5 new tokens: `event`, `when`, `emit`, `receives`, `deferred` (with canonical Lojban equivalents to be finalized).

```text
# English (-il en)
event .temperature .changed expects .sensor is i32 and .temperature is f64.
when .temperature .changed receives .sensor and .temperature does
    print .temperature.
end when.
emit .temperature .changed with one and thirty-six.
emit .temperature .changed with one and thirty-six deferred.
```

## Requirements
- `event` declares a typed payload signature; `when` registers a handler; `emit` dispatches an occurrence.
- Support global and lexical scopes; local registrations expire automatically on scope exit, including early returns.
- Infer handler parameter types from the event signature; validate emission arity and types.
- Permit multiple handlers and emissions with no handlers. Handlers return no value to the emitter.
- Synchronous dispatch in registration order by default; explicit deferred dispatch via a bounded queue on constrained targets.
- Snapshot registrations at dispatch start; define safe handling of registrations invalidated during dispatch.
- Immutable payload bindings by default; define ownership and copying for reference-bearing values (integrated with `mempool`, `ref_count`, `from_c`, and `.garbage .collectible`).
- Support nested emissions with defined reentrancy and recursion limits.
- Hardware interrupt adapters enqueue notifications rather than execute arbitrary handlers in interrupt context.
- Normalize symbolic and spoken forms to equivalent semantics.

## Verification & Acceptance Criteria
- [ ] Typed declarations, zero/multiple arguments, invalid arity/types.
- [ ] Global/local handlers, shadowing, multiple registrations, cleanup on all exit paths.
- [ ] Deterministic ordering, nested emissions, registration changes during dispatch, no subscribers.
- [ ] Deferred FIFO behavior, queue overflow, expired registrations, payload lifetime.
- [ ] Equivalent spoken/symbolic syntax and C backend execution on host and representative MCU.

---
### Clarification Log
- **Agent:** How should we proceed with `JB-OCC-EVENT-001`?
- **User:** File it as `tickets/0001-native-event-handling.md` and align on open design decisions first.
- **Agent:** Which grammar convention should events use?
- **User:** Reuse existing `jbocc` tokens (`sepi`/`expects`, `du`/`is`, `e`/`and`, `be`/`with`, `gasnu`/`does`, `fanmo`/`end`) and add only `event`/`when`/`emit`/`receives`/`deferred`.

### Remaining Open Design Decisions
1. **Lojban keywords** *(proposed defaults — confirm before coding)*:
   - `fasnu` → `event` (happening / event)
   - `ca` → `when` (at the time when)
   - `mrilu` → `emit` (send / broadcast)
   - `cpacu` → `receives` (receives / obtains)
   - `denpa` → `deferred` (wait / deferred)
2. **Event naming:** Dotted multi-word names (`.temperature .changed`), matching functions & structs. *(Resolved)*
3. **Dispatch default & deferred queue policy:** Synchronous in registration order; deferred FIFO queue (`64` on host, `16` on MCU) drops newest with error/flag on overflow. *(Resolved)*
4. **Recursion / reentrancy limit:** Max nested `emit` depth `16` (matching `jbocc` loop nesting limit), error if exceeded. *(Resolved)*
5. **Payload ownership on deferred `emit`:** Retain refcount in `mempool` until drained (respecting `from_c` and `.garbage .collectible`); copy scalar values. *(Resolved)*

---
### Completion Summary
- **Ticket:** 0001-native-event-handling
- **Branch:** 0001-native-event-handling
- **Summary of Changes:**
  - Added `fasnu` (`event`), `ca` (`when`), `mrilu` (`emit`), `cpacu` (`receives`), and `denpa` (`deferred`) tokens to `src/lang.c`, `lang/en.json`, `lang/jbo.json`, and `docs/assets/jbo-highlight.js`.
  - Implemented `include/events.h` and `src/events.c` with typed declarations, handler registration with lexical `tu'e.`/`tu'u.` scope expiry, snapshot-safe synchronous dispatch (max nested emit depth `16`), bounded deferred FIFO queue (`64` host / `16` MCU, drop-newest error on overflow, `mempool` refcount retention until drained), and `mrilu .drain`.
  - Wired `events.c` into `CMakeLists.txt`, `src/source.c` (`fanmo ca`), and `src/main.c` (`event_is_stmt`, `event_scope_leave`, end-of-program `event_drain`).
  - Added `examples/events/events.jbo` and `jbocc-wiki/examples/events/Example-events.md`.
  - Added Lojban and English (`-il en`) regression tests in `tests/test-math.py`.
- **Files Modified / Added:**
  - `include/events.h`, `src/events.c`, `CMakeLists.txt`, `src/source.c`, `src/main.c`
  - `src/lang.c`, `lang/en.json`, `lang/jbo.json`, `docs/assets/jbo-highlight.js`
  - `examples/events/events.jbo`, `tests/test-math.py`
  - `tickets/0001-native-event-handling.complete.md`
- **Verification Results:**
  - `cmake --build build --config Release --parallel`: succeeded (0 warnings in `events.c`).
  - `ctest --test-dir build -C Release --output-on-failure`: **3/3 passed** (`compiler_regression`, `portable_wasm`, `math`).
  - `examples/events/events.jbo` runs cleanly (`36`, `40`).
