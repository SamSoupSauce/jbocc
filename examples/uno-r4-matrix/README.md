# Arduino UNO R4 WiFi 12x8 LED Matrix

[uno-r4-matrix.jbo](uno-r4-matrix.jbo) drives the onboard 12×8 LED matrix on the **Arduino UNO R4 WiFi [ABX00087]** (Renesas RA4M1 ARM Cortex-M4F, 48 MHz).

## Build

Requires `arm-none-eabi-gcc` (`JBOCC_ARM_CC`) for ELF linking; assembly emission works with `jbocc` alone.

```sh
make emit
make asm
make
make clean
```

Other onboard UNO R4 WiFi hardware (ESP32-S3 Wi-Fi/BLE bridge, CAN, 12-bit DAC, OPAMP, Qwiic) is documented in the [hardware reference](../../docs/language.md#additional-embedded-targets).
