# Windows ARM64 (`windows-arm64`)

Win64 ARM64 PE/COFF host check.

```sh
jbocc --emit examples/windows-arm64/windows-arm64.jbo
jbocc --target windows-arm64 -S examples/windows-arm64/windows-arm64.jbo -o windows-arm64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
