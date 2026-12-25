# Honor unlimited evaluation for operator overloads

Ticket 0030 enabled unrestricted function and method calls with
`--no-loop-limit`. The operator overload path in `src/arithmetic.c`
still enforces the 65,536-call budget at commit `be67fb0`.

```jbo
pamei (x: i32) + (y: i32) i32 gasnu
    xruti x + y.
fanmo pamei.
i32 tally = 0.
i32 one = 1.
cabna tally < 65537 gasnu
    tally = tally + one.
fanmo cabna.
tally.
```

Run with `jbocc --run --no-loop-limit repro.jbo`. It should print
`65537`. The unpatched compiler reports `operator overload call budget
exceeded`.

Use the same `!no_loop_limit` guard in `exec_overload` as in the
function and method paths. With that change, the reproducer prints
65537 in unrestricted mode and still reports exhaustion in bounded mode.
Both outcomes were verified on the isolated Commune toolchain. The
patch in `commune/tickets/compiler-overload-call-budget.patch` also
passes `git apply --check` against the compiler working tree.
