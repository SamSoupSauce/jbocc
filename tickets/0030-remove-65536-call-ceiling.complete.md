# Remove the fixed 65,536-call ceiling for trusted JBO evaluation

`jbo` aborts a finite loop after 65,536 evaluated calls. The ordinary function,
method and operator overload paths in `src/arithmetic.c` enforce the same fixed
ceiling. The existing `--no-loop-limit` flag leaves this separate guard enabled.

Reproduce with:

```sh
jbo --run --no-loop-limit --eval 'fancu .next(n) namcu gasnu xruti n + 1. fanmo fancu. n = 0. cabna n < 65537 gasnu n = .next(n). fanmo cabna. n.'
```

Actual: `function call budget exceeded`. Expected in unrestricted mode: `65537`.

## Scope
- Extend `--no-loop-limit` (which is already auto-enabled for FFI apps) to also
  disable the 65,536-call budget across functions, methods, and operator
  overloads in `src/arithmetic.c`.
- Keep bounded evaluation (`65536` default) when `--no-loop-limit` is not set,
  and retain independent stack-depth protection.
- Add regression coverage above 65,536 calls and verify that bounded mode still
  reports exhaustion.
