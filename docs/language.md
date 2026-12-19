# jbocc language reference


A **bridi** is a predication. Its **sumti** supply arguments. Its **selbri** is a predicate expression. A **brivla** is a predicate word, which can be a **gismu** (root), **lujvo** (compound word), or **fu'ivla** (borrowing). A **tanru** combines predicate units into a phrase. See [The Basic Components](https://www.lojban.org/publications/level0/brochure-utf/comp.html).

 * `include/brivla.h` enumerates the four implemented roots and the three word classes. The language has an open vocabulary. The compiler models just two places per implemented predicate.
 * `include/gismu.h` lists all 1,342 distinct five-letter headwords from the [1994-09-26 official list](https://www.lojban.org/publications/wordlists/gismu.txt), excluding 94 shorter entries. Catalog membership enables diagnostics only.
 * `include/cmavo.h` separates the three grammatical families below. The parser keeps operators separate from the modifier and head of a tanru before generating relation indices.

| Family | Members and meaning | Implementation |
|---|---|---|
| SE | se, te, ve, xe exchange x1 with x2, x3, x4, x5 respectively | se swaps arguments. Higher places are unavailable. |
| NAhE | je'a affirms, na'e means other than, no'e marks a neutral midpoint, to'e marks the opposite | Only je'a executes. Scalar opposition is not Boolean negation. |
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

Use a period to separate sentences. The final period is optional. In a period-delimited source, newlines are whitespace everywhere except inside a token or after a `#` comment, which ends at the physical newline. End each independent statement with a period, including scope markers. For example, `mi citka ti. xu mi citka ti.` produces `yes`. Decimal points, leading dots in names and the Lojban separator `.i` are preserved. Separate a number from the next numeric statement with a space after the period, as in `1. 2.`. Use a separate full stop before a dotted call, as in `x = 2. .square(x).`

For compatibility, sources without any full-stop separators use the original newline-separated syntax. Natural sentences can still use whitespace-delimited `.i`.

```
sentence = [xu] argument [na | ja'a] selbri [be] argument
selbri   = [je'a] [se] predicate | predicate predicate
```

A linked second argument introduced with be optionally ends in be'o. No internal links on a modifier, bei chains or nested tanru. Each ordered pair of predicates forms a distinct opaque binary relation. For example, asserting mi nelci pendo do does not assert mi pendo do. Only explicit matching evidence produces yes, even for a negative question. Both polarities may coexist. The two execution paths use the same 40 relation identifiers (4 simple and 16 compound, each with two polarities).

## Quoted printing

The compiler treats `mi cusku lu mi citka ti li'u` as a print instruction by convention. The quote is data and asserts no facts. Default output is `mi citka ti`. With `--english` or `-e`, both the interpreter and the compiled print-demo output only `I eat this.` followed by a newline. Run `jbocc --help` for all options. Translation happens during compilation.

Default printing normalizes case and spacing and accepts 1–11 words of letters and apostrophes, up to 127 characters, without nested quotes or sentence separators. English mode accepts only three words inside the quotation. Use mi or do as subject, prami, pendo, nelci or citka as predicate and mi, do or ti as object. Other translations give a line-numbered error. --english affects only print instructions.
## Boolean expressions

`logic.jbo` uses a **custom prefix language**, not standard Lojban grammar.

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

## Lexical fact scopes

Run `jbocc --run scope.jbo` or inspect the compiled program with `jbocc -S -o - scope.jbo`. Use tu'e and tu'u as standalone statements to open and close a block. Indentation is optional. The scope semantics are a compiler convention. Up to 64 scopes can nest.

Each block sees earlier assertions in its enclosing context. On exit it drops only facts introduced locally, preserving inherited facts even if repeated. A sibling cannot see those local additions. Queries and tests use the current context. Printing has immediate effects. Explicit negative facts remain independent of positive ones. Math bindings and function definitions also follow these blocks.

The example prints the visible objects from the innermost scope outwards.

```
ma = ti, ta, tu
ma = ti, ta
ma = ti
```

## Math and functions

These are jbocc extensions. The [Lojban root list](https://mw.lojban.org/papri/Simple_gismu) supplies the words `fancu` (function), `gasnu` (does) and `fanmo` (end).

```text
fancu .square(x) gasnu
    x ** 2.
fanmo fancu.

fancu .sum .of .squares(a, b) gasnu
    first = .square(a).
    second = .square(b).
    first + second.
fanmo fancu.

.sum .of .squares(3, 4).
```

This prints `25`. Define functions before use. Each segment of a function name starts with a dot followed by a letter or underscore and then letters, digits or underscores. Whitespace separates segments. Identifiers are case insensitive. Calls always use parentheses, even with zero arguments. Arguments evaluate left to right.

A header ends with `gasnu`. The body contains one or more math expressions and returns the last value. The two-word marker `fanmo fancu` means “end function” in jbocc. It is a compiler convention, not a claim about standard Lojban grammar. It can share a line with the body and the next statement. Bare `fanmo` no longer closes a definition. The markers themselves delimit the header and body, so the following definition and call work on a single line.

```text
fancu .square(x) gasnu x**2. fanmo fancu. .square(7).
```

Bodies cannot contain nested declarations, bridi or print statements.

Parameters and local assignments belong to each call. Free variables resolve through the definition's lexical environment, including later updates to the same binding. A caller's local names cannot replace those bindings. Updates in a function or a `tu'e` block create local copies of inherited bindings. The enclosing values remain intact on exit.

### Expressions

Write one expression per sentence. Top-level assignments store a value silently. Other expressions print their result, including calls and increment or decrement expressions. The optional prefix `math` explicitly selects the expression parser. Use parentheses to group operands. The following list runs from highest to lowest precedence.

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

For example, `-2 ** 2` is `-4`, `2 ** -3` is `0.125`, `-7 // 3` is `-3`, and `-7 % 3` is `2`. Only `=` can introduce a new variable. Boolean results print as `true` or `false`. Zero is false, all other numbers are true. AND, OR, NAND, NOR and implication skip the right operand when the left determines the answer. Skipped expressions are still parsed.

Numbers use C double precision. Equality compares numeric values directly. Bitwise operations take signed 32-bit integers with shift counts from 0 through 31. Division by zero, nonfinite results, invalid powers and invalid shifts are compilation errors. Limits include 16 parameters per function, 256 visible functions, 4,096 body expressions, 64 expression levels including calls, and 65,536 evaluated calls per compilation. All inputs are known at compile time. Generated programs print folded results without a runtime math interpreter.

## ESP32-C3 GPIO and delay

The [blink example](../blink.jbo) demonstrates an infinite hardware loop. The compiler folds variables, function arguments and arithmetic once, then emits the hardware operations in order. Hardware calls are intended as statements. They do not print numeric results. Use `--emit` to inspect the operation listing. Direct execution, desktop binaries and WebAssembly reject these operations.

| Statement | Behavior |
|---|---|
| `.gpio .output(pin).` | Configure push-pull output, initially low. |
| `.gpio .high(pin).` | Set the configured pin using GPIO_OUT_W1TS. |
| `.gpio .low(pin).` | Clear the pin using GPIO_OUT_W1TC. |
| `.delay(ms).` | Wait using the C3 ROM ets_delay_us routine. Takes integer milliseconds from 0 to 60,000. |
| `rapli. ... fanmo rapli.` | Repeat the enclosed operation sequence forever. |

Use one nonempty, top-level loop at the end of a program. Use GPIO 0, 1, 3, 4, 5, 6, 7 or 10 only when available on your board. The compiler excludes strapping, flash, USB and UART pins. Check for board-specific connections, including JTAG. Delays busy-wait and are not precise scheduling guarantees.
