# Maps (`cnino mapti <name>`)

Compile-time **heterogeneous** key-value maps using Lojban keywords — **both keys and values can be any type** (strings, numbers, or Booleans):

- `cnino mapti <name>.` — declare a new empty map (**new map** `<name>`)
- `<name>[<key>] = <value>.` — insert or update an entry (`<key>` and `<value>` may be strings, numbers, or Booleans)
- `<name>[<key>].` — look up and print the value (prints an empty line if absent; numeric/Boolean values also work inline inside expressions)
- `klani <name>.` — print the number of entries

Keys are compared by both **type and value** (so `1`, `true`, and `"1"` are distinct keys).

```sh
jbocc --run examples/map/map.jbo
# 5
# jbocc
# answer
# 100
# true
# coi ro do
# 123
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#maps).
