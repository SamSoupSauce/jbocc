# Live C-to-JBO Runtime Callback Trampoline

## Summary
Extend `--bind-c` (`src/cimport.c`) so compiled native binaries can pass JBO functions as real C function pointers into C libraries (e.g., `qsort`, event loops, signal handlers).

## Requirements
- Generate typed C trampoline shims alongside `<out>.jbo` and `<out>.a` for C functions accepting function-pointer parameters.
- Ensure JBO functions passed as callbacks preserve the `from_c` / `.garbage .collectible` GC safety guarantees so C-owned pointers are never prematurely collected.
- Support both `libclang` AST parsing and the fallback header parser (`parse_fallback_header`).
- Document callback ownership, lifetime, and calling conventions.

## Verification & Acceptance Criteria
- [ ] A C library function expecting `int (*fn)(int)` invokes a compiled JBO callback and receives its return value.
- [ ] C-originated pointers passed into callbacks keep `from_c = 1, gc_enabled = 0`.
- [ ] Generated wrappers pass `jbocc --emit` and native link/run tests.
- [ ] CI passes with and without `libclang`.

---
<!-- Questions and clarifications log -->
