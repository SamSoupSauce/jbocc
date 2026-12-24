# Internal Package Manager & Build System (`jbo.package.json`) (v0.9.0)

## Summary
Add an internal package manager and build system directly inside `jbocc` for **v0.9.0**. Packages are addressed in `<sitename>/<provider>/<package>` format (e.g., `github.com/example-org/widgets`), imported in `.jbo` code via `require <package>`, described by a strictly validated `jbo.package.json` manifest at the repo root, and built into `program`, `library`, `script`, or `shell` outputs with full C library and JBO library dependency support.

## Core Requirements (User Specification)
1. **Package coordinate format**: `<sitename>/<provider>/<package>` (e.g., `github.com/example-org/widgets`).
2. **Source-level import**: `require <package>` in `.jbo` files (e.g., `require github.com/example-org/widgets`).
3. **Manifest file**: `jbo.package.json` at the root of the repository with a strict, sane schema requiring:
   - `name`: `alphanum-or-hyphenated-slug` (`^[a-z0-9]+(-[a-z0-9]+)*$`).
   - `author`: any string (SHOULD be an email address; emit a warning — not a hard error — if it does not look like an email).
   - `version`: string strictly matching `n.n.n` (e.g., `0.9.0`, `1.2.3`) — **no other version schemas allowed** (reject `v`-prefixes, pre-release tags, build metadata, 2-part versions, etc.).
   - `outputs`: array of output definitions.
4. **Output types**: Each entry in `outputs` must have `type` set to one of:
   - `program` — build an executable binary.
   - `library` — build a static library (`.a` / `.lib`).
   - `script` — execute JBO code directly.
   - `shell` — run a shell command.
5. **Sources validation**: `sources` in any output must be a string array. When `type` is `program`, `library`, or `script`, every entry in `sources` must reference an existing file or a directory containing at least one file (directories expand to their source files).
6. **Dependency declarations**: Outputs must be able to declare any needed C libraries, JBO libraries, and other build/link dependencies.

## Locked-In Design Decisions
- **Remote Fetching & Cache**: Shell out to `git clone --depth 1` / `git fetch` into a local cache (`~/.cache/jbocc/pkg/<sitename>/<provider>/<package>/<version>`, overridable via `JBO_PKG_CACHE`) with a `jbo.lock` lockfile pinning resolved versions and exact commit hashes. Zero new HTTP/TLS dependencies in `jbocc`.
- **CLI Subcommands (Single Binary)**: Integrate into `jbocc` as subcommands:
  - `jbocc init` — scaffold a valid `jbo.package.json`.
  - `jbocc validate` — parse and strictly validate `jbo.package.json` (and verify `sources` exist).
  - `jbocc fetch` — fetch all dependencies declared in `jbo.package.json` / `require` statements and write `jbo.lock`.
  - `jbocc build [output-name]` — build one or all outputs (topologically ordered across JBO deps).
  - `jbocc run [output-name]` — build (if needed) and run a `program`, `script`, or `shell` output.
- **JSON Parsing & Schema**: Built-in minimal strict C11 JSON parser + validator inside `jbocc` (`include/pkg_manifest.h`, `src/pkg_manifest.c`), plus published JSON Schema at `schema/jbo.package.schema.json` (matching the existing `schema/language.schema.json` convention).
- **Namespace Integration**: `require <sitename>/<provider>/<package>` (with optional `@n.n.n` exact pin) resolves external repositories and integrates cleanly with existing `girzu`/`pilno` namespaces in `src/package.c`. Add a Lojban keyword alias in `lang/jbo.json` while keeping `require` in `lang/en.json` / default.
- **Version Pinning**: Package versions in `jbo.package.json` are strictly `n.n.n`. `require` and `jbo_deps` accept an optional `@n.n.n` exact version pin (otherwise resolving the highest `n.n.n` git tag or default branch HEAD and locking it in `jbo.lock`).
- **Dependency Fields**: Support both an optional top-level `dependencies` map and per-output fields:
  - `jbo_deps`: array of `<sitename>/<provider>/<package>` (optional `@n.n.n` or local path override).
  - `c_libs`: array of C library names (resolved via `pkg-config` when available, falling back to `-l<name>` and ticket `0009` runtime FFI search paths).
  - `include_dirs`, `c_flags`, `link_flags`: optional string arrays.
- **`shell` Output Safety**: Root package `shell` outputs execute directly when invoked. `shell` outputs belonging to fetched third-party dependencies are **blocked unless `--allow-shell` is passed**, preventing silent arbitrary command execution during `fetch`/`build`.
- **Cross-Ticket Integration**:
  - Ticket [0009-real-runtime-c-ffi.md](0009-real-runtime-c-ffi.md): `c_libs` can feed both native link flags and runtime FFI library resolution.
  - Ticket [0010-embedded-scripting-library-jbo-vm.md](0010-embedded-scripting-library-jbo-vm.md): `jbo.package.json` / `require` automatically detects when a package imports the scripting module so `libjbo_script.a` is linked only when used.

## Example `jbo.package.json`
```json
{
  "name": "widgets-demo",
  "author": "dev@example.com",
  "version": "0.1.0",
  "dependencies": {
    "github.com/example-org/widgets": "0.2.0"
  },
  "outputs": [
    {
      "name": "widgets-demo",
      "type": "program",
      "sources": ["src/main.jbo", "src/render"],
      "jbo_deps": ["github.com/example-org/widgets@0.2.0"],
      "c_libs": ["glfw", "GL", "m"],
      "include_dirs": [],
      "link_flags": []
    },
    {
      "name": "run-checks",
      "type": "script",
      "sources": ["scripts/check.jbo"]
    },
    {
      "name": "codegen",
      "type": "shell",
      "command": "echo generating assets"
    }
  ]
}
```

## Verification & Acceptance Criteria
- [ ] `schema/jbo.package.schema.json` accurately documents the manifest format.
- [ ] Manifest validator strictly accepts valid `alphanum-or-hyphenated-slug`, warns (non-fatal) on non-email `author`, and **rejects**:
  - Invalid `name` (uppercase, spaces, underscores, leading/trailing hyphens).
  - Invalid `version` (`v1.0.0`, `1.0`, `1.0.0-alpha`, `1.0.0+build`, `latest`, numeric non-string).
  - Unknown output `type` values.
  - Missing, empty, or non-existent `sources` entries (or empty directories) for `program`, `library`, and `script` outputs.
- [ ] Offline CTest suite using temporary local `file://` bare git repositories verifies:
  - `jbocc init`, `jbocc validate`, `jbocc fetch`, `jbo.lock` generation, `jbocc build`, and `jbocc run`.
  - `require <sitename>/<provider>/<package>` (and optional `@n.n.n` pin) resolution and integration with `girzu`/`pilno`.
  - All 4 output types (`program`, `library`, `script`, `shell`).
  - `shell` outputs from dependencies are refused without `--allow-shell` and allowed with it.
  - Output dependency declarations (`jbo_deps`, `c_libs`, `include_dirs`, `c_flags`, `link_flags`).
- [ ] Existing CTest suite remains green.

---
<!-- Questions and clarifications log -->
- **2026-12-23 (/grill-me)**: Locked in `git` clone/fetch + `jbo.lock` cache, integrated `jbocc` subcommands, built-in C11 JSON parser + `schema/jbo.package.schema.json`, `require` integrated with `girzu`/`pilno` (with Lojban alias), `--allow-shell` guard for dependency `shell` outputs, structured `jbo_deps`/`c_libs`/`include_dirs`/`c_flags`/`link_flags` + top-level `dependencies`, strict `n.n.n` with optional `@n.n.n` pin, and offline `file://` git repo CTest verification.
