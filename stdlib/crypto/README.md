# Crypto

Append sha/openssl.jbo once, then set the inputs and append sha/digest.jbo
for each digest. The JBO package calls OpenSSL 3 through libffi on LP64
Linux. SHA-0 is obsolete and omitted. SHA-1 is for legacy interoperability.

| variant | Algorithm | Output bytes |
|---|---|---|
| 1 | SHA-1 | 20 |
| 2–5 | SHA-224, SHA-256, SHA-384, SHA-512 | 28, 32, 48, 64 |
| 6–7 | SHA-512/224, SHA-512/256 | 28, 32 |
| 8–11 | SHA3-224, SHA3-256, SHA3-384, SHA3-512 | 28, 32, 48, 64 |
| 12–13 | SHAKE128, SHAKE256 | Caller selects xofbytes |

Supply input and output as separate native pointers, bytes as the input
byte count, and capacity as the actual allocated output size. Null input
is allowed for empty messages. SHAKE requires positive xofbytes. On valid,
written gives the number of digest bytes. On failure, written is zero
and the caller discards output. The caller frees both buffers.

## Pure JBO hashes

Assemble bytes/buffers.jbo, crypto/sha/words.jbo, the caller's input assignments, then
crypto/sha/pure-32.jbo. Set bitsize to 224 or 256 and fill source with
size bytes (0–4096). On valid, output holds used digest bytes in standard
order. This path uses no FFI and hashes one complete message per evaluation
of the assembled source. The OpenSSL-backed API above remains available
under its separate entry point.

For SHA-1 or MD5, substitute crypto/sha/sha1.jbo or crypto/md5/digest.jbo
as the operation. They ignore bitsize and share the 4096-byte limit.
Use these older hashes for compatibility with existing formats.

## Incremental SHA-224 and SHA-256

Use the same buffers, words and operation as the one-shot API. Append
pure-32.jbo each time after setting shaOperation and the corresponding
inputs.

| shaOperation | Inputs | Effect |
|---|---|---|
| 0 (default) | bitsize, size, source | Hash one complete message |
| 1 | bitsize | Initialize or reset the current context |
| 2 | size, source | Absorb 0–4096 bytes |
| 3 | | Finalize and close the context |

Each operation reports valid. Only finalization and the one-shot operation
publish digest bytes through output and used. The variant is fixed at
initialization. An invalid update leaves the context intact. A successful
finalization rejects further updates until initialization. The assembled
buffers own one context, which retains at most one pending 64-byte block.
The byte counter supports up to 9,007,199,254,740,991 bytes, subject to
the compiler's evaluation budget for the assembled program.

The incremental fixture in tests/crypto/digests/incremental-32.sources
hashes "abc" in two chunks. Assemble it with
`xargs -a tests/crypto/digests/incremental-32.sources cat` and run with
`jbocc --run --no-loop-limit`.

## Pure JBO HMAC-SHA-256

Assemble these files in order, with input assignments after HMAC buffers.
Populate key and message and set keysize and messagesize to their byte
counts. Keys accept up to 4096 bytes and messages up to 4032 bytes. On valid, output holds the 32-byte
tag. The HMAC operation overwrites the shared source buffer.

    bytes/buffers.jbo
    crypto/sha/words.jbo
    crypto/hmac/buffers.jbo
    # Caller input
    crypto/hmac/key.jbo
    crypto/sha/pure-32.jbo
    crypto/hmac/inner.jbo
    crypto/sha/pure-32.jbo
    crypto/hmac/outer.jbo
    crypto/sha/pure-32.jbo

### Interoperability check

From the repository root, assemble the RFC 4231 HMAC fixture and compare
its output to Python's standard library. Python is used for verification.

    cat packages/bytes/buffers.jbo packages/crypto/sha/words.jbo \
        packages/crypto/hmac/buffers.jbo tests/crypto/hmac.jbo \
        packages/crypto/hmac/key.jbo packages/crypto/sha/pure-32.jbo \
        packages/crypto/hmac/inner.jbo packages/crypto/sha/pure-32.jbo \
        packages/crypto/hmac/outer.jbo packages/crypto/sha/pure-32.jbo \
        tests/crypto/output.jbo > .build/hmac-vector.jbo
    .build/jbocc --run --no-loop-limit .build/hmac-vector.jbo > .build/hmac-vector.txt
    python3 -c 'import hmac, pathlib; lines = pathlib.Path(".build/hmac-vector.txt").read_text().splitlines(); assert lines[:2] == ["true", "32"] and bytes(map(int, lines[2:])) == hmac.digest(bytes([11]) * 20, b"Hi There", "sha256")'

The hash fixture tests/crypto/input.jbo supplies the bytes of "abc".
Append tests/crypto/output.jbo after the operation to inspect the digest.

Use compiler revision 2c96d9d or later with --no-loop-limit for the full
input limits above. The default evaluator call budget is still active
unless that option is set.

## Pure JBO authenticated encryption

| Directory | Format | Key bytes | Nonce bytes | Tag bytes |
|---|---|---:|---:|---:|
| aes | AES-GCM | 16, 24 or 32 | 12 | 16 |
| chacha | ChaCha20-Poly1305 | 32 | 12 | 16 |
| xchacha | XChaCha20-Poly1305 | 32 | 24 | 16 |

Assemble the files in the algorithm's setup.sources, then append caller
input assignments and the files in encrypt.sources or decrypt.sources.
Use jbocc --run --no-loop-limit. Set size and aadsize to the byte counts
in source and aad. For ChaCha and XChaCha each input accepts 0–4096 bytes. AES-GCM limits
the combined plaintext and associated data to 1024 bytes because the
current compiler limits the total number of statements it can evaluate.
Fill key and nonce
with exactly the sizes above. Set keysize for AES. XChaCha uses xnonce.
The decrypt operation also requires the received 16 bytes in tag. These
operations take raw bytes and do not define a container or encoding.

On successful encryption, output contains used ciphertext bytes and tag
contains the authentication tag. Decryption checks the tag before writing
plaintext. If valid is false, used is zero. The output buffer can retain
earlier results when reused, so always consult valid and used. Keep
nonce values unique per key. The package does not generate keys or
nonces and does not erase caller-owned buffers.

These pure JBO implementations have interoperability tests. They have
not been audited for side channels. AES uses a data-dependent lookup
table and Poly1305 uses data-dependent arithmetic. Use an audited native
implementation where side-channel resistance is required.

Run the committed interoperability, round-trip and modified-tag checks
from the repository root. Each check prints true.

    for alg in aes chacha xchacha; do
        dir=packages/crypto/$alg
        cat $(cat "$dir/setup.sources") "tests/crypto/aead/$alg-input.jbo" \
            $(cat "$dir/encrypt.sources") "tests/crypto/aead/$alg-check.jbo" \
            $(cat "$dir/decrypt.sources") tests/crypto/aead/roundtrip.jbo \
            $(cat "$dir/decrypt.sources") tests/crypto/aead/reject.jbo > ".build/aead-$alg.jbo"
        .build/jbocc --run --no-loop-limit ".build/aead-$alg.jbo"
    done

## Additional pure JBO digests

Each operation consumes source and size and returns valid, output and
used. Use --no-loop-limit with the updated compiler.

| Algorithms | Assembly after bytes/buffers.jbo | Caller setting |
|---|---|---|
| SHA-384, SHA-512, SHA-512/224 and SHA-512/256 | sha/words.jbo, sha/wide-words.jbo, input assignments, sha/pure-64.jbo | bitsize selects 384, 512, 224 or 256 |
| SHA3-224/256/384/512 and SHAKE128/256 | Ordered lists keccak/setup.sources, input assignments, keccak/digest.sources. Setup already includes bytes/buffers.jbo. | variant 1–6 in the order shown. For SHAKE, set xofbytes. |
| BLAKE2s and BLAKE2b | sha/words.jbo, sha/wide-words.jbo, blake2/buffers.jbo, input assignments, blake2/s.jbo or blake2/b.jbo | digestsize, optional keysize and blakekey, and zero-padded saltbytes and person arrays |

The SHA-512 family and BLAKE2 accept messages up to 4096 bytes. SHAKE
supports up to 4096 output bytes and the Keccak input cap is 4096 bytes.
BLAKE2 supports sequential mode. BLAKE2s supports 1–32 output bytes,
up to 32 key bytes and 8-byte salt/personalization fields. BLAKE2b
supports 1–64 output bytes, up to 64 key bytes and 16-byte fields.

## Key derivation

For each operation assemble setup.sources, input assignments, then
derive.sources from its directory. Output is derived[0..derivedused).

- hkdf implements HKDF-HMAC-SHA-256 with ikm and salt up to 1024
  bytes each, info up to 991 bytes and derivedsize up to 512 bytes.
  Set ikmsize, saltsize and infosize. Check hkdfvalid before using output.
- pbkdf2 implements single-block PBKDF2-HMAC-SHA-256 with password up
  to 1024 bytes, salt up to 1020 bytes, and derivedsize from 1 to 32.
  Set passwordsize, saltsize and iterations. Check kdfvalid.
  This implementation caps iterations at 128 for the current evaluator.
  It is suitable for compatibility fixtures only. Use an audited KDF
  with a current work factor for password-derived keys.
- [scrypt](scrypt/README.md) implements bounded RFC 7914 key derivation.
  Set the cost parameters explicitly and check `scryptvalid` before reading
  the derived key. See the package for evaluator requirements and vectors.

## Tokens and file storage

The [random package](../random/README.md) supplies OS entropy. The token
encoder consumes 32 random bytes and produces 64 lowercase hexadecimal
bytes in tokenhex. verify.jbo checks a fixed-width presented array with
presentedsize and returns tokenmatch. The comparison processes all 64
bytes. It makes no runtime constant-time guarantee.

For a persistent user token on Linux x86-64, assemble a UNIX libc profile,
token/setup.sources, path assignments, then token/init.sources. Set
tokenpath to the final file and tokentemplate to a same-directory path
ending in six X characters for mkstemp. Use a trusted, provisioned
directory. Load accepts a regular file owned by the effective user with
no group or other permissions. Creation uses a mode-0600 temporary file
and a no-replace hard link after flushing the file. A concurrent creator's
valid token can be loaded after the race. The parent directory is not
synced. Check tokenvalid before allowing authenticated operations.
These entry points are ready for a caller. The daemon does not yet call
them at startup.

## Versioned encrypted records

envelope/setup.sources composes XChaCha20-Poly1305 and a wire buffer.
Supply the raw 32-byte key. For sealing, set size, source and a fresh
24-byte xnonce and append envelope/seal.sources. The authenticated
header is ASCII JBOE, version byte 1, nonce and a two-byte big-endian
length. Ciphertext and a 16-byte tag follow. For opening, fill wire and
length and append envelope/open.sources. Consume plaintext only on valid.
The envelope accepts up to 4049 plaintext bytes. It is a single record
and does not define a streaming or passphrase container. Assemble
io/record-file.jbo with a UNIX profile for optional binary file I/O.

### KDF and envelope regression checks

The fixtures contain expected digest bytes produced by independent
implementations. Run the KDF checks from the repository root.

    for kind in hkdf pbkdf2; do
        dir=packages/crypto/$kind
        cat $(cat "$dir/setup.sources") "tests/crypto/kdf/$kind-input.jbo" \
            $(cat "$dir/derive.sources") "tests/crypto/kdf/$kind-check.jbo" > ".build/$kind-vector.jbo"
        .build/jbocc --run --no-loop-limit ".build/$kind-vector.jbo"
    done

The envelope fixture seals and opens one record and rejects a modified
header. It prints true if all checks pass.

    dir=packages/crypto/envelope
    cat $(cat "$dir/setup.sources") tests/crypto/envelope/input.jbo \
        $(cat "$dir/seal.sources") tests/crypto/envelope/sealed.jbo \
        $(cat "$dir/open.sources") tests/crypto/envelope/opened.jbo \
        $(cat "$dir/open.sources") tests/crypto/envelope/rejected.jbo > .build/envelope-test.jbo
    .build/jbocc --run --no-loop-limit .build/envelope-test.jbo

## Public-key operations

[X25519](x25519/README.md) implements public-key derivation and key
agreement. [Ed25519](ed25519/README.md) derives public keys and signs and
verifies detached signatures over byte messages. Both use the random
package for key generation and share JBO field arithmetic.

To assemble both packages in one evaluation, concatenate their setup
manifests with `awk '!seen[$0]++'` to include the shared field definitions
once. Append the caller input and the appropriate operation manifest
for each call.

## Streaming authenticated files

[JBOS streaming containers](stream/README.md) seal and open binary
files in bounded authenticated records. The file driver publishes the
destination after authenticating the final marker and checking EOF.
