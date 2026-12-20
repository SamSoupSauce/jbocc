# Linux PowerPC64 LE (`linux-ppc64le`)

PowerPC64 LE ELFv2 TOC-relative puts check.

```sh
jbocc --emit examples/linux-ppc64le/linux-ppc64le.jbo
jbocc --target linux-ppc64le -S examples/linux-ppc64le/linux-ppc64le.jbo -o linux-ppc64le.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
