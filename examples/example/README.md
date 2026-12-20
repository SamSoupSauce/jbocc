# Basic Assertions and Queries

[example.jbo](example.jbo) demonstrates the core bridi syntax: asserting binary facts, asking yes/no questions with `xu`, querying missing arguments with `ma`, and writing `#` comments.

## Run

From the repository root:

```sh
jbocc --run examples/example/example.jbo
```

Or compile to a native executable:

```sh
jbocc examples/example/example.jbo -o example-demo
./example-demo
```

Inspect the emitted instructions:

```sh
jbocc --emit examples/example/example.jbo
```

Or use the local [Makefile](Makefile) from `examples/example` (`make`, `make run`, `make asm`, `make run-wasm`, `make clean`).

## Expected output

```text
yes
ma = mi
unknown
ma = ti
```

Queries only see earlier assertions in the same run. Unmatched queries print `unknown`, and lookup results follow the fixed argument order (`mi`, `do`, `ti`, `ta`, `tu`). See [Basic syntax](../../docs/language.md#basic-syntax).
