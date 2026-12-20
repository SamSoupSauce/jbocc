# FreeBSD ARM64 (`freebsd-arm64`)

FreeBSD ELF AArch64 hosted puts check.

```sh
jbocc --emit examples/freebsd-arm64/freebsd-arm64.jbo
jbocc --target freebsd-arm64 -S examples/freebsd-arm64/freebsd-arm64.jbo -o freebsd-arm64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
