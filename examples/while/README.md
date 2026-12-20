# While Loops (`cabna ... gasnu ... fanmo cabna`)

Uses Lojban keywords for compile-time while loops:
- `cabna <condition> gasnu` — start loop (`while <condition> do`)
- `fanmo cabna` — close loop (`end while`)

```sh
jbocc --run examples/while/while.jbo
# 1
# 2
# 3
# 4
# 5
# 15
```

Supports nesting (up to 16 levels), `ganai ... gi ... fanmo ganai` inside loop bodies, all math/Boolean/Lojban conditions (`> 0` is true, `<= 0` is false), and works across every target backend. See the [examples index](../README.md) and [language reference](../../docs/language.md#while-loops).
