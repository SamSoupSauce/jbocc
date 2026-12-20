# Compile-Time Math and Scoped Variables

[math.jbo](math.jbo) demonstrates jbocc's compile-time expression evaluator:

- Arithmetic and power operators (`**=`, `+`, `*`, `/`, `//`, `%`)
- Bitwise XOR (`^`) and comparisons (`==`, `<`)
- Short-circuit logical evaluation (`&&`, `!`) where skipped right-hand side effects (`++x`) do not run
- Scoped variable updates inside `tu'e` / `tu'u` blocks that leave outer bindings intact

## Run

From the repository root:

```sh
jbocc --run examples/math/math.jbo
```

Or compile to a native executable:

```sh
jbocc examples/math/math.jbo -o math-demo
./math-demo
```

Or use the local [Makefile](Makefile) from `examples/math` (`make`, `make run`, `make asm`, `make run-wasm`, `make clean`).

## Expected output

```text
16
1.6
2
2
11
true
12
13
8
false
8
```

All expressions are evaluated at compile time using C double precision (signed 32-bit integers for bitwise operations), so generated binaries print the folded results without a runtime math interpreter. See [Math and functions](../../docs/language.md#math-and-functions).
