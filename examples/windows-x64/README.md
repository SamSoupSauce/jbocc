# Windows x64 (`windows-x64`)

Win64 PE/COFF shadow-space ABI check.

```sh
jbocc --emit examples/windows-x64/windows-x64.jbo
jbocc --target windows-x64 -S examples/windows-x64/windows-x64.jbo -o windows-x64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
