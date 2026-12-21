# Release jbocc v0.8.0

## Summary
Verify CI is green on `main`, finalize release notes covering all changes since `v0.7.1`, tag `v0.8.0`, and publish the GitHub Release for `SamSoupSauce/jbocc`.

## Requirements
- Confirm all CI matrix jobs pass on `main` (including fallback `cimport` and Emscripten `docs.yml` build).
- Draft release notes summarizing:
  - Verbal syntax (`sumji`/`vimcu`/`pilji`/`dilcu`/`tenfa`, `sepi`/`expects`, `minde`/`call`, `cmima`/`element`, verbal numbers)
  - Double-quoted strings with no quote escaping
  - C callback handles (`--bind-c` with `libclang` and fallback parser)
  - Global memory pool, per-type tables, real C pointers, recursive GC, `--max-memory`, `from_c`, `.garbage .collectible`, `judri`/`address of`
  - Native events (`JB-OCC-EVENT-001`) and raw threads/mailboxes (`JB-OCC-THREAD-002`)
  - Live WASM docs playground (`JB-OCC-WEB-003`) with `jbocc.wasm` (256 KB)
- Tag `v0.8.0` and push tag + publish release via `gh release create` (once `gh auth login` is complete).

## Verification & Acceptance Criteria
- [ ] All CI jobs green on `main`.
- [ ] Live playground verified at `samsoupsauce.github.io/jbocc/wiki/examples/functions/`.
- [ ] Tag `v0.8.0` pushed and release published on GitHub.

---
<!-- Questions and clarifications log -->
