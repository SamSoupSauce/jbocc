# ELECFREAKS micro:bit Wukong Expansion Board

[wukong.jbo](wukong.jbo) drives the onboard servo (`S0..S7`) and DC motor (`M1..M2`) controller over I2C (`0x10`) on the **ELECFREAKS Wukong Expansion Board** with BBC micro:bit (nRF52833 ARM Cortex-M4).

## Build

Requires `arm-none-eabi-gcc` (`JBOCC_ARM_CC`) for ELF linking; assembly emission and `--emit` work with `jbocc` alone.

```sh
make emit
make asm
make
make clean
```

See the [hardware reference](../../docs/language.md#additional-embedded-targets).
