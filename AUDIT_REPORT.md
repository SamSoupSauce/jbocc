# jbocc Full Verbal Syntax & Rendering Audit Report

**Date:** 2026-12-21  
**Repositories:**
- Compiler & Examples: `/home/mrovkill/Projects/jbocc` (`main`)
- Wiki Sources: `/home/mrovkill/Projects/jbocc-wiki` (`master`)

## 1. Scope

Completed full verbal syntax migration, wiki synchronization, compiler verification, client-side IL translation audit, and visual rendering inspection across both **Lojban (`jbo`)** and **English (`en`)**:

1. Verbal operators: `sumji` (`plus`), `vimcu` (`minus`), `pilji` (`times`), `dilcu` (`divided by`), `tenfa` (`exponent`)
2. Verbal parameter lists: `sepi <p1> [du <t1>] e <p2> [du <t2>]` (`expects ... and ...`)
3. Verbal function calls: `minde .func be .a, .b fanmo minde` (`call .func with .a, .b end call`) and 0-arg `minde .func fanmo minde` (`call .func end call`)
4. Verbal method calls: `gasnu .method be arg1, arg2 fi obj` / `gasnu .method fi obj`
5. Verbal array/list/map indexing: `cmima <idx> pe [.]<name>` (`element <idx> of [.]<name>`)
6. Verbal numbers per IL (`schema/language.schema.json`, `lang/jbo.json`, `lang/en.json`, `src/lang.c`, `src/arithmetic.c`, `docs/assets/jbo-highlight.js`)
7. All existing symbol syntax (`+`, `-`, `*`, `/`, `**`, `(...)`, `[...]`) retained and accepted.

## 2. Compiler Changes

- **[src/lang.c](file:///home/mrovkill/Projects/jbocc/src/lang.c)**: Added `{"call", "minde"}` and `{"element", "cmima"}`; raised `MAX_LANG_TOKENS` from `128` to `256`.
- **[lang/en.json](file:///home/mrovkill/Projects/jbocc/lang/en.json)** & **[lang/jbo.json](file:///home/mrovkill/Projects/jbocc/lang/jbo.json)**: Added `minde` (`call`) and `cmima` (`element`).
- **[src/arithmetic.c](file:///home/mrovkill/Projects/jbocc/src/arithmetic.c)**:
  - `call_function()`: added `verbal` parameter supporting `minde .func be args fanmo minde` and 0-arg `minde .func fanmo minde`.
  - `call_method()`: added verbal argument parsing supporting `gasnu .method be args fi obj` and 0-arg `gasnu .method fi obj`.
  - `parse()` / `math_line()`: added `cmima <idx> pe [.]<name>` expression reads and `minde ` / `cmima ` line routing.
- **[src/array.c](file:///home/mrovkill/Projects/jbocc/src/array.c)**: Extended `split_index()` to parse `cmima <idx> pe [.]<name>` for both reads and assignments (`cmima 2 pe .items = 42`).

## 3. Examples Migration & Audit

- Updated **59** `.jbo` files in `examples/` from `.func(...)` to `minde .func be ... fanmo minde` / `minde .func fanmo minde`.
- Updated remaining `fancu` definitions with parentheses:
  - `blink/blink.jbo`, `methods/methods.jbo` (3), `package/package.jbo` (1)
- Updated remaining `gasnu` method calls with parentheses:
  - `methods/methods.jbo` (5), `types/types.jbo` (16)
- Updated remaining arithmetic symbol expressions (`+`, `-`, `*`, `/`, `**`) to verbal operators:
  - `array`, `cuda-ptx`, `if`, `linkstar-h68k-v2`, `linux-arm64`, `linux-ppc64le`, `linux-riscv`, `linux-x64`, `macos-x64`, `methods`, `overloading`, `package`, `struct`, `uno-q-mpu`, `windows-arm64`, `windows-x64`
- Updated remaining bracket indexing (`[...]`) to `cmima <idx> pe <name>`:
  - `array/array.jbo`, `list/list.jbo`, `map/map.jbo`

### Post-Migration Automated Audit (All 107 Examples)

| Check | Result |
| --- | --- |
| Remaining `fancu` definitions with `(...)` | **0** |
| Remaining `gasnu` method calls with `(...)` | **0** |
| Remaining standalone `.func(...)` calls | **0** |
| Remaining arithmetic operator symbols (outside `pamei` declarations) | **0** |
| `jbocc --run` / `--emit` pass rate | **106 / 107** (default Lojban) + `english/english.jbo` passes with `-il en` = **107 / 107** |

## 4. Wiki Synchronization

- Synced **76** `Example-*.md` source blocks in `/home/mrovkill/Projects/jbocc-wiki/examples/<name>/Example-<name>.md` directly from the authoritative `examples/<name>/<name>.jbo` files (`0` missing).
- Re-synced `Example-array.md`, `Example-list.md`, and `Example-map.md` after converting bracket indexing to `cmima ... pe ...`.

## 5. Visual Rendering & Inspection (Lojban & English)

Rendered 13 representative examples (`functions`, `blink`, `methods`, `types`, `struct`, `overloading`, `package`, `array`, `list`, `map`, `math`, `logic`, `natural`) into long PNG screenshots using headless Google Chrome (`1280x5200`) and inspected both visually:

- `audit_jbo.png` (Lojban IL)
- `audit_en.png` (English IL)

### Findings & Fixes From Visual Inspection

1. **Missing keyword highlighting in Lojban (`jbo-highlight.js`)**: `sepi`, `sumji`, `vimcu`, `pilji`, `dilcu`, `tenfa`, and `e` (and English `expects`, `plus`, `minus`, `times`, `divided`, `by`, `exponent`, `and`, `or`, `not`, `with`) were not in `BASE_KEYWORDS`, so they rendered uncolored in `jbo` mode.
   - **Fix**: Added all verbal keywords to `BASE_KEYWORDS` in [docs/assets/jbo-highlight.js](file:///home/mrovkill/Projects/jbocc/docs/assets/jbo-highlight.js) and re-rendered to verify.
2. **English translation check**: Verified `audit_en.png` translates keywords, multi-word operators, `call ... with ... end call`, `element ... of ...`, `expects ... and ...`, and verbal numbers (`one`, `two`, `six`, `seven`, `twenty one`, `thirty two`, `sixty four`, `one point five`, etc.) cleanly without breaking dotted names or comments.

## 6. Verification

- `cmake --build build --config Release --parallel`: succeeded
- `node --check docs/assets/jbo-highlight.js`: passed
- `ctest --test-dir build -C Release --output-on-failure`: **3/3 passed** (`compiler_regression`, `portable_wasm`, `math`)
- Individual runtime tests verified:
  - `examples/array/array.jbo`: `12`, `hello world`, `lojban array`, `70`, `true`
  - `examples/list/list.jbo`: `5`, `mixed list`, `42`, `true`, `3.5`, `true`, `45.5`
  - `examples/map/map.jbo`: `5`, `jbocc`, `answer`, `100`, `true`, `coi ro do`, `123`
  - `examples/english/english.jbo` (`-il en`): `Hello, world!`
  - Inline English test `element 2 of .items = 42. element 2 of .items.` (`-il en`): `42`
