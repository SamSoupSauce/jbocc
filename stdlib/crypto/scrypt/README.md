# scrypt

This package implements scrypt with the two single-iteration
PBKDF2-HMAC-SHA-256 passes and Salsa20/8 ROMix specified by RFC 7914. It
uses Commune's incremental SHA-256. The scrypt computations are JBO.
The compiler's built-in `ffi_alloc`, `ffi_free` and byte/word memory
access operations provide storage for buffers larger than a JBO array.
No external crypto library or subprocess is needed. [RFC 7914](https://www.rfc-editor.org/rfc/rfc7914.html)

## Calling the package

Assemble the files from `setup.sources` once. Populate the password and
salt arrays with bytes, then set `passwordsize`, `saltsize`,
`scryptN`, `scryptR`, `scryptP`, and `derivedsize`. Append the files
from `derive.sources` in order for each derivation. All sizes and
parameters are integers. The caller must encode strings and obtain salts
before calling. `p` is the RFC lane count. The implementation processes
lanes sequentially and reuses the ROMix table.

| Value | Accepted range |
| --- | --- |
| `passwordsize`, `saltsize` | 0–1024 bytes each |
| `derivedsize` | 1–1024 bytes, defaults to 32 |
| `scryptN` | Power of two, 2–262144, with `N < 2^(16*r)` |
| `scryptR`, `scryptP` | 1–32 each |
| Native scratch | `128*r*(N+p) <= 33554432` bytes |
| Work | `N*r*p <= 262144`, equivalent to at most 1048576 Salsa20/8 calls |

The individual and combined limits are checked before allocation. The
default cost parameters are zero and must be set explicitly. Limits are
resource ceilings. The small interoperability vectors are test settings.

Use the first `derivedused` bytes of `derived` only when
`scryptvalid` is true. Invalid input or an allocation failure leaves
`derivedused` at zero and clears the output. Each run replaces the
previous result. The implementation clears its allocated table, lane
buffers and SHA scratch arrays before returning from a completed
evaluation. Callers own the password, salt and result arrays. The JBO
runtime provides no guaranteed secure erase. Use calls serially within
one assembled program because the fragments share scratch state.

## Toolchain and verification

Run with `jbocc --run --no-loop-limit` using compiler revision
`e85ef41` or newer. This revision honors the flag for cumulative
arithmetic statements, so nontrivial scrypt runs work with the upstream
evaluator. Older revisions can fail with `too many statements` even
with the flag. Use the evaluator because the VM lacks the array support
this package uses.

Run these commands from the repository root. Each fixture prints
`true` on success. The RFC empty-input vector checks the full KDF, and
the ROMix fixture checks the RFC intermediate block. The binary and
chunked fixtures use expected bytes from Python's `hashlib.scrypt`.
They cover a password longer than SHA-256's HMAC block size, binary
inputs, multiple lanes, a final salt above 4096 bytes, and partial
output blocks.

```sh
mkdir -p .build
dir=packages/crypto/scrypt
fixtures=tests/crypto/scrypt
for vector in rfc-empty binary chunked; do
    cat $(cat "$dir/setup.sources") "$fixtures/$vector.jbo" \
        $(cat "$dir/derive.sources") "$fixtures/check.jbo" \
        > ".build/scrypt-$vector.jbo"
    test "$(.build/jbocc --run --no-loop-limit ".build/scrypt-$vector.jbo")" = true || exit 1
done
cat $(cat "$dir/setup.sources") "$fixtures/romix-initial.jbo" \
    "$dir/romix.jbo" "$fixtures/romix-expected.jbo" > .build/scrypt-romix.jbo
test "$(.build/jbocc --run --no-loop-limit .build/scrypt-romix.jbo)" = true
```

The Python cross-check inputs are listed here for reproducibility. The
native library in Python is used only as an independent test oracle.

```python
from hashlib import scrypt

print(scrypt(bytes((i * 19 + 251) % 256 for i in range(129)),
             salt=bytes((i * 7) % 256 for i in range(1024)),
             n=4, r=2, p=3, dklen=65).hex())
print(scrypt(b"A" * 64, salt=b"chunked", n=2, r=17, p=2, dklen=33).hex())
```

The higher-cost `rfc-parallel` and `rfc-memory` fixtures fit the package
limits and can be assembled with the same commands. Their expected
outputs match Python. Full JBO runs of these two fixtures are pending. The RFC's 1 GiB vector
exceeds the memory and work ceilings.

Measured elapsed time on an x86-64 Intel Core i5-8250U, using the local
Release build of compiler revision `e85ef41`, running each fixture
individually.

| Fixture | N | r | p | Time |
| --- | ---: | ---: | ---: | ---: |
| RFC ROMix | 16 | 1 | 1 | 0.45 s |
| RFC empty-input scrypt | 16 | 1 | 1 | 1.14 s |
| Python binary vector | 4 | 2 | 3 | 13.61 s |
| Python chunked vector | 2 | 17 | 2 | 19.86 s |

### Input rejection

```sh
for params in '0 1 1 32' '3 1 1 32' '16.5 1 1 32' '16 0 1 32' '16 33 1 32' \
    '16 1 0 32' '16 1 33 32' '16 1 1 0' '16 1 1 1025' '65536 1 1 32' \
    '32768 8 1 32' '16384 8 3 32' '524288 1 1 32' '16 1.5 1 32' \
    '16 1 1.5 32' '16 1 1 1.5' '16 1 1 32 1025 0' '16 1 1 32 0 -1'; do
    set -- $params
    {
        cat $(cat "$dir/setup.sources") "$fixtures/reject.jbo"
        printf 'scryptN = %s. scryptR = %s. scryptP = %s. derivedsize = %s. passwordsize = %s. saltsize = %s.\n' \
            "$1" "$2" "$3" "$4" "${5:-0}" "${6:-0}"
        cat $(cat "$dir/derive.sources") "$fixtures/rejected.jbo"
    } > .build/scrypt-reject.jbo
    test "$(.build/jbocc --run --no-loop-limit .build/scrypt-reject.jbo)" = true || exit 1
done
```
