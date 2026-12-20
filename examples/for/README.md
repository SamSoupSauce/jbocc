# For Loops (`ro ... gasnu ... fanmo ro`)

Uses Lojban keywords for compile-time `for` loops:
- `ro <init>; <condition>; <step> gasnu` — start loop (`for <init>; <condition>; <step> do`)
- `fanmo ro` — close loop (`end for`)

`<init>` can be an assignment (e.g. `i = 1`) or a bare iterator name (defaults to `0` if undefined, or reuses an existing binding).

```sh
jbocc --run examples/for/for.jbo
# 1
# 2
# 3
# 4
# 5
# 15
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#for-loops).
