# ESP32-C6 / C5 / C3 Display Example

[display.jbo](display.jbo) drives standard **ST7789** (`240x240` SPI), **ILI9341** (`240x320` SPI), or **SSD1306** (`128x64` I2C OLED) displays using configurable GPIO pins.

## Supported display types

| Type ID | Controller | Interface | Resolution |
|---:|---|---|---|
| `0` | SSD1306 | I2C (`.display .i2c(sda, scl).`) | 128 × 64 (1-bit) |
| `1` | ST7789 | SPI (`.display .spi(sclk, mosi, cs, dc, rst).`) | 240 × 240 (RGB565) |
| `2` | ILI9341 | SPI (`.display .spi(sclk, mosi, cs, dc, rst).`) | 240 × 320 (RGB565) |

## Build

```sh
make emit
make TARGET=esp32-c6 asm
make TARGET=esp32-c6
make TARGET=esp32-c5 asm
make clean
```

See the [ESP32 hardware reference](../../docs/language.md#esp32-gpio-delay-display-and-camera).
