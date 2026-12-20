# ESP32-S3-N16R8 OV3660 Camera + External Antenna

[cam-ov3660.jbo](cam-ov3660.jbo) targets the **ESP32-S3-N16R8** (16 MB Flash, 8 MB Octal PSRAM) camera board with an **OV3660** sensor (16-bit SCCB register addressing, 7-bit address `0x3c` / write `0x78`) and an external antenna RF switch.

## Build

```sh
make emit
make asm
make              # builds cam-ov3660.bin with --flash-size 16MB
make clean
```

Edit `ant_sw` and camera pin variables in [cam-ov3660.jbo](cam-ov3660.jbo) to match your board. See the [hardware reference](../../docs/language.md#esp32-gpio-delay-display-and-camera).
