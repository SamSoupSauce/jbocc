# 7010 AD9363 SDR Board (`zynq-7010`)

XC7Z010 + AD9363ABCZ RF init @ 2400 MHz + SPI reg write.

```sh
jbocc --emit examples/zynq-7010/zynq-7010.jbo
jbocc --target zynq-7010 -S examples/zynq-7010/zynq-7010.jbo -o zynq-7010.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
