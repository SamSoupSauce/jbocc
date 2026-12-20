# Linux ARM64 (`linux-arm64`)

AArch64 ELF host ABI check with 64-bit register math.

```sh
jbocc --emit examples/linux-arm64/linux-arm64.jbo
jbocc --target linux-arm64 -S examples/linux-arm64/linux-arm64.jbo -o linux-arm64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
