# Ed25519

The package implements pure Ed25519 from RFC 8032 in JBO. JBO's
FFI memory helpers provide scratch storage. The operation reuses the
pure JBO SHA-512 implementation and shares field arithmetic with X25519.
[RFC 8032](https://www.rfc-editor.org/rfc/rfc8032.html#section-5.1)

Assemble `setup.sources`, caller assignments and `operate.sources` in
that order. Paths in manifests are relative to the repository root.
Run with `jbocc --run --no-loop-limit`.

| Mode | Input | Output on `edvalid` |
| --- | --- | --- |
| `edmode = 0` | 32-byte seed in `edseed`, `edseedsize = 32` | 32-byte public key in `edpublickey` |
| `edmode = 1` | Seed as above, `edmessage`, `edmessagesize` | Public key and 64-byte detached signature in `edsignature` |
| `edmode = 2` | 32-byte `edpublickey`, 64-byte `edsignature`, `edpublicsize = 32`, `edsignaturesize = 64`, message and its length | Verification result in `edvalid` |

The message is a byte array with a length of 0–4032. This bound reserves
space for the signature and public-key prefix inside the existing
4096-byte SHA-512 input. The signature is canonical compressed R
followed by the little-endian scalar S. Verification checks S < L,
requires a canonical non-identity public key in the prime subgroup,
and compares the canonical encoding of `[S]B − [k]A` against R.
Key derivation and signing clear public and signature outputs on failure.

For generation, assemble `setup.sources`, a UNIX libc profile,
`packages/random/unix.jbo` and `generate.sources`. The generated
seed and public key are in `edseed` and `edpublickey` on success.
Generation consumes and clears the random package's output.

Each evaluation owns its work buffers, including the SHA scratch
from the setup manifest. Scratch buffers are cleared on normal
return. Callers own their seed and message buffers, and the evaluator
makes internal copies of arithmetic values. The package is intended
for functional verification until the defensive side-channel review
is complete. See the [interop tests](../../../tests/crypto/public-key/README.md).
