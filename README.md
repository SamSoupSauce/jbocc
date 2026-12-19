# jbocc — The Lojban Compiler

An ahead-of-time compiler and evaluator for a small Lojban subset, written in C11.

## Compile directly to assembly

The C11 compiler emits assembly or WebAssembly directly. The default assembly target is Linux x86-64 ELF in GNU AT&T syntax. Use -S or --asm. The old --c option has been removed. Build once as shown below, then run

```sh
./build/jbocc -S scope.jbo > scope.S
as --64 scope.S -o scope.o
ld scope.o -o scope
./scope
```

The .S file contains no preprocessor directives. Alternatively, use `cc -nostdlib -static scope.S -o scope`.

## Build and try printing
 
Use CMake 3.16+, Unix Make and a C11 compiler. The CTest suite uses sh, mktemp, diff, grep and GNU binutils on x86-64 Linux. Run these commands from the repository root. CMakeLists.txt is the sole build definition. CMake generates Makefiles in build/. For detailed test output run `(cd build && ctest -V)`.

```sh
cmake -S . -B build -G "Unix Makefiles"
make -C build
make -C build test
./build/jbocc print.jbo
./build/jbocc -e print.jbo
./build/jbocc --english --asm print.jbo > print.S
as --64 print.S -o print.o
ld print.o -o print-demo
./print-demo
```

The compiler treats `mi cusku lu mi citka ti li'u` as a print instruction by convention. The quote is data and asserts no facts. Default output is `mi citka ti`. With `--english` or `-e`, both the interpreter and the compiled print-demo output only `I eat this.` followed by a newline. Run `./build/jbocc --help` for all options. Translation happens during compilation.

Default printing normalizes case and spacing and accepts 1–11 words of letters and apostrophes, up to 127 characters, without nested quotes or sentence separators. English mode accepts only three words inside the quotation. Use mi or do as subject, prami, pendo, nelci or citka as predicate and mi, do or ti as object. Other translations give a line-numbered error. --english affects only print instructions.

## Natural sentences

```sh
echo 'mi prami do .i xu do se prami mi' | ./build/jbocc
./build/jbocc --emit natural.jbo
./build/jbocc --asm natural.jbo > program.S
as --64 program.S -o program.o
ld program.o -o program
./program
```

The first example says “I love you” and asks “Are you loved by me?” with the places reversed by se. Both clauses compile to the same relation and argument order, so the answer is yes.
The full natural.jbo example prints yes, yes, unknown, yes, yes, unknown on successive lines.

A **bridi** is a predication. Its **sumti** supply arguments. Its **selbri** is a predicate expression. A **brivla** is a predicate word, which can be a **gismu** (root), **lujvo** (compound word), or **fu'ivla** (borrowing). A **tanru** combines predicate units into a phrase. See [The Basic Components](https://www.lojban.org/publications/level0/brochure-utf/comp.html).

 * `include/brivla.h` enumerates the four implemented roots and the three word classes. The language has an open vocabulary. The compiler models just two places per implemented predicate.
 * `include/gismu.h` lists all 1,342 distinct five-letter headwords from the [1994-09-26 official list](https://www.lojban.org/publications/wordlists/gismu.txt), excluding 94 shorter entries. Catalog membership enables diagnostics only.
 * `include/cmavo.h` separates the three grammatical families below. The parser keeps operators separate from the modifier and head of a tanru before generating relation indices.

| Family | Members and meaning | Implementation |
|---|---|---|
| SE | se, te, ve, xe exchange x1 with x2, x3, x4, x5 respectively | se swaps arguments. Higher places are unavailable. |
| NAhE | je'a affirms, na'e means other than, no'e marks a neutral midpoint, to'e marks the opposite | Only je'a executes. Scalar opposition is not Boolean negation. |
| NA | na negates a bridi, ja'a affirms it | Store explicitly negative facts separately. No consistency checking or inference. |

### Natural fragment

Separate sentences with newlines or a whitespace-delimited .i. A leading .i is optional.

```
sentence = [xu] argument [na | ja'a] selbri [be] argument
selbri   = [je'a] [se] predicate | predicate predicate
```

A linked second argument introduced with be optionally ends in be'o. No internal links on a modifier, bei chains or nested tanru. Each ordered pair of predicates forms a distinct opaque binary relation. For example, asserting mi nelci pendo do does not assert mi pendo do. Only explicit matching evidence produces yes, even for a negative question. Both polarities may coexist. The two execution paths use the same 40 relation identifiers (4 simple and 16 compound, each with two polarities).


## Optional custom syntax — compile logic to standalone x86-64 Linux assembly

```sh
./build/jbocc --asm logic.jbo > program.S
as --64 program.S -o program.o
ld program.o -o program
./program
```

The generated file defines _start and needs no runtime library.
The test suite builds generated programs with GNU as and ld, runs them and compares their output with expected results.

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

Only --asm accepts test directives. It also compiles the facts and questions described below. There is no variable binding inside expressions, rule inference or persistent storage. Limits are 64 expression levels including parentheses and 65536 expression nodes across the file.

## Original evaluator and instruction listing

Build with a C11 compiler. Make and a POSIX shell are used for the test suite.

```sh
./build/jbocc example.jbo
./build/jbocc --emit example.jbo
```

Omit the file to read standard input until EOF.

```sh
printf 'mi prami do\nxu mi prami do\nmi prami ma\n' | ./build/jbocc
```

This asserts “I love you”, asks “Do I love you?” and asks “Whom do I love?”.
The answers are `yes` and `ma = do`. With `--emit` the same input prints the compiled instructions instead of executing them.

```
ASSERT prami(mi, do)
ASK prami(mi, do)
FIND prami(mi, ma)
```

## Supported fragment

Basic form, before the extensions above, case insensitive. Blank lines and text from # onward are ignored.

```
line      = [xu] argument predicate argument
argument  = mi | do | ti | ta | tu | ma
predicate = prami | pendo | nelci | citka
```

The predicates mean loves, is a friend of, likes and eats. The evaluator treats mi (me), do (you), ti, ta and tu (pointed-out things) as fixed symbols. Use xu for a yes/no question or replace either argument with ma for a lookup. Only one ma is allowed and it cannot accompany xu.

Compilation validates the entire file before execution. Questions see only earlier facts in the same run. Missing matches yield unknown. Duplicate facts collapse and answers follow the argument order above. No inference, automatic symmetry, general negation, punctuation, omitted places or general Lojban parsing. Input is plain text limited to 1024 bytes per line and 4096 instructions. Instructions live in memory and the printed listing is for inspection.

## Source layout

- `src/main.c` handles input, owns the instruction buffer and runs the evaluator.
- `src/natural.c` parses natural sentences and lowers them into instructions.
- `src/backend.c` parses custom tests and emits standalone x86-64 Linux assembly.
- `src/print.c` compiles quotes and translates the supported subset.
- `include/compiler.h` declares the shared instruction format, state and module interfaces.

Each module compiles separately. Run `make -C build clean` to remove the executable and object files. Generated programs have no dependency on these modules or headers.

The command line uses [cofyc/argparse](https://github.com/cofyc/argparse), bundled under vendor/argparse with its MIT license.

The backend shares the evaluator with direct execution. Every program in the current subset is straight-line and has no runtime inputs. The compiler resolves facts, scopes and expressions at compile time. It emits the resulting lines in .rodata, then writes them with a Linux syscall loop handling short writes and EINTR. Empty programs only exit. Runtime inputs or branches would require additional lowering.

## Lexical fact scopes

Run `./build/jbocc scope.jbo` or inspect the compiled program with `./build/jbocc --asm scope.jbo`. Put tu'e and tu'u on separate lines to open and close a block. Indentation is optional. The scope semantics are a compiler convention. Up to 64 scopes can nest.

Each block sees earlier assertions in its enclosing context. On exit it drops only facts introduced locally, preserving inherited facts even if repeated. A sibling cannot see those local additions. Queries and tests use the current context. Printing has immediate effects. Explicit negative facts remain independent of positive ones. This implements lexical scope for facts only, without variables, closures or function definitions.

The example prints the visible objects from the innermost scope outwards.

```
ma = ti, ta, tu
ma = ti, ta
ma = ti
```

## Target selection and portability

```sh
./build/jbocc -S --target macos-arm64 scope.jbo > scope.S
./build/jbocc --wasm scope.wasm scope.jbo
node run.mjs scope.wasm
```

The linux-x64 and linux-riscv targets use Linux syscalls and link directly with a matching linker. The other targets use main and puts via the destination platform's C runtime. Link with a native Clang toolchain and platform SDK, e.g. clang scope.S -o scope on an ARM64 Mac. On Windows use the Clang driver with the Visual Studio SDK. Target selection is explicit, independent of the build host.

| Target | ABI and object format |
|---|---|
| linux-x64 | Linux syscall ABI, ELF |
| linux-riscv | RV64GC, LP64D, Linux syscalls, ELF |
| linux-arm64 | AAPCS64, ELF |
| macos-x64 | x86-64 Darwin, Mach-O |
| macos-arm64 | ARM64 Darwin, Mach-O |
| windows-x64 | Microsoft x64, COFF |
| windows-arm64 | Windows ARM64, COFF |

The portable Wasm target exports memory and run(), and imports env.write(i32 pointer, i32 byteCount) for UTF-8 output. See run.mjs for a minimal Node host. It is a custom host interface, not WASI. A browser or embedded engine needs the same import. Use a separate output file because --wasm replaces its destination.

CTest runs the Linux native suite on x86-64 Linux, the portable tests when Node is available, and optional cross-assembly checks on Linux with a multi-target Clang. Pass -DCLANG_EXECUTABLE=/path/to/clang when configuring to select a specific assembler. Assembling objects alone does not verify linking or runtime behavior on the destination.

All current programs are closed expressions and fixed output. Benchmark compilation separately from startup and output. Meaningful throughput comparisons with LuaJIT need runtime arguments, repeated computation and matching workloads without console I/O in the timed section. No performance parity is claimed.

## RISC-V Linux boards

Use linux-riscv for 64-bit Linux systems compatible with [Debian riscv64](https://wiki.debian.org/RISC-V/). The target uses RV64GC and the LP64D ABI. No vector extension, C library or dynamic loader is required. RV32 microcontrollers and bare-metal firmware need separate backends.

```sh
./build/jbocc -S --target linux-riscv scope.jbo > scope-rv.S
clang --target=riscv64-linux-gnu -march=rv64gc -mabi=lp64d -c scope-rv.S -o scope-rv.o
ld.lld scope-rv.o -o scope-rv
qemu-riscv64 ./scope-rv
```

## Continuous integration

Pushes, pull requests and manual dispatch build seven compiler artifacts. Download the artifact named `jbocc-<host>` from the Actions run. Choose the machine that runs the compiler. The `-S --target` option independently selects the generated assembly target and defaults to linux-x64.

| Compiler host | Build and checks |
|---|---|
| linux-x64, linux-arm64, macos-x64, macos-arm64, windows-x64 | Native Release builds and example execution |
| linux-riscv | Static RV64GC LP64D cross-build on Linux x64. QEMU runs the compiler and a program it generates. |
| windows-arm64 | MSVC ARM64 cross-build on Windows x64. CI checks the PE architecture, then downloads and runs the artifact on Windows ARM64. |

Extract the downloaded ZIP. Windows includes jbocc.exe directly. On Linux and macOS unpack the enclosed tar.gz to preserve executable permissions. The archives include license notices and the source revision. Python 3 is used by the native test driver only.

## GitHub Releases

Push a version tag on a commit containing this workflow to publish a release. The workflow accepts three numeric components with an optional lowercase v prefix, such as `v1.2.3` or `1.2.3`. A suffix like `-rc.1` marks a prerelease. Build metadata such as `+build.4` is optional.

```sh
git tag -a v1.2.3 -m "jbocc v1.2.3"
git push origin v1.2.3
```

CI waits for all seven builds and Windows ARM64 verification, checks the five tarballs and two Windows ZIPs, and attaches them with SHA256SUMS and generated notes to the [release](https://github.com/SamSoupSauce/jbocc/releases). Pushes to main test packaging without publishing. Pull requests, manual runs and unrelated tags cannot publish. Only the publication job gets contents write permission. Use a new version for each release.
