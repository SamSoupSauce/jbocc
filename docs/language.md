# jbo language reference


A **bridi** is a predication. Its **sumti** supply arguments. Its **selbri** is a predicate expression. A **brivla** is a predicate word, which can be a **gismu** (root), **lujvo** (compound word), or **fu'ivla** (borrowing). A **tanru** combines predicate units into a phrase. See [The Basic Components](https://www.lojban.org/publications/level0/brochure-utf/comp.html).

 * `include/brivla.h` enumerates the four implemented roots and the three word classes. The language has an open vocabulary. The compiler models just two places per implemented predicate.
 * `include/gismu.h` lists all 1,342 distinct five-letter headwords from the [1994-09-26 official list](https://www.lojban.org/publications/wordlists/gismu.txt), excluding 94 shorter entries. Catalog membership enables diagnostics only.
 * `include/cmavo.h` separates the three grammatical families below. The parser keeps operators separate from the modifier and head of a tanru before generating relation indices.

| Family | Members and meaning | Implementation |
|---|---|---|
| SE | se, te, ve, xe exchange x1 with x2, x3, x4, x5 respectively | All four execute (`se` swaps x1/x2; `te`/`ve`/`xe` occupy independent conversion planes). |
| NAhE | je'a affirms, na'e means other than, no'e marks a neutral midpoint, to'e marks the opposite | All four execute as independent scalar slots (distinct from Boolean `na`). |
| NA | na negates a bridi, ja'a affirms it | Store explicitly negative facts separately. No consistency checking or inference. |

## Basic syntax

Basic form, before the extensions below, case insensitive. Blank lines and text from # onward are ignored.

```
line      = [xu] argument predicate argument
argument  = mi | do | ti | ta | tu | ma
predicate = prami | pendo | nelci | citka
```

The predicates mean loves, is a friend of, likes and eats. The evaluator treats mi (me), do (you), ti, ta and tu (pointed-out things) as fixed symbols. Use xu for a yes/no question or replace either argument with ma for a lookup. Only one ma is allowed and it cannot accompany xu.

Compilation validates the entire file before execution. Questions see only earlier facts in the same run. Missing matches yield unknown. Duplicate facts collapse and answers follow the argument order above. No inference, automatic symmetry, general negation, punctuation, omitted places or general Lojban parsing. There is no fixed physical line length. Each sentence can contain up to 1,024 bytes after whitespace normalization. Instruction storage grows to 1,048,576 instructions. Instructions live in memory and the printed listing is for inspection.

### Natural fragment

Use a period to separate sentences. The final period is optional. In a period-delimited source, newlines are whitespace everywhere except inside a token or after a `#` comment, which ends at the physical newline. Any uninterrupted run of whitespace (space, tab, newline, or any combination of those) separates keywords and tokens, as long as there is at least one. End each independent statement with a period, including scope markers. For example, `mi citka ti. xu mi citka ti.` produces `yes`. Decimal points, leading dots in names and the Lojban separator `.i` are preserved. Separate a number from the next numeric statement with a space after the period, as in `1. 2.`. Use a separate full stop before a dotted call, as in `x = 2. .square(x).`

For compatibility, sources without any full-stop separators use the original newline-separated syntax. Natural sentences can still use whitespace-delimited `.i`.

```
sentence = [xu] argument [na | ja'a] selbri [be] argument
selbri   = [je'a] [se] predicate | predicate predicate
```

A linked second argument introduced with be optionally ends in be'o. No internal links on a modifier, bei chains or nested tanru. Each ordered pair of predicates forms a distinct opaque binary relation. For example, asserting mi nelci pendo do does not assert mi pendo do. Only explicit matching evidence produces yes, even for a negative question. Both polarities may coexist. The two execution paths use the same 40 relation identifiers (4 simple and 16 compound, each with two polarities).

## Quoted printing

The compiler treats `mi cusku lu mi citka ti li'u` as a print instruction by convention. The quote is data and asserts no facts. Default output is `mi citka ti`. With `--english` or `-e`, both the interpreter and the compiled print-demo output only `I eat this.` followed by a newline. Run `jbo --help` for all options. Translation happens during compilation.

Default printing normalizes case and spacing and accepts 1–11 words of letters and apostrophes, up to 127 characters, without nested quotes or sentence separators. English mode accepts only three words inside the quotation. Use mi or do as subject, prami, pendo, nelci or citka as predicate and mi, do or ti as object. Other translations give a line-numbered error. --english affects only print instructions.
## Boolean expressions

`examples/logic/logic.jbo` uses a **custom prefix language**, not standard Lojban grammar.

```
mi prami do
test je (mi prami do) (na (do prami mi))
test ja false (mi prami do)
test na true
```

Output is true, true, false on separate lines. The first assertion stores a fact. The first test checks that the fact is present and its reverse is absent. The compiler folds these tests during assembly generation.

```
statement = "test" expr
expr = "true" | "false" | "na" expr | "je" expr expr | "ja" expr expr
     | "(" expr ")" | concrete predicate concrete
concrete = mi | do | ti | ta | tu
```

Use na for NOT, je for AND and ja for inclusive OR. Parentheses group one expression. A test prints a Boolean value, so false is a successful result too. Tests check membership in the facts asserted so far. An absent fact yields false here, while a standalone xu query reports unknown. Absence gives no evidence that the relation is false in the real world.

Assembly, WebAssembly and `--run` accept test directives. The `--emit` listing does not. There is no variable binding inside prefix test expressions, rule inference or persistent storage. Limits are 64 expression levels including parentheses and 65536 expression nodes across the file.

## Conditionals (if)

`jbo` supports compile-time conditional blocks using Lojban keywords matching the `fancu ... gasnu ... fanmo fancu` and `rapli ... fanmo rapli` conventions:

- `ganai <condition> gi` — start conditional (**if** `<condition>` **then**)
- `fanmo ganai` — close conditional (**end if**)

```text
x = 10.
ganai x > 5 gi
    mi cusku lu x is greater than five li'u.
fanmo ganai.
```

Conditions are evaluated with the compile-time math and Boolean expression parser (nonzero is true, zero is false; assignments are disallowed inside the condition). Statements inside a false branch are skipped at compile time, so conditionals work uniformly across `--run`, `--emit`, WebAssembly, and all 78 native/embedded targets. Up to 64 nested `ganai` blocks are supported. See [examples/if](../examples/if/README.md).

## While loops

`jbo` supports compile-time `while` loops using Lojban keywords:

- `cabna <condition> gasnu` — start loop (**while** `<condition>` **do**)
- `fanmo cabna` — close loop (**end while**)

```text
i = 1.
sum = 0.
cabna i <= 5 gasnu
    sum += i.
    i += 1.
fanmo cabna.
sum.
```

Conditions are re-evaluated before each iteration with `eval_cond()` (`> 0` is true, `<= 0` is false; Lojban truth-value words are accepted). Supports up to 16 nested `cabna` loops, up to 256 statements per loop body, and a safety cap of 100,000 total iterations per compilation. Works uniformly across `--run`, `--emit`, WebAssembly, and all 78 native/embedded targets. See [examples/while](../examples/while/README.md).

## For loops

`jbo` supports compile-time `for` loops using Lojban keywords:

- `ro <init>; <condition>; <step> gasnu` — start loop (**for** `<init>; <condition>; <step>` **do**)
- `fanmo ro` — close loop (**end for**)

```text
sum = 0.
ro i = 1; i <= 5; i += 1 gasnu
    sum += i.
fanmo ro.
sum.
```

`<init>` may be an assignment (`i = 1`) or a bare iterator name (`i`, initialized to `0` if undefined or keeping its existing value). Conditions use `eval_cond()` (`> 0` is true, `<= 0` is false; Lojban truth-value words are accepted). Shares the same nesting (up to 16 levels), body size (256 statements), and iteration safety cap (100,000) as `cabna` loops, and works across `--run`, `--emit`, WebAssembly, and all 78 targets. See [examples/for](../examples/for/README.md).

## Do-while loops

`jbo` supports compile-time `do ... while` loops using Lojban keywords:

- `gasnu` — start loop (**do**)
- `cabna <condition>` — loop condition (**while** `<condition>`)
- `fanmo gasnu` — close loop (**end do**)

```text
i = 1.
gasnu
    i.
    i += 1.
cabna i <= 3.
fanmo gasnu.
```

The body always executes at least once before `<condition>` is evaluated via `eval_cond()` (`> 0` is true, `<= 0` is false; Lojban truth-value words are accepted). Shares the same nesting (16 levels), body size (256 statements), and iteration safety cap (100,000) as `cabna` and `ro` loops. See [examples/do-while](../examples/do-while/README.md).

## Arrays

`jbo` supports compile-time **homogeneous** (single-type) arrays using Lojban keywords:

- `cnino liste <name> [vasru <n>] <type>.` — declare a new array (**new array** `<name>` [**contains** `<n>`] `<type>`)
- `klani <name>.` — print the array length
- `<name>[i] = <value>.` — assign element `i` (type- and bounds-checked at compile time)
- `<name>[i].` — read/print element `i` (`namcu`/`jetnu` elements may also be used inside math/Boolean expressions)

Each array holds exactly one element type:

- `lerfu` (`string`, `strings`, `text`) — initialized to empty string `""`
- `namcu` (`number`, `numbers`, `int`, `ints`, `float`, `floats`) — initialized to `0`
- `jetnu` (`bool`, `bools`, `boolean`, `booleans`) — initialized to `false`

```text
cnino liste foo vasru 12 lerfu.
foo[0] = lu hello world li'u.
klani foo.
foo[0].
```

Size `<n>` accepts any integer expression in `0..4096`. Up to 128 arrays may be declared per program. Assigning the wrong type or indexing out of bounds is a compile error. See [examples/array](../examples/array/README.md).

## Lists

`jbo` also supports compile-time **heterogeneous** (any-type) dynamic lists using Lojban keywords:

- `cnino porsi <name>.` — declare a new list (**new list** `<name>`, optionally `vasru <n>`)
- `jmina <name> <value>.` — append a value of any type
- `<name>[i] = <value>.` — assign any type at numeric index `i` (auto-grows up to 4096 slots)
- `<name>[i].` — read/print element `i` (numeric/Boolean elements may also be used in expressions)
- `klani <name>.` — print list length

Unlike `cnino liste` arrays (which enforce a single element type), `cnino porsi` lists allow mixing strings, numbers, and Booleans freely across numeric indices. See [examples/list](../examples/list/README.md).

## Maps

`jbo` supports compile-time **heterogeneous** key-value maps using Lojban keywords where **both keys and values can be any type** (string, number, or Boolean):

- `cnino mapti <name>.` — declare a new empty map (**new map** `<name>`)
- `<name>[<key>] = <value>.` — insert or update an entry (up to 4096 entries)
- `<name>[<key>].` — look up and print value (numeric/Boolean values may also be used in expressions)
- `klani <name>.` — print entry count

Keys are matched by both type and value, so `1`, `true`, and `"1"` are distinct keys. See [examples/map](../examples/map/README.md).

## Fixed-width types and operator overloading

`jbo` enforces a formal static type system with fixed bit-sized numeric types:

- **Signed integers:** `i8` (`-128..127`), `i16` (`-32768..32767`), `i32`, `i64` (alias `int`)
- **Unsigned integers:** `u8` (`0..255`), `u16` (`0..65535`), `u32`, `u64` (alias `uint`)
- **Floating-point:** `f32` (single precision, alias `float`), `f64` (double precision, aliases `double`, `namcu`)
- **Other:** `jetnu` (`bool`), `lerfu` (`string`), `noda` (`void`)

Fixed-width types work in typed variable declarations (`u8 b = 200.`), function return types, typed `cnino liste` arrays, and operator overloads. Out-of-range values and incompatible assignments are static compile errors.

Any binary or unary operator can be overloaded for any type pair/operand using `pamei ... gasnu ... fanmo pamei` (requiring an explicit return type and `xruti` return statement):

```text
pamei (x: i32) + (y: i32) i32 gasnu
    xruti x * 10 + y.
fanmo pamei.

pamei -(v: i32) i32 gasnu
    xruti 0 - v * 2.
fanmo pamei.
```

See [examples/overloading](../examples/overloading/README.md).

## Structs

`jbo` supports named structs using Lojban **`stura`** (*struct*) followed by the same multi-word dotted naming convention as `fancu` (with no parameter list or function body), closed by **`fanmo stura`** (*end struct*). Structs may use **zero, one, or multiple** template structs via `vasru`:

```text
stura .pos
    ckaji .x klesi du f64.
    ckaji .y klesi du f64.
fanmo stura.

stura .named
    ckaji .label klesi du .lerfu.
fanmo stura.

stura .point vasru .pos
    ckaji .z klesi du f64.
fanmo stura.

stura .vec vasru .pos, .named
    ckaji .z klesi du f64.
fanmo stura.
```

Legacy `<field>: <type>.` declarations are **hard-deprecated** (compile error). Every field uses `ckaji .<name>` (`field .<name>`) with attributes in any order:

| Lojban | English | Meaning | Default |
|---|---|---|---|
| `klesi du <T>` | `type is <T>` | Declared type descriptor (`gunma(...)`, `fanta pe ... ja ...`, or concrete type) | Required |
| `censa du <val>` | `default is <val>` | Initial value (permanently resolves deferred types at construction) | Unspecified |
| `binxo du <bool>` | `mutable is <bool>` | Whether modifications are allowed after initialization | `true` |
| `facki du <bool>` | `observable is <bool>` | Whether external reads/writes are allowed outside `sevzi`/`self` methods | `true` |

Fields accept any formal type (`i8..i64`, `u8..u64`, `f32`, `f64`, `namcu`, `jetnu`, `lerfu`). Instances are created with `cnino .dotted .name <instance>.` (defaulting to `0`, `false`, or `""`), and field assignments are statically type- and range-checked.

Structs **fully support `pamei` operator overloading** (binary and unary, taking and returning structs or primitive types):

```text
pamei (a: .vec) + (b: .vec) .vec gasnu
    cnino .vec res.
    res.x = a.x + b.x.
    res.y = a.y + b.y.
    res.z = a.z + b.z.
    xruti res.
fanmo pamei.

pamei (a: .vec) == (b: .vec) jetnu gasnu
    xruti (a.x == b.x) && (a.y == b.y) && (a.z == b.z).
fanmo pamei.
```

Up to 64 struct definitions, 32 fields per struct, and 128 instances are supported. See [examples/struct](../examples/struct/README.md).

## Methods (`pe` and `gasnu ... fi`)

`jbo` v0.5.1 supports natural-language method definitions attached to any struct or formal primitive type (`i8..i64`, `u8..u64`, `f32`, `f64`/`namcu`, `jetnu`, `lerfu`):

- **Define**: `fancu .dotted .name(params) pe <type> <ret_type> gasnu ... fanmo fancu.`
- **Call**: `gasnu .dotted .name(args) fi <receiver>.`
- **Receiver binding**: `sevzi` (*self*) inside the method body aliases the receiver directly — modifying `sevzi.<field>` mutates the caller's struct instance in place (including with `=`, `+=`, `-=`, `*=`, `/=`).
- **Template inheritance**: Methods defined on `vasru` template structs are automatically inherited by composing structs. An exact method on the child struct overrides the template's method.
- **Usage**: `gasnu .method(...) fi <receiver>` works both as a standalone statement (prints non-`noda` return values; silent for `noda`) and inside expressions, assignments, conditions, and `xruti`.

```text
stura .tree
    ckaji .wood klesi du f64.
fanmo stura.

fancu .chop .wood(n) pe .tree f64 gasnu
    sevzi.wood -= n.
    xruti sevzi.wood.
fanmo fancu.

cnino .tree myTree.
myTree.wood = 10.
gasnu .chop .wood(4) fi myTree.
myTree.wood.
```

Both calls print `6` because `sevzi.wood -= n` mutates `myTree.wood` in place. See [examples/methods](../examples/methods/README.md).

## Packages (`girzu` and `pilno`)

`jbo` supports package namespaces using two official Lojban gismu, each placed on its own statement/line alone:

- **`girzu .my .cool .shit.`** (*package*) — sets the package prefix for all following definitions (`stura`, `fancu`). **Always overrides** any previous `girzu` completely (never nests or appends).
- **`girzu .`** — resets the active package prefix to **global**.
- **`pilno .my .cool .shit.`** (*use*) — imports a package by its **fully qualified** path so its structs and functions can be referenced without the prefix.

### Name Resolution Order

When referencing a dotted name `N` (struct type in `cnino`, `vasru`, `pe`, `pamei`, or function call):

1. **Exact match** (fully qualified or global): `N`
2. **Current package relative**: `<current girzu> N` (so inside `girzu .my .cool`, `.shit .apple` resolves to `.my .cool .shit .apple`)
3. **Active `pilno` imports** (most recent first): `<pilno path> N` (so after `pilno .my .cool .shit`, `.apple` resolves to `.my .cool .shit .apple`)

```text
girzu .my .cool .shit.
stura .apple
    ckaji .weight klesi du f64.
fanmo stura.

girzu .my .cool.
cnino .shit .apple a.   # relative to .my .cool

girzu .
cnino .my .cool .shit .apple b.   # fully qualified

pilno .my .cool .shit.
cnino .apple c.   # resolved via pilno
```

URL-style package paths such as `girzu .github.com/user/repo.` are also accepted by the normalizer. Method names declared with `pe` are attached directly to their receiver type and are not prefixed by `girzu` (the receiver type itself is resolved using the rules above). See [examples/package](../examples/package/README.md).

## Arena-Backed Types & Resizing *(v0.6.0)*

In **v0.6.0**, the type system was redesigned so that **only numbers** (`i8..i64`, `u8..u64`, `f32`, `f64`/`namcu`, plus `u8`-backed `jetnu`) are primitives:

- **Breaking change:** bare scalar `lerfu` is no longer allowed as a `stura` field type. Strings are represented by the **predefined struct `.lerfu`** (fields `ptr: u64`, `len: u64`, `cap: u64`) backed by a compile-time managed memory arena (`src/arena.c`).
- Every sized type (`.lerfu` strings and `cnino liste` arrays) carries a real byte-addressed arena pointer (starting at `0x10000`) and exposes bolted-on resizing methods callable via `gasnu ... fi <obj>`:

| Method | Kind | Behavior |
|---|---|---|
| `.grow(delta)` / `.jmina(delta)` | Incremental | Add/subtract `delta` elements/bytes from `len` (clamped at `0`). |
| `.resize(new_len)` / `.zmadu(new_len)` | Bulk length | Set `len` directly to `new_len`, reallocating arena capacity as needed. |
| `.reserve(new_cap)` | Bulk capacity | Pre-allocate arena capacity without changing `len`. |
| `.len()` | Getter | Returns current `len` (`u64`). |
| `.cap()` | Getter | Returns current allocated `cap` (`u64`). |
| `.ptr()` | Getter | Returns real arena byte address (`u64`). |
| `.at(idx)` | Getter (`.lerfu`) | Returns the `u8` byte at index `idx`. |

Structs are now first-class types in nested struct fields (`ckaji .pos klesi du .pos.`, `ckaji .name klesi du .lerfu.`), array element types (`cnino liste pts vasru 4 .point.`), and all `fancu` return types. See [examples/types](../examples/types/README.md).

## Input Token Languages (`-il` / `--input-language`) *(v0.7.0)*

Use `-il LANG` or `--input-language LANG` to write jbo programs using an alternate keyword token table instead of Lojban:

- `jbo` (default) — canonical Lojban keywords ([lang/jbo.json](../lang/jbo.json))
- `en` — built-in English keyword mapping ([lang/en.json](../lang/en.json))
- `path/to/lang.json` — any custom JSON file conforming to [schema/language.schema.json](../schema/language.schema.json)

The token mapper rewrites whole words outside `#` comments, quoted strings (`"..."`, `lu ... li'u`), and dotted identifiers (`.name`, `obj.field`) before parsing, so every feature and all 78 targets work identically.

```text
function .main() returns void does
print "Hello, world!".
return nothing.
end function
```

```sh
jbo --run -il en examples/english/english.jbo
# Hello, world!
```

See [examples/english](../examples/english/README.md).

> **v0.7.1:** Standalone `cusku` / `print` accepts **only** quoted strings (`"..."`, `lu ... li'u`) or `.lerfu` string variables — bare unquoted words are rejected with a compile error rather than printed literally. In addition, bare expressions without an explicit `cusku` / `print` statement print only when the global **`EVAL`** flag is true (`--run`); compiling (`-S`, `-c`, `--wasm`, or linking) leaves `EVAL` false.

### Typed Parameters & Array Return Types

Functions support optional leading dots on parameter names (`.x` aliases `x` inside the body), optional parameter types (`du` / `is`), optional `jalge` (`returns`) before the return type, and arena-backed array return types (`liste pe <type>` / `array of <type>`):

```text
function .doofus(.x is i32) returns array of string does
return new array of string size .x
end function
```

Lojban equivalent:

```text
fancu .doofus(.x du i32) jalge liste pe lerfu gasnu
xruti cnino liste pe lerfu vasru .x.
fanmo fancu.
```

### Higher-Order Functions, `for ... in` Loops, and `.extend()`

Functions may accept function-typed parameters (`du fancu(...) [jalge] <ret>` / `is function(...) returns <ret>`), use multi-word dotted parameter and local names (`.cut .tree`, `.current .tree`), iterate arrays with `ro <elem> vi <array> gasnu ... fanmo ro.` (`for <elem> in <array> do ... end for.`), and extend arrays using `gasnu .extend(<other>) fi <dst>.` (`do .extend(<other>) to <dst>.` or `on <dst>` — both `to` and `on` alias `fi`). Element types in `.extend()` must match.

```text
function .cut .forest(
    .cut .tree is function(.times is i32) returns array of .plank,
    .forest is array of .tree
) returns array of .plank does
    .planks is new array of .plank.
    for .current .tree in .forest do
        .cut .planks is .cut .tree(.current .tree).
        do .extend(.cut .planks) to .planks.
    end for.
    return .planks.
end function.
```

## C Library Binding (`--bind-c`)

Use `jbo --bind-c header.h [impl.c ...] -o prefix` to parse a C header and emit:

- **`prefix.jbo`** — a Lojban package wrapper (`girzu .c .<name>.`) with typed `fancu` declarations (and `stura` definitions when `libclang` is enabled).
- **`prefix.a`** — a linkable static archive compiled from the supplied `.c` sources via `JBOCC_CC` (`cc` default) and `ar`.

CMake automatically detects `libclang` (`clang-c/Index.h` + `libclang`) and enables `JBOCC_HAS_LIBCLANG=1` for full AST parsing; when `libclang` is absent, a built-in C prototype parser handles standard declarations.

## Lexical fact scopes

Run `jbo --run examples/scope/scope.jbo` or inspect the compiled program with `jbo -S -o - examples/scope/scope.jbo`. Use tu'e and tu'u as standalone statements to open and close a block. Indentation is optional. The scope semantics are a compiler convention. Up to 64 scopes can nest.

Each block sees earlier assertions in its enclosing context. On exit it drops only facts introduced locally, preserving inherited facts even if repeated. A sibling cannot see those local additions. Queries and tests use the current context. Printing has immediate effects. Explicit negative facts remain independent of positive ones. Math bindings and function definitions also follow these blocks.

The example prints the visible objects from the innermost scope outwards.

```
ma = ti, ta, tu
ma = ti, ta
ma = ti
```

## Math and functions

These are jbo extensions. The [Lojban root list](https://mw.lojban.org/papri/Simple_gismu) supplies the words `fancu` (function), `gasnu` (does) and `fanmo` (end).

```text
fancu .square(x) namcu gasnu
    xruti x ** 2.
fanmo fancu.

fancu .sum .of .squares(a, b) namcu gasnu
    first = .square(a).
    second = .square(b).
    xruti first + second.
fanmo fancu.

.sum .of .squares(3, 4).
```

This prints `25`. Define functions before use. Each segment of a function name starts with a dot followed by a letter or underscore and then letters, digits or underscores. Whitespace separates segments. Identifiers are case insensitive. Calls always use parentheses, even with zero arguments. Arguments evaluate left to right.

Every function header **must declare a return type** before `gasnu`: `namcu` (number), `jetnu` (boolean, coerced via `> 0`), `lerfu` (string), or `noda` (void/none). Non-`noda` functions **must return a value using `xruti <expr>`**; `noda` functions cannot return a value. The two-word marker `fanmo fancu` means “end function” in jbocc. It is a compiler convention, not a claim about standard Lojban grammar. It can share a line with the body and the next statement. Bare `fanmo` no longer closes a definition. The markers themselves delimit the header and body, so the following definition and call work on a single line.

```text
fancu .square(x) namcu gasnu xruti x**2. fanmo fancu. .square(7).
```

Bodies cannot contain nested declarations, bridi or print statements.

Parameters and local assignments belong to each call. Free variables resolve through the definition's lexical environment, including later updates to the same binding. A caller's local names cannot replace those bindings. Updates in a function or a `tu'e` block create local copies of inherited bindings. The enclosing values remain intact on exit.

### Expressions

Write one expression per sentence. Top-level assignments store a value silently. Other expressions print their result (including calls and increment or decrement expressions) only when the global `EVAL` flag is true (`--run`); when compiling (`-S`, `-c`, `--wasm`, or linking), `EVAL` is false and output requires an explicit `cusku` / `print` statement. The optional prefix `math` explicitly selects the expression parser. Use parentheses to group operands. The following list runs from highest to lowest precedence.

| Operators | Meaning |
|---|---|
| `.name(...)`, `x++`, `x--` | Call, or update a variable and yield its old value |
| `**` | Power, right associative |
| `+x`, `-x`, `!`, `not`, `~`, `++x`, `--x` | Unary sign, logical NOT, bitwise complement, prefix updates returning the new value |
| `*`, `/`, `//`, `%` | Multiply, divide, floor divide, modulo with divisor sign |
| `+`, `-` | Add, subtract |
| `<<`, `>>` | Left shift, arithmetic right shift |
| `==`, `!=`, `<`, `<=`, `>`, `>=` | Comparisons |
| `&` | Bitwise AND |
| `^` | Bitwise XOR |
| `\|` | Bitwise OR |
| `&&`, `and`, `!&`, `nand` | Logical AND, NAND |
| `^^`, `xor`, `!^`, `xnor` | Logical XOR, XNOR |
| `\|\|`, `or`, `!\|`, `nor` | Logical OR, NOR |
| `=>`, `implies` | Implication, right associative |
| `<=>`, `iff` | Equivalence |
| `=`, `+=`, `-=`, `*=`, `/=`, `//=`, `%=`, `**=` | Assignment and arithmetic updates, right associative |
| `&=`, `^=`, `\|=`, `<<=`, `>>=`, `&&=`, `^^=`, `\|\|=` | Bitwise and logical updates, same precedence as assignment |

For example, `-2 ** 2` is `-4`, `2 ** -3` is `0.125`, `-7 // 3` is `-3`, and `-7 % 3` is `2`. Only `=` can introduce a new variable. Boolean results print as `true` or `false`.

Word aliases are also accepted alongside symbols (never removing symbol support): `sumji`/`plus` (`+`), `vimcu`/`minus` (`-`), `pilji`/`times` (`*`), `dilcu`/`divided by` (`/`), `tenfa`/`exponent` (`**`), and `sepi`/`expects` with `e`/`je`/`and` for function parameter lists (`fancu .area sepi .w du namcu e .h du namcu jalge namcu gasnu`). Numbers greater than zero (`> 0`) are true; zero and negative numbers (`<= 0`) are false. Truth-value literals also accept `yes`, `positive`, `go'i`, `ja'a`, `je'a`, and `jetnu` as `true`, and `no`, `negative`, `jitfa`, `na'e`, `to'e`, and `no'e` as `false` (examples default to `true` and `false`). AND, OR, NAND, NOR and implication skip the right operand when the left determines the answer. Skipped expressions are still parsed.

Numbers use C double precision. Equality compares numeric values directly. Bitwise operations take signed 32-bit integers with shift counts from 0 through 31. Division by zero, nonfinite results, invalid powers and invalid shifts are compilation errors. Limits include 16 parameters per function, 256 visible functions, 4,096 body expressions, 64 expression levels including calls, and 65,536 evaluated calls per compilation. All inputs are known at compile time. Generated programs print folded results without a runtime math interpreter.

## ESP32 GPIO, delay, display and camera

The [blink example](../examples/blink/README.md) ([blink.jbo](../examples/blink/blink.jbo)) demonstrates an infinite hardware loop, [examples/display](../examples/display/README.md) demonstrates SPI/I2C displays on ESP32-C6/C5/C3, [examples/cam](../examples/cam/README.md) demonstrates OV2640 capture, and [examples/cam-ov3660](../examples/cam-ov3660/README.md) demonstrates OV3660 + external antenna on ESP32-S3-N16R8. The compiler folds variables, function arguments and arithmetic once, then emits the hardware operations in order. Hardware calls are intended as statements and do not print numeric results. Use `--emit` to inspect the operation listing. Direct execution, desktop binaries and WebAssembly reject these operations.

| Statement | Behavior |
|---|---|
| `.gpio .output(pin).` | Configure push-pull output, initially low. |
| `.gpio .high(pin).` | Set the configured pin high. |
| `.gpio .low(pin).` | Clear the configured pin low. |
| `.delay(ms).` | Wait integer milliseconds from `0` to `60,000`. |
| `rapli. ... fanmo rapli.` | Repeat the enclosed operation sequence forever. |
| `.antenna .mode(pin, ext).` | Drive RF antenna switch GPIO (`0` = internal, `1` = external). |
| `.display .spi(sclk, mosi, cs, dc, rst).` | Configure SPI display pins (ESP32-C6/C5/C3). |
| `.display .i2c(sda, scl).` | Configure I2C OLED pins (ESP32-C6/C5/C3). |
| `.display .init(type).` | Initialize display (`0` = SSD1306 128×64, `1` = ST7789 240×240, `2` = ILI9341 240×320). |
| `.display .clear(color).` | Clear display to 1-bit or RGB565 color. |
| `.display .pixel(x, y, color).` | Set a pixel. |
| `.display .rect(x, y, w, h, color).` | Fill a rectangle. |
| `.cam .sensor(model).` | Select sensor: `2640` (OV2640 default, 8-bit regs) or `3660` (OV3660, 16-bit regs). |
| `.cam .sccb(siod, sioc).` | Configure open-drain SCCB/I2C SDA and SCL pins (ESP32-S3*). |
| `.cam .sync(xclk, pclk, vsync, href).` | Configure DVP XCLK, PCLK, VSYNC and HREF pins (ESP32-S3*). |
| `.cam .data(d0, d1, d2, d3, d4, d5, d6, d7).` | Configure 8-bit parallel DVP data pins Y2..Y9 (ESP32-S3*). |
| `.cam .init(xclk_mhz).` | Enable `LCD_CAM` and `GDMA`, drive XCLK (`1..20` MHz), route DVP pins, and initialize sensor to QQVGA (`160x120`) YUV422. |
| `.cam .reg(addr, reg, val).` | Write an 8-bit value to an SCCB register (`addr` 0..127, `reg` 0..65535, `val` 0..255). |
| `.cam .capture().` | Capture one QQVGA frame into SRAM (`0x3fca0000`) and stream `P5` PGM luminance over UART0. |

Supported GPIO pins exclude strapping, flash, PSRAM, USB and UART0 pins:

- **ESP32-WROOM-32 (`esp32`):** GPIO `2, 4, 5, 12..19, 21..23, 25..27, 32, 33`
- **ESP32-C3 (`esp32-c3`):** GPIO `0, 1, 3, 4, 5, 6, 7, 10`
- **ESP32-C5 (`esp32-c5`):** GPIO `0..3, 6..10, 14..17, 22..26`
- **ESP32-C6 (`esp32-c6`):** GPIO `0, 1, 2, 3, 6, 7, 10, 11, 14, 18..23`
- **ESP32-S3 (`esp32-s3`, `esp32-s3-n8r8`, `esp32-s3-n16r8`):** GPIO `1..18, 21, 38..42, 47, 48` (all 14 camera pins must be distinct)

## Additional embedded targets

| Target | Hardware | Extra built-ins |
|---|---|---|
| `rpi-armv6`, `rpi-armv7`, `rpi-arm64` | All Raspberry Pi boards (Pi 1/Zero, Pi 2/3/4/5, Zero 2 W, CM3/4/5) + Seeed 2-Ch CAN-Bus(FD) HAT | Hosted Linux ELF (`puts`); SocketCAN (`can0`/`can1`) via MCP2518FD |
| `freebsd-x64`, `freebsd-arm64` | FreeBSD x86-64 / ARM64 | Hosted ELF (`puts`) |
| `openbsd-x64`, `openbsd-arm64` | OpenBSD x86-64 / ARM64 | Hosted ELF (`puts`) |
| `netbsd-x64`, `netbsd-arm64` | NetBSD x86-64 / ARM64 | Hosted ELF (`puts`) |
| `linux-ppc64le` | PowerPC64 LE Linux (`powerpc64le-linux-gnu`) | Hosted ELF (`puts`, ELFv2 ABI) |
| `linux-sparc64` | SPARC64 Linux (`sparc64-linux-gnu`) | Hosted SPARC V9 ELF (`puts`) |
| `cuda-ptx` | NVIDIA CUDA PTX (`nvptx64-nvidia-cuda`) | PTX 7.0 `sm_50` kernel (`jbocc_main`, `vprintf`) |
| `android-arm64`, `android-armv7`, `android-x64`, `android-x86` | All Android NDK ABIs (`arm64-v8a`, `armeabi-v7a`, `x86_64`, `x86`) | Hosted Android ELF (`puts`, Termux auto-detected) |
| `sensecap-m4-square` | Seeed Studio SenseCAP M4 Square (x86-64 Linux, LoRaWAN edge gateway) | Static `linux-x64` ELF (`_start` / syscall) |
| `sensecap-multi` | Seeed Studio SenseCAP Multi (ARM64 Linux, PoE LoRaWAN gateway) | Hosted `linux-arm64` ELF (`puts`) |
| `linkstar-h68k-v2` | Seeed Studio LinkStar-H68K V2 (RK3568 Cortex-A55, 4 GB RAM, 32 GB eMMC, 2.5GbE) | Hosted `linux-arm64` ELF (`puts`) |
| `recomputer-j4012`, `recomputer-j4012-super` | Seeed Studio reComputer J4012 Classic / Super (NVIDIA Orin NX 16GB, Cortex-A78AE v8.2) | Hosted `linux-arm64` ELF (`puts`) |
| `rp2040` | Raspberry Pi Pico / RP2040 (ARM Cortex-M0+) | GPIO `0..29`, UART0, 1 MHz timer delay |
| `xiao-mg24` | Seeed Studio XIAO MG24 / EFR32MG24 (ARM Cortex-M33) | GPIO `0..19`, EUSART0, SysTick delay (39 MHz) |
| `xiao-samd21` | Seeed Studio XIAO SAMD21 (ATSAMD21G18A Cortex-M0+ @ 48 MHz, 256 KB Flash, 32 KB RAM) | Pins `0..10`, SysTick delay (48 MHz) |
| `uno-r3` | Arduino UNO R3 (AVR ATmega328P, 16 MHz) | Pins `0..19` (D0..D13, A0..A5), USART0 9600 8N1, ms delay |
| `uno-r4-wifi` | Arduino UNO R4 WiFi [ABX00087] (Renesas RA4M1 + ESP32-S3 bridge, CAN, DAC, OPAMP, Qwiic) | Pins `0..19`, SCI2 UART, SysTick (48 MHz), `.matrix .clear().`, `.matrix .set(row, col, on).`, `.matrix .show().` |
| `zynq-7010` | 7010 AD9363 SDR Board (XC7Z010CLG400 + AD9363ABCZ, 512 MB DDR3, 32 MB QSPI) | MIO `0..53`, PS7 UART0, `.rf .init(freq_mhz).`, `.rf .reg(reg, val).` |
| `heltec-lora-v4` | Heltec WiFi LoRa 32 V4 (ESP32-S3, 16 MB Flash, 2 MB PSRAM, SX1262 915 MHz, OLED, GPS/solar) | ESP32-S3 GPIOs, `.lora .spi(sclk, mosi, miso, cs, rst, busy, dio1).`, `.lora .init(freq_mhz).`, `.lora .tx(op, byte).`, I2C OLED (`.display .i2c`) |
| `uno-q-mpu` / `uno-q-mcu` | Arduino UNO Q 2GB [ABX00162] / 4GB / GeeekPi Starter Kit (QRB2210 ARM64 Linux + STM32U585 Cortex-M33) | Debian ARM64 ELF (`uno-q-mpu`); PA0..PA15, USART1, SysTick 160 MHz (`uno-q-mcu`); Modulino Knob (rotary encoder) & Modulino Pixels (RGB LED, Qwiic I2C) |
| `esp32-p4` | ESP32-P4-WIFI6-DEV-KIT (RV32IMACF @ 400 MHz, 16 MB Flash, + ESP32-C6, MIPI-CSI/DSI, Ethernet) | GPIO `0..54`, UART0 (`0x500ca000`), LP_WDT/TIMG0, displays |
| `klayers-p4-eth` | KLAYERS ESP32-P4 Dev Board (RV32IMACF @ 400 MHz, 16 MB Flash, 100 Mbps RJ45) | GPIO `0..54`, UART0 (`0x500ca000`), LP_WDT/TIMG0, displays |
| `esp32-p4-nano` | ESP32-P4-NANO (RV32IMACF, 16 MB Flash, 32 MB PSRAM, MIPI-CSI/DSI, H.264, 100M RJ45) | GPIO `0..54`, UART0 (`0x500ca000`), LP_WDT/TIMG0, displays |
| `waveshare-s3-watch` | Waveshare ESP32-S3 2.06" AMOLED Touch Watch (ESP32-S3R8, 32 MB Flash, 8 MB PSRAM) | ESP32-S3 GPIOs, 32 MB flash sizing, CO5300 AMOLED / FT3168 touch notes |
| `m5stack-nanoc6` | M5Stack NanoC6 Dev Kit (ESP32-C6, Wi-Fi 6, Zigbee, IR, RGB LED, Grove) | ESP32-C6 GPIOs, IR TX GPIO 3, Grove SDA=2/SCL=1, Blue LED=7, RGB LED=20 |
| `m5sticks3` | M5Stack M5StickS3 (ESP32-S3, 8 MB Flash, Mini IoT dev kit) | ESP32-S3 GPIOs, 8 MB flash sizing |
| `microbit-wukong` | ELECFREAKS micro:bit Wukong Expansion Board (nRF52833 Cortex-M4) | P0 `0..31`, UARTE0, SysTick 64 MHz, `.servo .set(ch, angle).`, `.motor .set(ch, speed).` |
| `esp8266` | Freenove ESP8266 Dev Board (Xtensa LX106 @ 160 MHz, 2.4 GHz Wi-Fi) | GPIO `0, 2, 4, 5, 12..16`, UART0 (`0x60000000`), ROM `ets_delay_us` |
| `esp8266-nodemcu` | Hosyond ESP8266 ESP-12E CP2102 NodeMCU Lua (Xtensa LX106 @ 160 MHz, 4 MB Flash) | GPIO `0, 2, 4, 5, 12..16`, UART0 (`0x60000000`), ROM `ets_delay_us` |
| `esp8266-d1-mini` | D1 Mini NodeMCU ESP8266 Type-C (Xtensa LX106 @ 160 MHz, 4 MB Flash, USB-C) | GPIO `0, 2, 4, 5, 12..16`, UART0 (`0x60000000`), ROM `ets_delay_us` |
| `rak4631` | RAKwireless WisBlock (RAK19007 Base + RAK4631 Core, nRF52840 + SX1262 915 MHz LoRa) | GPIO `0..47`, UARTE0, SysTick 64 MHz, `.lora .spi`/`.init`/`.tx` |
| `waveshare-s3-epaper` | Waveshare ESP32-S3 1.69" E6 Full-Color e-Paper AIoT Dev Board (16 MB Flash) | ESP32-S3 GPIOs, `.display .spi`, `.display .init(3).` (E6 Spectra 6 e-paper) |
| `xteink-x3` | XTEINK X3 3.7" Pocket eBook Reader (ESP32-C3, 16 MB Flash, gyro page turn) | ESP32-C3 GPIOs, `.display .spi`, `.display .init(3).` (SPI e-paper) |
| `nrf54l15-dk` | Nordic Semiconductor nRF54L15-DK (ARM Cortex-M33 @ 128 MHz, BLE 6.x/Thread/Matter/Zigbee) | P1 `0..31`, UARTE00 (`0x5004a000`), SysTick 128 MHz |
| `an54lq-db-15` | Raytac AN54LQ-DB-15 Nordic nRF54L15 Demo Board (31 GPIO, chip antenna) | P1 `0..31`, UARTE00 (`0x5004a000`), SysTick 128 MHz |
| `an54lq-uat` | Raytac AN54LQ-UAT Nordic nRF54L15 BLE 6.0 UART AT Module (u.FL external antenna) | P1 `0..31`, UARTE00 (`0x5004a000`), SysTick 128 MHz |
| `klayers-s3-349` | KLAYERS ESP32-S3 3.49" IPS Touchscreen 172×640 (ESP32-S3R8, 16 MB Flash, 8 MB PSRAM) | ESP32-S3 GPIOs, `.display .spi`, `.display .init(4).` (172×640 IPS) |
| `rp2350-geek` | Waveshare RP2350 GEEK Dev Board (RP2350 Cortex-M33, 1.14" LCD, I2C, TF card) | GPIO `0..29`, UART0 (`0x40070000`), 1 MHz timer (`0x400b0028`) |
| `rp2350b-plus-w` | Waveshare RP2350B-Plus-W Dev Board (RP2350B Cortex-M33, Wi-Fi/Bluetooth) | GPIO `0..29`, UART0 (`0x40070000`), 1 MHz timer (`0x400b0028`) |
| `rp2350-matrix` | RP2350 Matrix Dev Board (8×8 RGB LED matrix, 6-axis IMU, Dout) | GPIO `0..29`, UART0 (`0x40070000`), 1 MHz timer (`0x400b0028`) |
| `nano-esp32` | Arduino Nano ESP32 [ABX00083] (u-blox NORA-W106 ESP32-S3, 16 MB Flash, 8 MB PSRAM) | ESP32-S3 GPIOs, 16 MB flash sizing |
| `teensy41` | Teensy 4.1 (NXP i.MX RT1062 ARM Cortex-M7 @ 600 MHz) | Pins `0..41`, LPUART1 (`0x40184000`), SysTick 600 MHz |
| `teensy2pp` | Teensy 2.0++ (AVR AT90USB1286 @ 16 MHz, USB HID/ISP) | Pins `0..19` (PORTD/B/C), USART 9600 8N1, ms delay |
| `artemis-atp` | SparkFun RedBoard Artemis ATP (Apollo3 Cortex-M4F, 1 MB Flash, Qwiic, MEMS mic) | Pins `0..47`, SysTick delay |
| `adf4351-rf` | RF Signal Generator Dev Board (35 MHz–4.4 GHz, ADF4351, SPI lock detect, STM32) | Pins `0..15`, USART1, SysTick delay |
| `nucleo-l010rb` | ST NUCLEO-L010RB Nucleo-64 (STM32L010RB Cortex-M0+, 128 KB Flash) | PA0..PA15 (`0..15`), USART1, SysTick delay |
| `thinknode-m2` | ThinkNode M2 LoRa (ESP32-S3 + SX1262 915 MHz + 1.3" OLED, 16 MB Flash) | ESP32-S3 GPIOs, `.lora .spi`/`.init`/`.tx`, I2C OLED (`.display .i2c`) |
| `esp32-c6-watch` | ESP32-C6 2.06" AMOLED Touch Watch 410×502 (RV32IMAC, 16 MB Flash, AI voice) | ESP32-C6 GPIOs, 16 MB flash sizing, display support |
| `esp32-st7789-19` | ESP32 16MB + integrated 1.9" ST7789 170×320 TFT LCD (Xtensa LX6) | ESP32 GPIOs, 16 MB flash sizing |
| `esp32-2432s028r` | ESP32-2432S028R 2.8" ILI9341 240×320 Resistive Touch (CYD, Xtensa LX6) | ESP32 GPIOs, UART0, 4 MB flash sizing |
| `esp32-s3-eth-poe` | ESP32-S3 Ethernet Dev Board w/ PoE (RJ45 10/100, camera, TF card, 16 MB Flash) | ESP32-S3 GPIOs, `.cam .*` camera interface, 16 MB flash sizing |
| `esp32-s3-cam-ov3660` | Waveshare ESP32-S3-CAM-OV3660 (OV3660 DVP, SPI/QSPI display, audio, 16 MB Flash) | ESP32-S3 GPIOs, `.cam .*` OV3660 (16-bit SCCB), 16 MB flash sizing |
| `esp32-d1-mini` | Type-C D1 Mini NodeMCU ESP32 (ESP32-WROOM-32 Xtensa LX6, 4 MB Flash, 5V USB-C) | ESP32 GPIOs, UART0, 4 MB flash sizing |
| `esp32-devkitc-32` | ESP32-DevKitC-32 (ESP-32S Xtensa LX6, CP2102, 4 MB Flash, 30-pin shield) | ESP32 GPIOs, UART0, 4 MB flash sizing |
| ADA254 (peripheral) | Adafruit MicroSD Card Breakout Board+ [ADA254] (5V/3.3V SPI, `CLK`/`DO`/`DI`/`CS`/`CD`) | See [examples/microsd](../examples/microsd/README.md) |
| T-Radar A121 (peripheral) | LILYGO T-Radar V1.0 (Acconeer A121 PCR SPI, `CS`/`CLK`/`MISO`/`MOSI`/`INTERRUPT`/`ENABLE`) | See [examples/t-radar](../examples/t-radar/README.md) |
| EPM240 (CPLD) | Altera / Intel MAX II EPM240T100C5 CPLD (240 LE, 50 MHz, 10-pin JTAG) | Verilog starter in [examples/epm240](../examples/epm240/README.md) |

Only use pins that are available on your board, and check for board-specific connections including JTAG. Delays busy-wait and are not precise scheduling guarantees.

### Passing pointer arrays to C

In `jbo --run`, pointer slots use byte offsets and take one native pointer each (4 bytes on WebAssembly, 8 on 64-bit desktops). Reserve enough space for every slot. For example, pass a single shader source to GLES2 with the following calls after creating a shader.

```jbo
bartu_fancu gles2 glShaderSource u32 i32 ptr ptr -> void.
sources = ffi_alloc(8).
ffi_write_str(sources, 0, "void main() { gl_Position = vec4(0.0); }").
glShaderSource(shader, 1, sources, null).
ffi_free(sources).
```

`ffi_write_str` stores a pointer to an interned string. The pool holds up to 256 distinct strings of up to 1023 bytes each. `ffi_write_ptr(buf, offset, ptr)` stores an existing pointer or `null`. Both writes return 1 on success and 0 on failure. `ffi_read_ptr(buf, offset)` returns a borrowed pointer. Freeing the slot buffer leaves its targets alone. Never free interned strings.

On WebGL 1.0, use the `glfw` alias for the canvas context and either `gl` or `gles2` for the portable GLES2 calls. Declare the last parameter of `glVertexAttribPointer` and `glDrawElements` as `u64` for byte offsets into bound buffers.

### Local package imports

Pass a trusted parent directory with `--package-path DIR` or set
`JBO_PACKAGE_PATH` for script outputs launched by `jbo run`. The option
takes precedence. Without a root, require statements keep their historical
validation-only behavior. For a checkout at `DIR/graphics`, use

```jbo
sarcu_girzu github.com/jbo-org/graphics.
sarcu_girzu github.com/jbo-org/graphics assets.
pilno .graphics .input.
.pressed(0, 1).
```

The final coordinate component selects the local directory and package name.
The optional second token selects a library output (defaulting to the
package name). The loader compiles listed files in order, once per coordinate
and output, restoring the caller's package and imports afterwards. Only use
trusted checkouts. Library initialization runs with the script's FFI access.
Local resolution ignores the host and provider for directory lookup, rejects
version selectors, and does not fetch, run shell outputs or execute build steps. Library
`jbo_deps` entries may name another library in the same manifest or a full
package coordinate. The loader rejects cycles. In a WASM
host, mount the package and manifest sources in the virtual filesystem first.

### Graphics buffers and events

Functions may return `ptr`, including null. Use `ffi_read_u8(buf, offset)`
and `ffi_write_u8(buf, offset, value)` with integer byte offsets and values
from 0 through 255. As with other raw pointer operations, the caller must
keep the buffer alive and stay within its allocation. A successful write
returns 1.

`ffi_load_file(path, size_out)` returns an owned pointer to a binary file
with one additional zero byte. Supply a writable four-byte buffer for the
signed length excluding the terminator. Failure returns null and zero length.
Free the data and size buffer separately with `ffi_free`. Files must be
seekable and fit in a signed 32-bit length. `ffi_save_file(path, buf, size)`
creates or overwrites a binary file, returning 1 on success and 0 on I/O
failure. Use a file buffer with `ffi_write_ptr` for shader source exceeding
the 1024-byte sentence limit. Interned literal addresses remain stable until
process exit. Direct interpreter pointers no longer consume host handle slots.

The CLI exposes a built-in event library alongside GLFW.

```jbo
cpacu_sorcu jbo_input "builtin".
bartu_fancu jbo_input input_listen ptr -> i32.
bartu_fancu jbo_input input_next ptr -> i32.
```

Call `input_listen(window)` once after opening the window. It resets the
single-window queue, replaces native GLFW callbacks and returns 1 on success.
Use the library alias `glfw` on desktop. After polling, call
`input_next(record)` with 32 writable bytes until it returns zero. The return
value is the event kind. The first four i32 fields are kind, identifier,
action and cumulative dropped count. Two f64 fields at offsets 16 and 24
carry additional data. The queue discards the oldest entry beyond 256 events.

| Kind | Identifier | Action | Additional data |
|---|---|---|---|
| 1 | GLFW key | release 0, press 1, repeat 2 | native scan code and modifiers |
| 2 | Unicode code point | 0 | unused |
| 3 | mouse button | release 0, press 1 | native modifiers in second field or browser position |
| 4 | 0 | 0 | horizontal and vertical scroll in backend units |
| 5 | browser contact ID | end 0, start 1, move 2, cancel 3 | canvas x and y |
| 6 | native joystick ID | disconnect 0, connect 1 | unused |

For an offline WebGL build of the compiler, run `bash scripts/build_wasm.sh build-web`.
Web graphics smoke tests live in the separate graphics project.
