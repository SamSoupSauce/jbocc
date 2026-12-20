# Do-While Loops (`gasnu ... cabna <cond> fanmo gasnu`)

Uses Lojban keywords for compile-time `do ... while` loops:
- `gasnu` — start loop (**do**)
- `cabna <condition>` — loop condition (**while** `<condition>`)
- `fanmo gasnu` — close loop (**end do**)

The body always executes **at least once** before `<condition>` is evaluated.

```sh
jbocc --run examples/do-while/do-while.jbo
# 1
# 2
# 3
# 99
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#do-while-loops).
