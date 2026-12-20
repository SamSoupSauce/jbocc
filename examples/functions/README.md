# Functions

[functions.jbo](functions.jbo) demonstrates period-delimited function definitions with `fancu ... gasnu ... fanmo fancu`:

- Single-segment (`.square`) and multi-word dotted names (`.area .of .rectangle`, `.sum .of .squares`)
- Local assignments inside a function body, returning the final expression
- Nested function calls folded at compile time

## Run

From the repository root:

Functions declare a required return type (`namcu`, `jetnu`, `lerfu`, or `noda`) before `gasnu` and return values explicitly with `xruti <expr>`.

```sh
jbocc --run examples/functions/functions.jbo
```

Or compile to a native executable:

Functions declare a required return type (`namcu`, `jetnu`, `lerfu`, or `noda`) before `gasnu` and return values explicitly with `xruti <expr>`.

```sh
jbocc examples/functions/functions.jbo -o functions-demo
./functions-demo
```

Or use the local [Makefile](Makefile) from `examples/functions` (`make`, `make run`, `make asm`, `make run-wasm`, `make clean`).

## Expected output

```text
42
25
36
```

Each segment of a function name starts with a dot and is case insensitive. Definitions must appear before use and are folded at compile time. See [Math and functions](../../docs/language.md#math-and-functions).
