# Integrate standard library packages from `../commune` (0.9.4)

Stage the 16 non-`crypto` packages from `../commune/packages/` into the
compiler repository as JBO's standard library for **v0.9.4**.
(`../commune` is read-only; copy and adapt into this repository.)

## Decisions
- **Location:** `stdlib/<pkg>/` (keeps `packages/jbocc/` separate).
- **Packaging:** give each package a `jbo.package.json` manifest so
  `require` / `sarcu_girzu` works, while keeping the `.jbo` files intact.
- **Scope:** all 16 non-`crypto` packages:
  - Pure-JBO codecs & serialization: `base64`, `bytes`, `css`, `csv`,
    `html`, `json`, `serialization`, `xml`, `yaml`.
  - OS, I/O & networking: `io`, `signals`, `unix`, `net`, `socket`,
    `http`, `tls`.
  - Excluded: `crypto` (still under development).
- **Tests:** port `../commune/tests/codecs`, `tests/network`, and
  `tests/signals.jbo` into CTest.

## Plan
1. Copy the 16 packages from `../commune/packages/` into `stdlib/<pkg>/`.
2. Add `jbo.package.json` manifests to each package and validate them with
   `jbo validate`.
3. Port the codec, signal, and network tests into `tests/` and register
   them in `CMakeLists.txt` (CTest).
4. Document `stdlib/` in `README.md` / `docs/language.md`.
