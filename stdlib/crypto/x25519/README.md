# X25519

The package implements the RFC 7748 Montgomery ladder in JBO. It shares
field arithmetic with Ed25519. JBO's FFI memory helpers provide scratch
storage. Key generation reads 32 bytes from the [random package](../../random/README.md).

Assemble `setup.sources`, caller assignments, and `exchange.sources` in
that order. Paths in manifests are relative to the repository root.
Run with `jbocc --run --no-loop-limit`.

| Setting | Meaning |
| --- | --- |
| `xsecret`, `xsecretsize = 32` | Raw 32-byte private key. The ladder clamps the scalar internally. |
| `xpublic = 1` | Derive a public key with base point 9. |
| `xpublic = 0`, `xpeer`, `xpeersize = 32` | Derive a shared secret with a peer's 32-byte little-endian coordinate. |
| `xvalid`, `xused`, `xresult` | Success gives 32 bytes. A rejection clears the output and sets the length to zero. |

The peer decoder masks the top bit and accepts coordinates modulo the
field prime as specified by RFC 7748. Agreement rejects an all-zero
result. The raw shared secret is input to a protocol's key derivation
step. [RFC 7748](https://www.rfc-editor.org/rfc/rfc7748.html#section-6.1)

For generation, assemble `setup.sources`, a UNIX libc profile,
`packages/random/unix.jbo` and `generate.sources`. The generated
private bytes are available in `xsecret` and the public key in `xresult`
on success. This entry point clears the random package's output after
consumption.

The package is intended for functional verification until the
defensive side-channel review is complete. Scratch is cleared on
normal return. Callers own their input and output buffers. See the
[interop tests](../../../tests/crypto/public-key/README.md).
