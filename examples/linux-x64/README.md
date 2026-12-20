# Linux x86-64 (`linux-x64`)

Bare-metal static Linux x86-64 syscall check.

```sh
jbocc --emit examples/linux-x64/linux-x64.jbo
jbocc --target linux-x64 -S examples/linux-x64/linux-x64.jbo -o linux-x64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
