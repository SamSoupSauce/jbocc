# NetBSD ARM64 (`netbsd-arm64`)

NetBSD ELF AArch64 hosted puts check.

```sh
jbocc --emit examples/netbsd-arm64/netbsd-arm64.jbo
jbocc --target netbsd-arm64 -S examples/netbsd-arm64/netbsd-arm64.jbo -o netbsd-arm64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
