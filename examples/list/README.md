# Lists (`cnino porsi <name>`)

Compile-time **heterogeneous** (any-type) dynamic lists using Lojban keywords:

- `cnino porsi <name>.` — declare a new empty list (**new list** `<name>`)
- `cnino porsi <name> vasru <n>.` — optionally pre-size with `<n>` empty elements
- `jmina <name> <value>.` — append a value of any type (`namcu`, `lerfu`, `jetnu`)
- `<name>[i] = <value>.` — assign any type to numeric index `i` (auto-grows up to 4096 elements)
- `<name>[i].` — read/print element `i` (numeric/Boolean elements also work inside expressions)
- `klani <name>.` — print list length

```sh
jbocc --run examples/list/list.jbo
# 5
# mixed list
# 42
# true
# 3.5
# true
# 45.5
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#lists).
