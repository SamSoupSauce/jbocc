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

Compilation validates the entire file before execution. Questions see only earlier facts in the same run. Missing matches yield unknown. Duplicate facts collapse and answers follow the argument order above. No inference, automatic symmetry, general negation, punctuation, omitted places or general Lojban parsing. Input is plain text limited to 1024 bytes per line and 4096 instructions. Instructions live in memory and the printed listing is for inspection.

### Natural fragment

Separate sentences with newlines or a whitespace-delimited .i. A leading .i is optional.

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

Assembly, WebAssembly and `--run` accept test directives. The `--emit` listing does not. There is no variable binding inside expressions, rule inference or persistent storage. Limits are 64 expression levels including parentheses and 65536 expression nodes across the file.

## Lexical fact scopes

Run `jbocc --run scope.jbo` or inspect the compiled program with `jbocc -S -o - scope.jbo`. Put tu'e and tu'u on separate lines to open and close a block. Indentation is optional. The scope semantics are a compiler convention. Up to 64 scopes can nest.

Each block sees earlier assertions in its enclosing context. On exit it drops only facts introduced locally, preserving inherited facts even if repeated. A sibling cannot see those local additions. Queries and tests use the current context. Printing has immediate effects. Explicit negative facts remain independent of positive ones. This implements lexical scope for facts only, without variables, closures or function definitions.

The example prints the visible objects from the innermost scope outwards.

```
ma = ti, ta, tu
ma = ti, ta
ma = ti
```
