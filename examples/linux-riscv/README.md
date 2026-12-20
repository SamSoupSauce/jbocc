# Linux RISC-V 64 (RV64GC) (`linux-riscv`)

Static RV64GC LP64D syscall check.

```sh
jbocc --emit examples/linux-riscv/linux-riscv.jbo
jbocc --target linux-riscv -S examples/linux-riscv/linux-riscv.jbo -o linux-riscv.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
