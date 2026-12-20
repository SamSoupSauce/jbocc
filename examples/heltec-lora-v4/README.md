# Heltec ESP32 LoRa V4 (ESP32-S3 + SX1262 + OLED)

[heltec-lora-v4.jbo](heltec-lora-v4.jbo) targets the **Heltec WiFi LoRa 32 V4** (`--target heltec-lora-v4`, ESP32-S3 Xtensa LX7, 16 MB Flash, 2 MB PSRAM, SX1262 915 MHz LoRa radio, 0.96" SSD1306/SSD1315 I2C OLED, GPS & solar power connectors).

## Onboard pinout

| Function | GPIO |
|---|---:|
| LoRa SX1262 SCLK / MOSI / MISO | 9 / 10 / 11 |
| LoRa SX1262 CS (NSS) / RST / BUSY / DIO1 | 8 / 12 / 13 / 14 |
| RF switch / FEM enable (`CSD`) | 2 |
| OLED I2C SDA / SCL | 17 / 18 (override in `.jbo` if your board differs) |

## Build

Requires `xtensa-esp32s3-elf-gcc` (`JBOCC_XTENSA_CC`) and `esptool` v5 (`JBOCC_ESPTOOL`) for `.bin` images; assembly emission and `--emit` work with `jbocc` alone.

```sh
make emit
make asm
make              # builds heltec-lora-v4.bin with --flash-size 16MB
make flash PORT=/dev/ttyUSB0
make clean
```

See the [hardware reference](../../docs/language.md#additional-embedded-targets).
