# Structs (`stura ... [vasru .t1, .t2] ... fanmo stura`)

Named struct types using Lojban **`stura`** (*struct*) with multi-word dotted names, closed by **`fanmo stura`** (*end struct*):

- **No template:** `stura .pos`
- **Single template:** `stura .point vasru .pos`
- **Multiple templates:** `stura .vec vasru .pos, .named`
- **Instantiation:** `cnino .vec v1.` (default `0`, `false`, `""`)
- **Operator overloading:** full binary and unary `pamei` overloads accepting and returning structs or primitive types

```sh
jbocc --run examples/struct/struct.jbo
# 5
# 7
# 9
# -1
# -2
# -3
# true
# false
# 32
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#structs).
