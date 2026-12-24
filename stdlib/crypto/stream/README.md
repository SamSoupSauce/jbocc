# Streaming authenticated containers

JBOS version 1 seals and opens binary files using JBO XChaCha20-Poly1305.
It reads and writes one frame at a time using bounded buffers. Assemble
a UNIX libc profile, `setup.sources`, caller inputs and `operate.sources`.
Run with `jbocc --run --no-loop-limit`.

| Setting | Meaning |
| --- | --- |
| `streammode` | 0 seals, 1 opens |
| `key`, `streamkeysize` | 32 key bytes and length 32. Use a key dedicated to JBOS. |
| `streampath` | Input path |
| `stagetarget`, `stagetemplate` | Destination and a trusted template ending in six Xs in that destination directory |
| `streamvalid`, `stageclean` | Publication status and temporary-name cleanup status |

## Wire format

The file is a concatenation of frames. Every frame starts with this
28-byte header, which is the exact AEAD associated data.

| Offset | Bytes | Field |
| --- | --- | --- |
| 0 | 4 | ASCII `JBOS` |
| 4 | 1 | Version `1` |
| 5 | 16 | Stream ID, obtained from OS entropy once per seal operation |
| 21 | 4 | Unsigned little-endian record index starting at zero |
| 25 | 1 | `0` for a data record, `1` for the final record |
| 26 | 2 | Unsigned big-endian ciphertext length |

The ciphertext follows the header, followed by the 16-byte tag.
A data frame carries 1–4,052 bytes. The final frame has zero ciphertext
bytes and carries its own tag. An empty stream consists of the final
frame at index zero. An index may be used once per stream, and the
last available index, 4,294,967,295, is reserved for a final frame.
The 24-byte XChaCha nonce is the stream ID, ASCII `JBOS`, then the
four index bytes as stored in the header. This makes frame nonces
distinct within a stream. Across independent seals under the same
key, nonce uniqueness depends on the fresh 128-bit stream IDs.
An entropy failure stops sealing before a destination is staged.

The opener requires an unchanged stream ID, contiguous record indices
and physical EOF immediately after an authenticated final frame.
The existing `JBOE` single-record reader and writer retain their own
magic and format.

## Output commit

The file driver writes only authenticated plaintext to the private
temporary file on open. On failure the driver unlinks the temporary
name and reports the outcome in `stageclean`.
The whole destination is committed only after the final frame, input
close, and successful output flush, sync and close. Check
`streamvalid` before using the destination. The
[staged file package](../../io/staged-file/README.md) documents
publication and cleanup, including existing destination behavior.

See the [regression tests](../../../tests/crypto/stream/README.md)
for Linux verification.
