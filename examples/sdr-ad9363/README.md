# 7010 AD9363 SDR Development Board

[sdr-ad9363.jbo](sdr-ad9363.jbo) targets the **XC7Z010CLG400 + AD9363ABCZ** SDR board (Zynq-7010 dual ARM Cortex-A9 + FPGA fabric, 512 MB DDR3, 32 MB QSPI). It initializes PS7 UART0, XGPIOPS, and PS7 SPI0 to configure the AD9363 RF transceiver (`70..6000` MHz).

## Build

Requires `arm-none-eabi-gcc` (`JBOCC_ARM_CC`) for ELF linking; assembly emission works with `jbocc` alone.

```sh
make emit
make asm
make
make clean
```

See the [hardware reference](../../docs/language.md#additional-embedded-targets).
