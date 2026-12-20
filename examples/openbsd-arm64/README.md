# OpenBSD ARM64 (`openbsd-arm64`)

OpenBSD ELF AArch64 hosted puts check.

```sh
jbocc --emit examples/openbsd-arm64/openbsd-arm64.jbo
jbocc --target openbsd-arm64 -S examples/openbsd-arm64/openbsd-arm64.jbo -o openbsd-arm64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
