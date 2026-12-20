# macOS Intel x86-64 (`macos-x64`)

Mach-O Intel x86-64 host check with Mach-O symbol math.

```sh
jbocc --emit examples/macos-x64/macos-x64.jbo
jbocc --target macos-x64 -S examples/macos-x64/macos-x64.jbo -o macos-x64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
