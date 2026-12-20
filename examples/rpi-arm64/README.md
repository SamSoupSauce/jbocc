# Raspberry Pi ARM64 (`rpi-arm64`)

Pi 3 / 4 / 5 / CM4 / CM5 AArch64 + CAN-Bus(FD) HAT check.

```sh
jbocc --emit examples/rpi-arm64/rpi-arm64.jbo
jbocc --target rpi-arm64 -S examples/rpi-arm64/rpi-arm64.jbo -o rpi-arm64.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
