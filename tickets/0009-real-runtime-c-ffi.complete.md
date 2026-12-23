# Real Runtime C FFI (`dlopen` + `libffi` + Callbacks)

## Summary
Add a real runtime C Foreign Function Interface (FFI) to `jbocc` so JBO programs can dynamically load shared libraries (e.g., `libglfw.so`, `libGL.so`, custom C `.so`/`.dylib`/`.dll`), bind C functions, structs, constants, and callbacks, and execute live C loops (such as opening and rendering an OpenGL window with GLFW3) directly from `.jbo` code.

Supersedes / subsumes the runtime callback trampoline scope in [0005-c-callback-runtime-trampoline.md](0005-c-callback-runtime-trampoline.md) by providing live C-to-JBO closures backed by `libffi`.

## Locked-In Design Decisions
- **Execution Engine**: Runtime `dlopen`/`dlsym` (POSIX) + `LoadLibrary`/`GetProcAddress` (Windows) FFI directly inside `jbocc`'s evaluator so `.jbo` files run live C loops immediately, with a clean C ABI boundary (`include/ffi_runtime.h` / `src/ffi_runtime.c`) that future native codegen can also target.
- **ABI Marshaling**: `libffi` as an optional CMake dependency (`JBOCC_HAS_LIBFFI=1`). Supports arbitrary C signatures, `float`/`double` SysV/Win64 ABI registers, structs by value/pointer (`ffi_type_struct`), varargs (`ffi_prep_cif_var`), and C-to-JBO closures (`ffi_closure_alloc` / `ffi_prep_closure_loc`). When built without `libffi`, `jbocc` compiles cleanly and emits a clear diagnostic if an FFI call is attempted.
- **Surface Syntax (Dual Path)**:
  1. Inline JBO syntax to load shared libraries, bind extern functions, and declare extern structs — exposed in both Lojban and English language packs (`lang/jbo.json` and `lang/en.json`).
  2. Updated `--bind-c` (`src/cimport.c`) generating live working FFI bindings instead of `xruti 0.` stubs (in both `libclang` and fallback header parser modes).
- **Value & Pointer Representation**: Tagged FFI value / opaque pointer representation (`ptr`, `i8`-`i64`, `u8`-`u64`, `f32`, `f64`, `bool`, `str`, `struct-buf`, `void`) alongside `eval_expr`, ensuring 64-bit pointers, `NULL`, C strings, and integer bit patterns are never corrupted by IEEE-754 `double` precision.
- **Ownership & Lifetime**:
  - C-originated pointers are non-GC'd borrowed/opaque handles by default (`from_c = 1, gc_enabled = 0`), with optional explicit release/free.
  - Strings and out-parameter buffers passed to C remain pinned for the duration of the call.
  - C-to-JBO `ffi_closure` trampolines are tracked in a runtime callback registry and remain alive until explicitly unregistered or program exit.
- **Capability Gating**: When invoked via the optional modular interpreter (`src/interp.c`), `dlopen`/`dlsym`/FFI dispatch must be gated by `JBO_CAP_FFI`.

## Requirements
1. **CMake & Dependency Discovery (`CMakeLists.txt`)**
   - Detect `libffi` via `pkg-config` or `find_path`/`find_library`.
   - Define `JBOCC_HAS_LIBFFI=1` and link `libffi` (plus `dl` on POSIX when needed).
   - Keep `libffi` optional so builds without `libffi-dev` still succeed and emit a clear runtime error on FFI use.
2. **Core FFI Runtime (`include/ffi_runtime.h`, `src/ffi_runtime.c`)**
   - Library loading/unloading (`dlopen`, `dlsym`, `dlclose`, `dlerror` / Win32 equivalents) with clear error reporting including library name and symbol name.
   - Tagged `FfiValue` type supporting `i8/i16/i32/i64`, `u8/u16/u32/u64`, `f32/f64`, `bool`, `ptr` (with `NULL` sentinel and equality/null checks), `str` (C NUL-terminated string), `void`, and `struct` buffers.
   - Cached `ffi_cif` preparation for bound functions (including variadic calls) and `ffi_type` descriptors for `extern-struct` layouts.
   - Out-parameter / scratch buffer helpers for C idioms like `glfwGetFramebufferSize(win, &w, &h)`.
   - C-to-JBO callback registry using `ffi_closure_alloc` / `ffi_prep_closure_loc`, preserving `from_c = 1, gc_enabled = 0` on pointer arguments passed into JBO callbacks.
3. **Evaluator & Language Integration**
   - Add FFI keywords to `lang/jbo.json`, `lang/en.json`, and `src/lang.c` (load library, extern function declaration, extern struct declaration, callback binding, `NULL` / pointer helpers).
   - Wire FFI declarations and live call dispatch into `src/arithmetic.c` / `src/main.c` evaluator without breaking existing compile-time evaluation or tests.
   - Support `gl`/`glfw` style render loops (`while !glfwWindowShouldClose(win) { glClear(...); glfwSwapBuffers(win); glfwPollEvents(); }`).
4. **Header Importer Upgrade (`src/cimport.c`)**
   - Replace `xruti 0.` stub output in `--bind-c` with real library load + extern function + extern struct + callback declarations.
   - Maintain compatibility with both `JBOCC_HAS_LIBCLANG` and `parse_fallback_header`.
5. **Examples & Documentation**
   - Ship a complete `examples/glfw3_window.jbo` (and/or `examples/glfw3_triangle/`) demonstrating library loading, window creation, error/key callbacks, `glClear`, `glfwSwapBuffers`, and `glfwPollEvents`.
   - Document FFI syntax, type mapping, ownership/lifetime rules, callback registration, and platform library names in `docs/`.

## Verification & Acceptance Criteria
- [ ] CMake builds cleanly both with and without `libffi-dev` installed (with `-Wall -Wextra -Wpedantic` and C11 strict).
- [ ] A self-contained C test shared library compiled during CTest exercises headless CI coverage for:
  - `dlopen`/`dlsym` success and missing-library/symbol error paths.
  - All primitive integer/unsigned/float/double/bool/string/void types.
  - Opaque pointer return, `NULL` checks, and `from_c = 1, gc_enabled = 0` ownership invariant.
  - Structs passed by value and by pointer, plus out-parameter buffers (`int *w, int *h`).
  - Live C-to-JBO callback invocations (e.g., `int (*fn)(int)` and pointer-bearing callback) receiving correct JBO return values.
- [ ] `--bind-c` generates live, runnable FFI bindings in both `libclang` and fallback parser modes.
- [ ] `examples/glfw3_window.jbo` runs against real `libglfw.so` + `libGL.so` when available on the host (skipped gracefully in headless CI without display/GLFW3).
- [ ] Existing CTest suite remains green.

## Environment Notes (Captured During Design)
- As of 2026-12-23, `libffi-dev` (`/usr/include/ffi.h`) and `glfw3`/`gl` (`pkg-config`) are not yet installed in this workspace environment. Install them (or test in an environment with them) to run the live `libffi` and GLFW3 verification checks.

---
<!-- Questions and clarifications log -->
- **2026-12-23 (/grill-me)**: Locked in runtime `dlopen`+`libffi` engine, dual inline+`--bind-c` syntax, tagged FFI value/pointer boundary, Lojban+English keyword packs, `from_c=1/gc_enabled=0` + closure registry lifetime contract, callback integration superseding 0005, and headless test `.so` + gated GLFW3 example for CI.
