# jbocc — The Lojban Compiler

[![CI](https://github.com/SamSoupSauce/jbocc/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/SamSoupSauce/jbocc/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/SamSoupSauce/jbocc?label=latest%20release)](https://github.com/SamSoupSauce/jbocc/releases/latest)
[![License MPL 2.0](https://img.shields.io/badge/license-MPL--2.0-blue)](LICENSE)

jbocc compiles a small subset of Lojban to native assembly or WebAssembly. It resolves facts, questions and lexical scopes at compile time. The current language has no runtime input.

```sh
jbocc --eval "mi citka ti .i mi citka ma" -o meal
./meal
jbocc --run --eval "mi citka ti .i mi citka ma"
# ma = ti
```

**Version note.** Math and function definitions are available on `main` after [v0.2.0](https://github.com/SamSoupSauce/jbocc/releases/tag/v0.2.0). [Build from source](#build-from-source) or download a [recent CI artifact](https://github.com/SamSoupSauce/jbocc/actions/workflows/ci.yml) to try them.

## Math and functions

```text
fancu .area .of .rectangle(width, height) gasnu
    width * height.
fanmo fancu.

.area .of .rectangle(6, 7).
```

The call prints `42`. The dotted words form one name. A body can use local assignments and returns its final expression. The two words `fanmo fancu` close the function. With period separators the same program fits on one line or wraps across many.

```sh
jbocc --run --eval "fancu .area .of .rectangle(w,h) gasnu w*h. fanmo fancu. .area .of .rectangle(6,7)."
```

```sh
jbocc --run functions.jbo
jbocc --run --eval '2 ** 3 + 4 * 5'
jbocc math.jbo -o math-demo
./math-demo
```

See [functions.jbo](functions.jbo), [math.jbo](math.jbo) and the [operator reference](docs/language.md#math-and-functions). These extensions are folded at compile time.

## Install a release

Choose the host that will **run jbocc**. Every build can generate assembly for all seven targets. Download the archive and [SHA256SUMS](https://github.com/SamSoupSauce/jbocc/releases/latest/download/SHA256SUMS) from the same release.

| Host | Target name | Latest download |
|---|---|---|
| Linux x86-64 | `linux-x64` | [jbocc-linux-x64.tar.gz](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-linux-x64.tar.gz) |
| Linux ARM64 | `linux-arm64` | [jbocc-linux-arm64.tar.gz](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-linux-arm64.tar.gz) |
| Linux RISC-V 64, RV64GC LP64D | `linux-riscv` | [jbocc-linux-riscv.tar.gz](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-linux-riscv.tar.gz) |
| macOS Intel | `macos-x64` | [jbocc-macos-x64.tar.gz](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-macos-x64.tar.gz) |
| macOS Apple Silicon | `macos-arm64` | [jbocc-macos-arm64.tar.gz](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-macos-arm64.tar.gz) |
| Windows x64 | `windows-x64` | [jbocc-windows-x64.zip](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-windows-x64.zip) |
| Windows ARM64 | `windows-arm64` | [jbocc-windows-arm64.zip](https://github.com/SamSoupSauce/jbocc/releases/latest/download/jbocc-windows-arm64.zip) |

### Linux and macOS

In the download directory, set `host` to the target name from the table. This installs for your user and updates the current shell. Add the export line to your shell profile for future sessions.

```sh
host=linux-x64
archive="jbocc-$host.tar.gz"
(
  set -eu
  grep -F "  $archive" SHA256SUMS > "$archive.sha256"
  if [ "$(uname -s)" = Darwin ]; then
    shasum -a 256 -c "$archive.sha256"
  else
    sha256sum -c "$archive.sha256"
  fi
  mkdir -p "$HOME/.local/bin" "$HOME/.local/share/jbocc"
  tar -xzf "$archive" -C "$HOME/.local/share/jbocc"
  install -m 755 "$HOME/.local/share/jbocc/jbocc" "$HOME/.local/bin/jbocc"
)
export PATH="$HOME/.local/bin:$PATH"
jbocc --help
```

### Windows PowerShell

Run in the download directory. Select `windows-arm64` for ARM devices or `windows-x64` for Intel and AMD machines.

```powershell
$platform = 'windows-x64'
$archive = "jbocc-$platform.zip"
$hash = (Get-FileHash $archive -Algorithm SHA256).Hash
if ((Get-Content SHA256SUMS) -notcontains "$hash  $archive") { throw 'Checksum mismatch' }
$bin = Join-Path $env:LOCALAPPDATA 'Programs\jbocc'
Expand-Archive -LiteralPath $archive -DestinationPath $bin -Force
$userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
if (($userPath -split ';') -notcontains $bin) {
    [Environment]::SetEnvironmentVariable('Path', "$bin;$userPath", 'User')
}
$env:Path = "$bin;$env:Path"
jbocc --help
```

## Command line

```text
jbocc [options] (FILE | - | --eval STR)
```

Supply exactly one input. With no input jbocc writes `Error: no input files` to stderr and exits with status 2. Use `-` explicitly to read stdin.

| Option | Behavior |
|---|---|
| `--eval "STR"` | Compile a quoted source string. Accepts multiple lines. |
| `-t NAME`, `--target NAME` | Select a native target from the table above. Defaults to the compiler host. |
| `--list-targets` | List the seven assembly targets. |
| `-S`, `--asm` | Write assembly and stop before assembling. |
| `-c`, `--compile` | Write a relocatable object without linking. |
| `-o FILE`, `--output FILE` | Set the executable, object or assembly filename. Use `-S -o -` for stdout. |
| `--wasm FILE` | Write a WebAssembly module to FILE. |
| `--run` | Evaluate the program and print its results. |
| `--emit` | List instructions for natural sentences. |
| `-e`, `--english` | Translate supported quoted print statements into English. |
| `-h`, `--help` | Show usage. |

The default is to build an executable. Choose at most one of `-c`, `-S`, `--run`, `--emit` and `--wasm`. The options `--target` and `-o` apply to native compilation only. See the [language reference](docs/language.md) for the grammar, vocabulary, scope rules and limitations.

```sh
jbocc --run -e --eval "mi cusku lu mi citka ti li'u"
# I eat this.
printf 'mi citka ti\nxu mi citka ti\n' | jbocc --run -
# yes
jbocc --emit --eval "mi citka ti"
# ASSERT citka(mi, ti)
```

### Native compiler driver

Run these examples from the repository root. Each command selects a different stopping point.

```sh
jbocc -S scope.jbo                 # scope.S
jbocc -c scope.jbo                 # scope.o
jbocc scope.o -o scope             # link the saved object
./scope
jbocc scope.jbo -o demo            # compile and link in one command
jbocc -S -o - scope.jbo            # inspect assembly on stdout
jbocc -c -o meal.o --eval "mi citka ti"
```

The default executable is `a.out` on Linux and macOS, or `a.exe` for Windows. With `-S` or `-c`, the compiler replaces the input extension with `.S` or `.o` in the current directory. Stdin and inline sources default to `a.S` or `a.o`. On Windows, use `jbocc scope.jbo -o demo.exe` and run `.\demo.exe`.

**Toolchain requirements.** Assembly emission, WebAssembly and evaluation work with jbocc alone. Object generation and linking pass assembly to the system toolchain without generating C. Install GCC or Clang on Linux, Xcode Command Line Tools on macOS, or Clang with the Visual Studio C++ tools and Windows SDK on Windows. The driver uses `cc` on Linux and `clang` on Windows and macOS. Set `JBOCC_CC` to override the native tool executable. Use a single executable path without extra flags.

Cross-compiling uses Clang (`JBOCC_CLANG` overrides its path). Cross-linking requires a target linker and any platform SDKs or runtime libraries. Linux x64 and RV64GC use a standalone `_start` and direct Linux syscalls, with LLD for cross-linking. Other targets export `main` and use the platform C runtime. The driver currently links one complete program object (`.o` or `.obj`) at a time.

```sh
jbocc -S --target macos-arm64 scope.jbo -o apple.S
jbocc -c --target windows-x64 scope.jbo -o win.o
jbocc --target linux-riscv scope.jbo -o scope-rv
qemu-riscv64 ./scope-rv
```

### WebAssembly

```sh
jbocc --wasm scope.wasm scope.jbo
node run.mjs scope.wasm
```

The module exports memory and run(). It imports env.write(i32 pointer, i32 byteCount) for UTF-8 output. [run.mjs](run.mjs) provides the host interface.

## Build from source

Use a C11 compiler and CMake 3.20 or newer for the commands below. Run these commands from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Run `./build/jbocc --help` on Unix or `.\build\Release\jbocc.exe --help` with the Visual Studio generator. CTest uses GNU binutils on Linux x64, Node.js for WebAssembly and a multi-target Clang for cross-assembly on Linux.

## Continuous integration

Pushes, pull requests and manual dispatch build seven compiler artifacts. Download the artifact named `jbocc-<host>` from the Actions run. Choose the machine that runs the compiler. The `--target` option selects the output platform independently and defaults to the host.

| Compiler host | Build and checks |
|---|---|
| linux-x64, linux-arm64, macos-x64, macos-arm64, windows-x64 | Native Release builds and example execution |
| linux-riscv | Static RV64GC LP64D cross-build on Linux x64. QEMU runs the compiler and a program it generates. |
| windows-arm64 | MSVC ARM64 cross-build on Windows x64. CI checks the PE architecture, then downloads and runs the artifact on Windows ARM64. |

Extract the downloaded ZIP. Windows includes jbocc.exe directly. On Linux and macOS unpack the enclosed tar.gz to preserve executable permissions. The archives include license notices and the source revision. Python 3 runs the math and native driver tests.

## GitHub Releases

Push a version tag on a commit containing this workflow to publish a release. The workflow accepts three numeric components with an optional lowercase v prefix, such as `v1.2.3` or `1.2.3`. A suffix like `-rc.1` marks a prerelease. Build metadata such as `+build.4` is optional.

```sh
git tag -a v1.2.3 -m "jbocc v1.2.3"
git push origin v1.2.3
```

CI waits for all seven builds and Windows ARM64 verification, checks the five tarballs and two Windows ZIPs, and attaches them with SHA256SUMS and generated notes to the [release](https://github.com/SamSoupSauce/jbocc/releases). Pushes to main test packaging without publishing. Pull requests, manual runs and unrelated tags cannot publish. Only the publication job gets contents write permission. Use a new version for each release.

## License

[Mozilla Public License 2.0](LICENSE). The bundled [argparse](vendor/argparse/LICENSE) library uses the MIT license.
