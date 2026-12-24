# Cross-compile programs that call FFI functions

Compiling (`-S`, `-c`, `--wasm`) a program whose function bodies call FFI
functions (`ffi_alloc`, `ffi_read_i32`, `glGenBuffers`, ...) fails with
`line N: unexpected text in function body`. FFI works only under `--run`,
where the compiler itself calls `dlopen`/libffi on the host.

Before this ticket, `-S -t <other>` executed FFI statements on the host at
compile time (opening windows and looping). It now skips them when
cross-compiling (`src/main.c`), so it fails fast instead of hanging.

## Scope
1. Add FFI instructions (library load, symbol call, memory read/write) to the
   instruction set in `code[]`.
2. Accept FFI calls in function bodies (`function_line` in `src/arithmetic.c`).
3. Lower them per backend, in this order:
   1. WebAssembly: emit imports for `gl`/`gles2`/`glfw` (Emscripten shims exist).
   2. `linux-x64`, `windows-x64`: dynamic symbol resolution.
   3. Remaining desktop targets. Android stays build-only.

## Acceptance
- A program using `cpacu_sorcu` plus FFI calls in `fancu` bodies compiles with
  `-c -t <target>` and `--wasm=OUT` without running any host FFI call.
- Cross-compiling finishes in well under a second for small programs.

## Notes
- This repository must not depend on any downstream project. Use generic
  test fixtures with a small test library.

## Findings (2026-12-24)
- `src/wasm.c` is only ~70 lines. It runs `execute()` at compile time, collects
  the printed lines, and emits a module whose `run()` calls `env.write` once
  with that text. There is no program logic in the output.
- The instruction set (`Instruction {op, verb, x, y}`) has no variables,
  arithmetic, calls, branches or loops. All of that is evaluated by the
  compiler itself at compile time.
- So FFI support cannot be added as one more opcode. A program like a render
  loop needs a runtime execution model first: either a bytecode VM embedded in
  the output, or real codegen for calls, variables and control flow.
- Do that as a separate design ticket, then implement FFI imports on top of it.
