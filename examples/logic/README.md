# Prefix Boolean Logic

[logic.jbo](logic.jbo) demonstrates Boolean `test` expressions combining fact membership with prefix operators: `na` (NOT), `je` (AND), and `ja` (inclusive OR).

> Note: `logic.jbo` uses jbocc's **custom prefix language**, not standard Lojban grammar.

## Run

From the repository root:

```sh
jbocc --run examples/logic/logic.jbo
```

Or compile to a native executable:

```sh
jbocc examples/logic/logic.jbo -o logic-demo
./logic-demo
```

Or use the local [Makefile](Makefile) from `examples/logic` (`make`, `make run`, `make asm`, `make run-wasm`, `make clean`).

## Expected output

```text
true
true
false
```

In `test` expressions, an absent fact evaluates to `false` (unlike `xu` queries, which report `unknown`). Expressions are folded at compile time during assembly and WebAssembly generation; `--emit` does not accept `test` statements. See [Boolean expressions](../../docs/language.md#boolean-expressions).
