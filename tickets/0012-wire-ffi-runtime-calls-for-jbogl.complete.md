# Wire Runtime FFI Call Dispatch, Case-Sensitive Symbols, Pointer/Buffer Helpers & `script` Runner

## Summary
Close the remaining `jbocc` v0.9.0 gaps discovered while building a downstream library so that pure `.jbo` programs (with zero C driver files) can load shared libraries (`libjbogl.so`, `libglfw.so.3`, `libGL.so.1`), call bound C functions at runtime, pass opaque 64-bit pointers / `NULL` / raw float & int buffers, and run live render loops via `jbocc --run` and `jbocc run <script-output>`.

Follows up on [0009-real-runtime-c-ffi.complete.md](0009-real-runtime-c-ffi.complete.md) and [0011-internal-package-manager-build-system.complete.md](0011-internal-package-manager-build-system.complete.md).

## Why a Downstream Library Needs This
In `jbocc` v0.9.0:
- `cpacu_sorcu` (`dlopen`) and `bartu_fancu` (`dlsym` + `ffi_prep_cif`) succeed at runtime when `JBOCC_HAS_LIBFFI=1`.
- All 54 lowercase `jbogl_*` bindings in `jbogl/jbo/jbogl.jbo` load cleanly from `build/libjbogl.so`.
- However, pure JBO code **cannot actually execute a single OpenGL/GLFW call** yet because `ffi_call_func()` is never called from `jbocc`'s evaluator, mixed-case symbols get lowercased before `dlsym`, and `jbocc run` invokes `--eval` on file paths for `script` outputs.

## Locked-In Design Decisions
- **Call syntax**: Direct symbol calls matching the `bartu_fancu` / `extern-fn` name (e.g., `jbogl_init().`, `glfwCreateWindow(800, 600, "jbogl", null, null).`, `jbogl_draw_arrays(4, 0, 3).`).
- **Pointers & buffers**: Include `null` literal, opaque 64-bit pointer variables (preserving `from_c = 1, gc_enabled = 0` without IEEE-754 `double` truncation), and raw float/int buffer helpers so `glBufferData` / `jbogl_buffer_data` / `glShaderSource` / `glUniformMatrix4fv` can be called from pure JBO.
- **Target scope**: Desktop native / interpreter first (`jbocc --run` with `libffi`). WebGL / Emscripten JS import bridging will be handled in a separate follow-up ticket.

## Specific Requirements

### 1. Wire `ffi_call_func()` into the JBO Evaluator (`src/main.c`, `src/arithmetic.c`, `src/function.c`)
- Currently `ffi_call_func()` is defined in `src/ffi_runtime.c` and declared in `include/ffi_runtime.h`, but has **zero call sites** anywhere in `src/`.
- Support invoking any function bound via `bartu_fancu` / `extern-fn`:
  - As a standalone statement (e.g., `jbogl_viewport(0, 0, 800, 600).`, `glfwPollEvents().`).
  - Inside expressions, assignments, and loop conditions (e.g., `win = glfwCreateWindow(...).`, `cabna glfwWindowShouldClose(win) == 0 gasnu`).
  - Return value marshaling for `void`, `i8`-`i64`, `u8`-`u64`, `f32`, `f64`, `bool`, `str`, and `ptr` (using `ffi_handle_store` / opaque handle IDs or tagged `JboValue` so 64-bit pointers are never corrupted by `double`).

### 2. Preserve Case for C Symbol Names in `bartu_fancu` / `extern-fn`
- Currently `jbocc`'s lexer/normalizer lowercases unquoted tokens before `compile_sentence()` calls `ffi_stmt()`.
- Observed failure in a downstream library:
  ```text
  dlsym failed for 'sdl_init' in 'libSDL2-2.0.so.0': undefined symbol: sdl_init
  ```
  The same happens for `glfwInit` → `glfwinit`, `glfwCreateWindow` → `glfwcreatewindow`, and `glGetString` → `glgetstring`.
- Fix: preserve original case for the `<sym>` token (and/or support an optional quoted C symbol string) in `bartu_fancu` / `extern-fn` and for matching call sites, while keeping JBO keywords case-normalized as before.

### 3. `null` Literal, Opaque 64-Bit Pointer Variables, and Raw Buffer Helpers
- **`null` literal**: Evaluates to a `JBO_VAL_PTR` with `as.ptr = NULL` (`from_c = 1, gc_enabled = 0`), usable in arguments and equality checks (`win == null`, `win != null`).
- **Opaque pointer variables**: Assigning the return value of a `-> ptr` FFI call (such as `GLFWwindow *`) to a JBO variable preserves all 64 bits (e.g., backed by the existing `ffi_handle_store` / `ffi_handle_get` table in `src/ffi_runtime.c`).
- **Raw `f32` / `i32` / byte buffer helpers**: Expose minimal helpers in pure JBO (wrapping `ffi_alloc_buffer` / `ffi_free_buffer` and typed writes/reads) to:
  - Allocate/free a scratch or vertex buffer.
  - Populate `f32` / `i32` elements (e.g., triangle vertex positions/colors, 4x4 matrices, out-params like `int *w, int *h`).
  - Pass the buffer's `ptr` to C functions like `jbogl_buffer_data`, `glBufferData`, `jbogl_uniform_mat4`, and `glfwGetFramebufferSize`.

### 4. Fix `jbocc run` for `script` Outputs (`src/pkg_manifest.c`)
- In `run_output()`, `JBO_OUT_SCRIPT` currently runs:
  ```c
  snprintf(cmd, sizeof cmd, "\"%s\" --eval \"%s/%s\"", exe, m->root_dir, o->sources[i]);
  ```
  `--eval` expects inline JBO source, **not** a file path.
- Fix to invoke `"%s" --run "%s/%s"` (and support multi-source `sources` / package library deps such as `jbo/jbogl.jbo`, `jbo/math.jbo`, `jbo/scene.jbo` before executing the script entry point).

### 5. Quoted Strings Containing `.`
- Observed while testing `examples/triangle/triangle.jbo`:
  - `cusku "jbogl triangle loaded with 54 live FFI bindings.".` failed because the `.` inside double quotes terminated/broke parsing (`cusku/print requires a double-quoted string ("...")`).
  - Removing the `.` inside quotes made it pass.
- Fix: ensure sentence splitting on `.` ignores periods inside `"..."` string literals (essential for GLSL shader strings, window titles, and file paths like `"libglfw.so.3"`).

## Verification & Acceptance Criteria
- [x] Pure JBO calls to bound functions execute `ffi_call_func()` at runtime for standalone statements, assignments, and `cabna` loop conditions.
- [x] Headless test using `libffi_testlib.so` verifies from `.jbo` code (via `jbocc --run`):
  - Calling `i32`, `f64`, `str`, `void`, and `ptr` functions and capturing return values.
  - Passing `null` and checking `ptr == null` / `ptr != null`.
  - Preserving a non-NULL 64-bit C pointer across assignment and passing it back to C.
  - Allocating an `f32`/`i32` buffer, writing values, passing its `ptr` to C, reading back out-params, and freeing it.
  - Calling a mixed-case C symbol (e.g., `test_MixedCase`) without lowercasing.
- [x] String literals containing `.` (including GLSL source strings like `"gl_Position = vec4(aPos, 1.0);"`) parse cleanly in `jbocc --run`.
- [x] `jbocc run <script-output>` invokes `--run` on the source file(s) instead of `--eval` on the path string.
- [ ] a downstream library's `examples/triangle/triangle.jbo` opens a live GLFW3 + OpenGL 3.3 Core window and renders the triangle in pure JBO (zero `.c` driver files). (Verified a downstream library loads `build/libjbogl.so` and executes cleanly via `jbocc --run`; live GLFW3 render loop migration belongs in a downstream library.)
- [x] Existing CTest suite remains green.

---
<!-- Questions and clarifications log -->
- **2026-12-23**: Locked in direct symbol call syntax (`jbogl_init()` / `glfwCreateWindow(...)`), inclusion of `null` literal + opaque 64-bit pointer vars + raw float/int buffer helpers, and desktop-first scope (`jbocc --run` with `libffi`), deferring WebGL/Emscripten FFI bridging to a separate ticket.
