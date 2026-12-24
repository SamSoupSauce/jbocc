# WebGL / Emscripten FFI Bridge, Non-Blocking Frame Loop & Pure-JBO QoL Fixes

## Summary
Enable **pure `.jbo` programs** (specifically a downstream library and `examples/triangle/triangle.jbo`) to run identically in the **browser (WebGL 1.0 / GLSL ES 1.00 via Emscripten/WASM)** as they now do on desktop (GLFW3 + OpenGL 3.3 Core via `dlopen` + `libffi`).

Also bundles two small real-world issues discovered while running the live pure-JBO OpenGL triangle in a downstream library:
1. `cabna` loop iteration cap terminated the live render loop after ~27m 48s (~100,000 frames at 60 FPS).
2. `\n` escape sequences inside `"..."` string literals are passed literally instead of unescaped (breaking multiline GLSL shader strings).

Follows up on [0012-wire-ffi-runtime-calls-for-jbogl.complete.md](0012-wire-ffi-runtime-calls-for-jbogl.complete.md).

## Verified Baseline (Before This Ticket)
- a downstream library's pure-JBO desktop app (`downstream-library/examples/triangle/triangle.jbo`) compiles GLSL shaders (`vs_ok=0`, `fs_ok=0`, `link_ok=0`), opens a live GLFW3 + OpenGL 3.3 Core window, renders the RGB triangle at ~60 FPS, and exits cleanly with code `0`.
- a downstream library's C/WASM backend (`src/jbogl_gl.c` and `include/jbogl_scene.h`) already compiles cleanly with `emcc 3.1.69 -std=c11 -Wall -Wextra -sUSE_WEBGL2=0`.
- Running pure JBO directly in a browser WebGL canvas is blocked because `jbocc`'s FFI runtime currently depends on POSIX `dlopen`/`dlsym` + `libffi` and `cabna` loops block synchronously.

## Specific Requirements

### 1. Browser / Emscripten FFI Dispatch Table (`include/ffi_runtime.h`, `src/ffi_runtime.c`)
- Add an `#ifdef __EMSCRIPTEN__` (or host-registered dispatch table) backend to `ffi_runtime.c` so `cpacu_sorcu` / `bartu_fancu` bindings work **without `dlopen`/`libffi`** in WASM:
  - Allow statically or host-registered libraries and functions (e.g., `ffi_register_static_func(ctx, lib_alias, sym_name, fn)` or a JS-side dispatch registry via `EM_JS` / `Module.jboFfi`).
  - Keep the **exact same JBO call syntax and type signatures** (`i32`, `u32`, `f32`, `f64`, `str`, `ptr`, `void`, `null`, `ffi_alloc` / `ffi_write_f32` / `ffi_free`) so `.jbo` code needs zero platform branches.
  - Pre-bind (or expose via a thin Emscripten adapter) the `jbogl_*` C ABI (`jbogl_init`, `jbogl_viewport`, `jbogl_clear_color`, `jbogl_clear`, `jbogl_buffer_*`, `jbogl_shader_*`, `jbogl_program_*`, `jbogl_attrib_*`, `jbogl_uniform_*`, `jbogl_draw_*`, etc.) so `cpacu_sorcu jbogl "build-gl/libjbogl.so".` resolves seamlessly against the linked WASM a downstream library module on the web.
  - Provide a minimal `glfw` web shim (or canvas lifecycle hooks for `glfwInit`, `glfwWindowHint`, `glfwCreateWindow`, `glfwMakeContextCurrent`, `glfwSwapInterval`, `glfwWindowShouldClose`, `glfwSwapBuffers`, `glfwPollEvents`, `glfwDestroyWindow`, `glfwTerminate`) targeting `#canvas` via `emscripten_webgl_create_context` (`majorVersion = 1, minorVersion = 0`).

### 2. Non-Blocking Browser Frame Loop (`requestAnimationFrame` / `emscripten_set_main_loop`)
- A synchronous `cabna glfwWindowShouldClose(win) == 0 gasnu ... fanmo cabna.` loop blocks the browser main thread and never paints a frame.
- Add support in `jbocc`'s Emscripten runtime build for non-blocking frame execution (either via `-sASYNCIFY` yield inside `glfwSwapBuffers`/`glfwPollEvents` **or** a frame-callback mode using `emscripten_set_main_loop_arg`), keeping desktop `jbocc --run` behavior unchanged.
- Expose a clean single-canvas resize path so `jbogl_viewport` tracks the browser canvas dimensions.

### 3. Unlimited / Opt-Out `cabna` Loop Iteration Limit for Live FFI Apps
- Observed failure during live testing of `downstream-library/examples/triangle/triangle.jbo`:
  ```text
  line 139: loop iteration limit exceeded
  ```
  Triggered after **27m 48s** of continuous rendering at ~60 FPS (~100,000 iterations).
- Fix: raise or disable the `cabna` iteration limit when running live FFI/event loops under `jbocc --run` (or provide a flag like `--no-loop-limit` / auto-disable once any FFI library is loaded, while keeping a finite guard available for unit tests if desired).

### 4. Unescape Escape Sequences in String Literals
- Observed during testing:
  ```sh
  echo 'cusku "a\nb".' | ./build/jbocc --run -
  # Output: a\nb   (literal backslash + n, not newline)
  ```
- This caused multiline GLSL shader strings to fail with `JBOGL_ERR_SHADER_COMPILE` (`5`) until flattened to a single line.
- Fix: unescape standard C escapes (`\n`, `\r`, `\t`, `\\`, `\"`) when evaluating/passing `"..."` string literals in `src/arithmetic.c` / `src/source.c`.

## Verification & Acceptance Criteria
- [x] Building `jbocc` with `emcc` (`-sUSE_WEBGL2=0`) succeeds cleanly with zero `dlopen`/`libffi` link errors.
- [ ] `downstream-library/examples/triangle/triangle.jbo` (or an identical JBO entry point with zero C driver code) renders the RGB triangle on a browser `<canvas>` via WebGL 1.0 (GLSL ES 1.00) using the same `bartu_fancu` / `ffi_alloc` / `ffi_write_f32` API as desktop. (Static FFI dispatch table, `glfw` WebGL 1.0 shim, canvas resize, and weak `ffi_web_register_host` hook are in place; browser canvas verification happens when linked with a downstream library's WebGL bindings.)
- [x] Desktop `jbocc --run examples/triangle/triangle.jbo` continues to render identically and does **not** terminate with `loop iteration limit exceeded` after 100k+ frames.
- [x] `echo 'cusku "a\nb".' | ./build/jbocc --run -` outputs two lines (`a` then `b`).
- [x] Existing CTest suite remains green.

---
<!-- Context & references -->
- **2026-12-23**: Created from a downstream library after verifying the pure-JBO desktop GLFW3 + OpenGL 3.3 Core triangle window (all shaders `JBOGL_OK = 0`, live RGB triangle rendered, 27m 48s continuous run before hitting the `cabna` loop cap).
