# Zero-C FFI Helpers (`ffi_write_str`, `ffi_write_ptr`/`ffi_read_ptr`) & WebGL `gl` Shim

## Summary
Enable a downstream library to become **100% pure JBO** with **zero C files** — calling `libGL.so.1`, `libGLESv2.so.2`, and `libglfw.so.3` directly via `cpacu_sorcu` + `bartu_fancu` on desktop/Android and via built-in static shims on Emscripten/WebGL 1.0.

Follows up on [0012-wire-ffi-runtime-calls-for-jbogl.complete.md](0012-wire-ffi-runtime-calls-for-jbogl.complete.md) and [0013-webgl-emscripten-ffi-bridge-and-loop-fixes.complete.md](0013-webgl-emscripten-ffi-bridge-and-loop-fixes.complete.md).

## Why a Downstream Library Needs This
Right now a downstream library only keeps a thin C library (`jbogl_gl.c` / `jbogl_web_ffi.c`) for two reasons:
1. `glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length)` requires passing a pointer-to-string-pointer (`const char **`). `jbocc`'s built-in FFI buffer helpers currently include `ffi_write_i32`/`read_i32`, `ffi_write_f32`/`read_f32`, and `ffi_write_f64`/`read_f64`, but **no `ffi_write_str` or `ffi_write_ptr` / `ffi_read_ptr`**.
2. On Emscripten/WebGL 1.0, `jbocc` ships a built-in `glfw` shim (`src/ffi_web_glfw.c`), but no built-in `gl` / `gles2` shim, so a downstream library needed `src/jbogl_web_ffi.c` + `src/jbogl_gl.c` to register GL calls.

## Specific Requirements

### 1. Pointer & String Buffer Built-ins (`src/ffi_runtime.c`, `include/ffi_runtime.h`, `src/arithmetic.c`)
Add these minimal built-ins alongside `ffi_write_i32` / `ffi_write_f32` / `ffi_write_f64`:
- `ffi_write_str(buf, byte_offset, str)` — pins/interns `str` (using the existing `ffi_str_pool` in `src/arithmetic.c`) and writes its `const char *` pointer at `buf + byte_offset` (`sizeof(void *)` bytes). Returns `0` on failure / `1` on success (matching existing `ffi_write_*` helpers).
- `ffi_write_ptr(buf, byte_offset, ptr)` — writes a `void *` pointer value at `buf + byte_offset`.
- `ffi_read_ptr(buf, byte_offset)` — reads a `void *` pointer from `buf + byte_offset` and returns it as a `TY_PTR` (`from_c = 1, gc_enabled = 0`).
- Verify that passing an integer byte offset (e.g. `0`, `12`) to a `u64` parameter in `bartu_fancu` works cleanly for `glVertexAttribPointer(..., stride, offset)` and `glDrawElements(..., offset)` (or support `ffi_offset_ptr(base, offset)` if `ptr` is preferred).

### 2. Optional `u32` Convenience Helper (`jbo_val_u32` in `include/jbo_value.h`)
- Nice-to-have cleanup: `jbo_val_i32`, `jbo_val_f32`, `jbo_val_f64` exist, while `jbo_val_u32` was missing during `0013` testing. Adding it keeps host/static FFI wrappers uniform.

### 3. Built-in WebGL 1.0 `gl` Static Shim in Emscripten Builds (`src/ffi_web_glfw.c` or `src/ffi_web_gl.c`)
- Register a static `"gl"` library in `ffi_web_register_defaults(ctx)` under `#ifdef __EMSCRIPTEN__` covering the common portable GL / GLES2 / WebGL 1.0 subset:
  - `glViewport`, `glScissor`, `glClearColor`, `glClear`, `glEnable`, `glDisable`, `glCullFace`, `glDepthFunc`, `glDepthMask`, `glBlendFunc`, `glGetError`, `glGetString`
  - `glGenBuffers`, `glDeleteBuffers`, `glBindBuffer`, `glBufferData`, `glBufferSubData`
  - `glCreateShader`, `glDeleteShader`, `glShaderSource`, `glCompileShader`, `glGetShaderiv`, `glGetShaderInfoLog`
  - `glCreateProgram`, `glDeleteProgram`, `glAttachShader`, `glLinkProgram`, `glUseProgram`, `glGetProgramiv`, `glGetProgramInfoLog`
  - `glGetAttribLocation`, `glEnableVertexAttribArray`, `glDisableVertexAttribArray`, `glVertexAttribPointer`
  - `glGetUniformLocation`, `glUniform1i`, `glUniform1f`, `glUniform2f`, `glUniform3f`, `glUniform4f`, `glUniformMatrix4fv`
  - `glDrawArrays`, `glDrawElements`
- Also register the same `gl` functions under alias `"gles2"` (or match `libGL.so.1` / `libGLESv2.so.2`) so pure JBO a downstream library runs identically on WebGL 1.0 without any C files in a downstream library.

## Verification & Acceptance Criteria
- [x] `ffi_write_str`, `ffi_write_ptr`, and `ffi_read_ptr` work in `jbocc --run` and are covered by `tests/test-ffi.c`.
- [x] `downstream-library/examples/triangle/triangle.jbo` calls `libGL.so.1` + `libglfw.so.3` directly (zero `libjbogl.so`, zero C files in a downstream library) and renders the RGB triangle on Desktop OpenGL 3.3 Core.
- [x] `downstream-library/examples/triangle/triangle_gles2.jbo` calls `libGLESv2.so.2` + `libglfw.so.3` directly and renders the RGB triangle on OpenGL ES 2.0 / EGL.
- [x] The same pure-JBO code compiles/runs with `jbocc`'s Emscripten WebGL 1.0 build using the built-in `glfw` + `gl` static shims with zero C files from a downstream library.
- [x] Existing CTest suite remains green.

## Verification notes

All 9 CTest tests passed. Both the CMake Emscripten build and the playground script built successfully. Temporary one-frame copies of the desktop and EGL examples used glReadPixels before swapping. Headless Chrome ran the GLES2 example with the playground build under both aliases. All four runs returned matching RGB samples at the background (26, 31, 46), top (221, 88, 83), left (87, 217, 107) and right (87, 145, 211). Both WebGL runs reported GL_NO_ERROR.

---
<!-- Context & references -->
- **2026-12-23**: Created for a downstream library's transition to 100% pure JBO (zero C files in a downstream library).
