# Design: a runtime execution model for compiled programs

Blocks [0027](0027-cross-compile-ffi.md). Today the compiler runs the whole
program at compile time and the output only prints recorded text. Compiled
programs cannot have variables, loops, function calls or FFI at run time.

## Goal
Compiled output executes the program at run time, including FFI calls into
native libraries (and WebAssembly imports), on all desktop targets and wasm.

## Option A: embedded bytecode interpreter
- Compile the program to a compact bytecode (variables, arithmetic, calls,
  branches, loops, FFI call, memory read/write).
- Ship a small C interpreter, built once per target, and link it into the
  output with the bytecode as data.
- Pros: one implementation covers every target, including wasm and the
  non-desktop targets; the compiler stays simple; fastest to build.
- Cons: interpreted speed. Estimated 5-50 ns per op, so negligible for code
  that mostly calls native libraries, but 10-50x slower than native for tight
  JBO loops (unmeasured). Adds tens of KB to the output.

## Option B: real code generation per backend
- Lower the program to an IR and emit real instructions on each backend.
- Pros: native speed; no interpreter in the output.
- Cons: every one of the ~78 backends needs calls, stack/frames, branches,
  and FFI calling conventions. Months of work; high regression risk.

## Option C: hybrid
- Ship option A first for all targets, then add real code generation to the
  hot backends (`linux-x64`, `windows-x64`, `macos-arm64`, wasm) later.
- The bytecode doubles as the IR for option B.

## Recommendation
Option C. Start with A.

## Decisions (2026-12-24)
- **Approach:** option C. Build A first, add native codegen to hot backends later.
- **Speed:** JBO-level loop speed is a requirement; benchmark A early.
- **`--run`:** switches to the VM, so there is one execution path.
- **FFI libraries in output** (new flags):
  - `--ffi-pack`: statically link the FFI libraries into the output.
  - `--ffi-shared`: load libraries from the executable's own directory
    ("look right next to me"), never from `PATH`/`LD_LIBRARY_PATH`. Resolve
    the executable's directory at run time (`/proc/self/exe` or
    `_NSGetExecutablePath` on Unix, `GetModuleFileName` on Windows) and
    `dlopen`/`LoadLibrary` by absolute path, so nothing needs `PATH` set. Works
    on Unix and Windows.
- **Interpreter location:** inside the `jbo` binary itself. The VM is part of
  `jbo`; there is no separate runtime library.

### Resolved (2026-12-24)
- **Runtime for a target:** built on demand when needed. Only FFI-using builds need it.
- **Static libraries for `--ffi-pack`:** found the same way FFI libraries are
  already found (`cpacu_sorcu` declarations, package manifest, `JBO_PACKAGE_PATH`).
- **Two output modes:**
  1. *No FFI:* unchanged. Same tiny output as today, with no interpreter and no
     bytecode. Nothing in the existing backends changes.
  2. *FFI (`--ffi-pack` or `--ffi-shared`):* compile the program to bytecode and
     build the output from the `jbo` runtime (VM plus the FFI interface) for the
     target. Intended for larger machines: PC, Android, and probably web.
     Small and bare-metal targets are never given the VM.
- Using FFI without either flag is an error that names the two flags.

### Still to design
- On-demand runtime build: toolchain discovery per target, caching, and a clear
  error when the toolchain is missing.
- Size budget for the FFI-enabled `jbo` runtime.

## Plan
1. Define the bytecode and a reference interpreter; run it on the host.
2. Compile the existing language features to it; keep all current tests green.
3. Add FFI ops and host `dlopen` support.
4. Package the interpreter for wasm, then desktop targets (ticket 0027).
5. Benchmark; decide on option B for hot backends.

This repository must not depend on any downstream project; use generic test
fixtures.
