# Formal Embedded Scripting Library & Internal JBO VM Function Pool (v0.9.0)

## Summary
Evolve the RFC-010 dynamic interpreter prototype (`src/interp.c` / `include/interp.h`) into a formal, zero-overhead-when-unused embedded scripting library (`libjbo_script.a`, public header `include/jbo_script.h`) for **v0.9.0**. The library uses its own compact internal JBO bytecode VM as the function pool, shares the tagged value model from [0009-real-runtime-c-ffi.md](0009-real-runtime-c-ffi.md), and is **only included/linked in binaries when explicitly imported by JBO code** (or embedded directly by a C host).

## Locked-In Design Decisions
- **Relationship to RFC-010 (Breaking Rename for v0.9.0)**:
  - Evolve `src/interp.c` into the formal embedded scripting library and **replace `include/interp.h` outright** with `include/jbo_script.h` (no legacy compat shim).
  - Preserve and refine the `JBO_CAP_*` transitive capability system and optional POSIX `fork()` isolation.
  - Update `tests/test-interp.c` and CMake targets accordingly.
- **Zero-Overhead Inclusion ("Only included in binaries if included by JBO code")**:
  - Track whether a compilation unit imports the scripting module in the compiler/driver.
  - Auto-include/link `libjbo_script.a` (and its symbols) **only** when `.jbo` code imports the scripting module; programs that do not import it have **zero** scripting VM code linked into the final binary.
  - Also build and install `libjbo_script.a` + `include/jbo_script.h` as a standalone embeddable C11 static library for C/C++ hosts.
- **Internal JBO Bytecode VM & Function Pool**:
  - Compact bytecode / instruction VM inside `libjbo_script.a` (no per-call source re-parsing).
  - Compiles JBO script functions (multi-arg parameters, local stack frames, arithmetic, conditionals, loops, returns, calls) directly into a **per-VM mutable function pool**.
  - Atomic hot-reload / redefinition when a function with the same name is recompiled into the pool (failed compilation leaves the previous slot intact).
  - Function pool management & introspection API: `has`, `list`, `unload`, `reset` (clears script state & function pool while preserving host bindings), plus both host→VM and VM→host multi-arg calls.
- **Shared Value Model & Capability-Gated FFI**:
  - Shares the tagged value representation (`i8`-`i64`, `u8`-`u64`, `f32`, `f64`, `bool`, `str`, `ptr`, `void`) with [0009-real-runtime-c-ffi.md](0009-real-runtime-c-ffi.md).
  - Multi-arg host function registration and invocation (`JboScriptValue` args + return value).
  - Any access to runtime C FFI (`dlopen`/`dlsym`/`libffi`) from inside a scripted VM is strictly gated on `JBO_CAP_FFI`.
- **Sandboxing & Resource Limits**:
  - Configurable per-VM **instruction-step budget (fuel)**, **max call-stack depth**, and **max VM memory cap** to guard against infinite loops, runaway recursion, and memory exhaustion on all platforms (including Windows, WASM, and MCU where `fork()` is unavailable).
  - Optional POSIX `fork()` child-process isolation retained as an additional boundary where supported.
- **Target Portability**:
  - Pure strict C11 (`-Wall -Wextra -Wpedantic`, zero mandatory OS dependencies).
  - Builds cleanly on native Linux/macOS/Windows, WebAssembly, and bare-metal targets (with bounded pools / optional custom allocator hooks).
- **Language Pack Integration**:
  - Expose scripting module import and VM/function-pool helpers in both `lang/jbo.json` and `lang/en.json`.

## Requirements
1. **Replace `include/interp.h` with `include/jbo_script.h`**
   - Versioned public API (`JBO_SCRIPT_VERSION_MAJOR/MINOR/PATCH`), `JboScriptVm`, `JboScriptValue` (aligned with `FfiValue` from ticket `0009`), `JboScriptLimits` (fuel, max stack depth, max bytes), optional custom allocator hooks, and `JBO_CAP_*` flags.
   - Remove `include/interp.h` and update all references in `CMakeLists.txt`, `src/`, and `tests/`.
2. **Bytecode Compiler & Internal VM (`src/jbo_script.c` + VM internals)**
   - Compact bytecode format supporting constants, locals, globals, arithmetic/comparison/logical ops, branches, loops, function calls (VM→VM and VM→host), and return.
   - Named per-VM function pool with atomic compile-and-swap hot-reload, `jbo_script_has_func`, `jbo_script_list_funcs`, `jbo_script_unload_func`, and `jbo_script_call`.
   - Enforce fuel budget, max call-stack depth, and memory cap inside the VM dispatch loop with clear structured error messages.
   - Preserve optional `fork()` isolated evaluation behind `#ifdef JBO_SCRIPT_HAS_FORK`.
3. **Conditional Linking / Tree-Shaking in `jbocc`**
   - Detect scripting module import in `src/driver.c` / `src/package.c` / `src/main.c`.
   - Emit/link `libjbo_script.a` symbols **only** when imported; verify with a symbol/size check that a normal `.jbo` binary without the import contains zero `jbo_script_*` symbols.
   - Build and export `libjbo_script.a` and `include/jbo_script.h` in `CMakeLists.txt` (with install rules).
4. **FFI Interop (depends on / aligns with Ticket 0009)**
   - Reuse the tagged value layout from `include/ffi_runtime.h` (or a shared `include/jbo_value.h`).
   - Reject C FFI calls from inside a VM lacking `JBO_CAP_FFI`.
5. **Tests & Documentation**
   - Comprehensive CTest suite (`tests/test-script.c`) covering:
     - Capability resolution & enforcement (including `JBO_CAP_FFI` rejection).
     - Bytecode compilation, multi-arg host↔VM calls, loops/branches, typed values (`int`, `float`, `double`, `bool`, `str`, `ptr`).
     - Function pool hot-reload (including failed recompile leaving the old function intact), `has`/`list`/`unload`, and `reset` preserving host bindings.
     - Fuel exhaustion, call-stack overflow, and memory-cap enforcement.
     - Independent VM instance isolation and optional POSIX `fork()` isolation.
     - Binary inclusion test confirming `jbo_script_*` symbols are **absent** when not imported and **present** when imported.
   - Update RFC/docs in `docs/` for v0.9.0 embedded scripting API and JBO import usage.

## Verification & Acceptance Criteria
- [ ] `include/interp.h` is fully replaced by `include/jbo_script.h` with zero stale references in the repo.
- [ ] `libjbo_script.a` builds cleanly in strict C11 (`-Wall -Wextra -Wpedantic`) with zero mandatory OS dependencies.
- [ ] A compiled `.jbo` program that does **not** import the scripting module contains zero `jbo_script_*` symbols (zero binary overhead).
- [ ] A compiled `.jbo` program that **does** import the scripting module links and executes the internal VM function pool successfully.
- [ ] All function-pool lifecycle, hot-reload, capability, resource-limit (fuel/stack/memory), and isolation tests pass in CTest.
- [ ] Existing CTest suite remains green.

---
<!-- Questions and clarifications log -->
- **2026-12-23 (/grill-me)**: Locked in evolving `src/interp.c` into formal `libjbo_script.a` for v0.9.0 with a breaking rename replacing `include/interp.h` -> `include/jbo_script.h`, auto-link-only-when-imported zero-overhead guarantee, compact internal bytecode VM function pool with atomic hot-reload/introspection, shared tagged values + `JBO_CAP_FFI` gating with ticket 0009, fuel/stack/memory limits on top of optional `fork()`, and pure C11 portability (native/WASM/MCU).
