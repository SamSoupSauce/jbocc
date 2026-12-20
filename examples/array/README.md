# Arrays (`cnino liste ... [vasru n] <type>`)

Compile-time **homogeneous** (single-type) arrays using Lojban keywords:

- `cnino liste <name> vasru <n> <type>.` — declare array with `<n>` default-initialized elements
- `cnino liste <name> <type>.` — declare empty array (length `0`)
- `klani <name>.` — print array length
- `<name>[i] = <value>.` — assign element (bounds- and type-checked)
- `<name>[i].` — read/print element (also usable inside math/Boolean/conditional expressions for numeric and Boolean arrays)

Supported element types (one type per array):
- `lerfu` (`string`, `strings`, `text`) — default `""`
- `namcu` (`number`, `numbers`, `int`, `ints`, `float`, `floats`) — default `0`
- `jetnu` (`bool`, `bools`, `boolean`, `booleans`) — default `false`

```sh
jbocc --run examples/array/array.jbo
# 12
# hello world
# lojban array
# 70
# true
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#arrays).
