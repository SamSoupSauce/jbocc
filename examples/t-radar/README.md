# LILYGO T-Radar V1.0 (Acconeer A121 PCR)

This example targets the **LILYGO T-Radar Pulsed Coherent Radar (PCR) Expansion Board** (Acconeer A121 60 GHz chip) wired over SPI to an ESP32 development board such as `esp32-devkitc-32`.

## Pinout (from T-Radar V1.0 PCB)

| T-Radar Pin | Function | Typical `esp32-devkitc-32` / `esp32` (VSPI) | Typical `esp32-s3` |
|---|---|---|---|
| `3V3` | 3.3V power input | `3V3` | `3V3` |
| `GND` | Ground | `GND` | `GND` |
| `CS` | SPI Chip Select (active low) | GPIO `5` | GPIO `10` |
| `CLK` | SPI Clock (SCK) | GPIO `18` | GPIO `12` |
| `MISO` | SPI Data Out (MISO) | GPIO `19` | GPIO `13` |
| `MOSI` | SPI Data In (MOSI) | GPIO `23` | GPIO `11` |
| `INTERRUPT` | Radar data-ready interrupt | GPIO `17` | GPIO `14` |
| `ENABLE` | Radar module enable (active high) | GPIO `16` | GPIO `15` |

## Usage

```sh
# Inspect emitted GPIO operations
jbocc --emit examples/t-radar/t-radar.jbo

# Emit assembly for ESP32-DevKitC-32
jbocc --target esp32-devkitc-32 -S examples/t-radar/t-radar.jbo -o t-radar.S

# Build firmware image
make
```

See the [examples index](../README.md) and the [language reference](../../docs/language.md).
