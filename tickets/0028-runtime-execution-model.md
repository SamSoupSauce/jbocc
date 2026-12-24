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

## Open questions
1. Is JBO-level loop speed a requirement? If so, set a benchmark and decide
   when B is needed. Measure A first.
2. Does `--run` keep its current tree-walking evaluator, or switch to the VM
   for a single execution path?
3. How are FFI libraries resolved in compiled output (static link, `dlopen`
   at run time, wasm imports)? Per target.
4. Where does the interpreter live: new `src/vm/` with its own tests, built as
   a static library per target.

## Plan
1. Define the bytecode and a reference interpreter; run it on the host.
2. Compile the existing language features to it; keep all current tests green.
3. Add FFI ops and host `dlopen` support.
4. Package the interpreter for wasm, then desktop targets (ticket 0027).
5. Benchmark; decide on option B for hot backends.

This repository must not depend on any downstream project; use generic test
fixtures.
