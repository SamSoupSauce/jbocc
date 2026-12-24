# Repository Audit (v0.9.4)

Full audit of `jbo-org/compiler` at `b885277` (v0.9.4).

## Verified State
- `ctest --output-on-failure`: **11/11** tests pass.
- `build/jbo` and `build/jbocc` (compat copy) both build cleanly.
- `stdlib/` contains 20 packages (`base64`, `bytes`, `crypto`, `css`, `csv`,
  `env`, `html`, `http`, `io`, `json`, `math`, `net`, `serialization`,
  `signals`, `socket`, `time`, `tls`, `unix`, `xml`, `yaml`).
- `docs/stdlib.md` documents all `stdlib/` packages, structs, functions, and
  FFI bindings.

## Findings & Suggested Improvements
1. **`stdlib/crypto/jbo.package.json` validation failure:**
   - `jbo validate --manifest stdlib/crypto/jbo.package.json` fails with
     `Validation error: output.sources must be a string array`.
   - Fix: inspect `src/pkg_manifest.c` array-length/parser limits or split
     `crypto` into smaller outputs.
2. **Manifest `author` warnings:**
   - All `stdlib/*/jbo.package.json` manifests emit
     `Warning: author 'jbo-org' SHOULD be an email address`.
   - Fix: update `"author"` to an email address (e.g. `dev@jbo-org.example` or
     the maintainer email).
3. **Ticket 0031 (`honor-unlimited-operator-overloads.md`):**
   - Ticket 0031 is still open while 0030 and 0032 are implemented. Verify
     whether operator overloads still have a separate call/recursion ceiling.
4. **Compiler warning in `src/main.c`:**
   - `resolve_target_runtime` emits a `-Wformat-truncation` warning on `snprintf`.
   - Fix: size the buffer or check truncation explicitly.
5. **Cross-compile FFI & `--run` unification (Tickets 0027 & 0028):**
   - `jbo_vm` + `vm_lower` + `--vm` + `--ffi-pack`/`--ffi-shared` are wired,
     but `--run` still uses the legacy evaluator and `jbo_vm` does not yet
     support structs/arrays/events/threads.
6. **Legacy `wiki/` directory in compiler repo:**
   - `wiki/` still exists in `jbo-org/compiler` even though `jbo-org/wiki` is
     now its own repository.

## Open Questions
1. Should `stdlib/crypto` be split into sub-outputs or should `pkg_manifest.c`
   raise its `sources` array limit?
2. Should `wiki/` be removed from `jbo-org/compiler` now that `jbo-org/wiki`
   is live?
3. What email address should `stdlib/*/jbo.package.json` use for `"author"`?
4. Is `v0.9.4` tag ready to be moved to `b885277` (or cut `v0.9.5` after
   fixing `crypto` validation)?
