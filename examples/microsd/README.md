# Adafruit MicroSD Card Breakout Board+ [ADA254]

This example targets the **Adafruit MicroSD Card Breakout Board+ [ADA254]** (5V-ready SPI microSD breakout with onboard 74HC4050 level shifter and 3.3V regulator).

## Pinout

| ADA254 Pin | Function | Typical `esp32-d1-mini` / `esp32` (VSPI) | Typical `esp32-s3` | Typical `rp2040` | Typical `uno-r3` |
|---|---|---|---|---|---|
| `5V` | 5V power input (onboard 3.3V regulator) | `5V` (or use `3V` for 3.3V logic) | `5V` / `3V` | `VBUS` / `3V3` | `5V` |
| `3V` | 3.3V regulator output / input | `3V3` | `3V3` | `3V3` | — |
| `GND` | Ground | `GND` | `GND` | `GND` | `GND` |
| `CLK` | SPI Clock (SCK) | GPIO `18` | GPIO `12` | GPIO `2` | `D13` (`13`) |
| `DO` | SPI Data Out (MISO) | GPIO `19` | GPIO `13` | GPIO `4` | `D12` (`12`) |
| `DI` | SPI Data In (MOSI) | GPIO `23` | GPIO `11` | GPIO `3` | `D11` (`11`) |
| `CS` | SPI Chip Select (active low) | GPIO `5` | GPIO `10` | GPIO `5` | `D10` (`10`) |
| `CD` | Card Detect (optional) | Any free GPIO | Any free GPIO | Any free GPIO | Any free GPIO |

## Usage

```sh
# Inspect emitted GPIO operations
jbocc --emit examples/microsd/microsd.jbo

# Emit assembly for Type-C D1 Mini NodeMCU ESP32
jbocc --target esp32-d1-mini -S examples/microsd/microsd.jbo -o microsd.S

# Build firmware image
make
```

See the [examples index](../README.md) and the [language reference](../../docs/language.md).
