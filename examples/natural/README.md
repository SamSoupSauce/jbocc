# Natural Fragment

[natural.jbo](natural.jbo) demonstrates the extended natural bridi syntax:

- `.i` sentence separators
- `se` argument place conversion (`do se prami mi` matches `mi prami do`)
- Two-word tanru predicates (`nelci pendo`) as distinct opaque binary relations
- Linked second arguments with `be ... be'o`
- Explicit `na` negation stored independently of positive facts

## Run

From the repository root:

```sh
jbocc --run examples/natural/natural.jbo
```

Or compile to a native executable:

```sh
jbocc examples/natural/natural.jbo -o natural-demo
./natural-demo
```

Or use the local [Makefile](Makefile) from `examples/natural` (`make`, `make run`, `make asm`, `make run-wasm`, `make clean`).

## Expected output

```text
yes
yes
unknown
yes
yes
unknown
```

Asserting `mi nelci pendo do` does not assert `mi pendo do`, and asserting `do na prami mi` does not imply a positive fact. See [Natural fragment](../../docs/language.md#natural-fragment).
