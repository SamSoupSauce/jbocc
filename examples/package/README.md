# Packages (`girzu` and `pilno`)

Demonstrates package namespaces and imports using official Lojban gismu:

- **`girzu <path>`** (*group / package*) — sets the package prefix for all following definitions (`stura`, `fancu`). Always overrides any previous `girzu` completely (never appends).
- **`girzu .`** — resets the current package prefix back to global.
- **`pilno <full_path>`** (*use*) — imports a package by its **fully qualified** path so its structs and functions can be referenced without repeating the prefix.

Code in a parent package (e.g. `girzu .my .cool`) can reference child-package items relatively (`.shit .apple`), or import them with the full path (`pilno .my .cool .shit`) to refer to `.apple` directly.

## Run

```sh
jbocc --run package.jbo
```

Expected output:

```text
150
200
175
350
```
