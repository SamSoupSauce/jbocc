# Conditionals (`ganai ... gi ... fanmo ganai`)

Uses Lojban keywords for compile-time conditional blocks:
- `ganai <condition> gi` — start conditional (`if ... then`)
- `fanmo ganai` — close conditional (`end if`)

```sh
jbocc --run examples/if/if.jbo
# x is greater than five
# 20
```

Supports nesting up to 64 levels, all math/Boolean expressions as conditions, and works across every target backend (`--run`, `--emit`, native assembly, WebAssembly, and embedded MCUs). See the [examples index](../README.md) and [language reference](../../docs/language.md#conditionals-if).
