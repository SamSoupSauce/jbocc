# jbocc Examples

Each subfolder contains an example `.jbo` program, a `Makefile`, and its supporting documentation. [run.mjs](run.mjs) is the shared Node.js WebAssembly host runner.

| Example | Description | Targets |
|---|---|---|
| [example](example/README.md) | Basic assertions, `xu` yes/no questions and `ma` lookup queries | All |
| [natural](natural/README.md) | Natural fragment: `.i` separators, `se`, tanru, `be ... be'o` and `na` negation | All |
| [print](print/README.md) | Quoted printing (`--english` translation) and ESP32-C3 / C6 / S3 UART0 firmware | All |
| [logic](logic/README.md) | Custom prefix Boolean `test` expressions (`na`, `je`, `ja`) | All |
| [scope](scope/README.md) | Lexical fact scopes with `tu'e` and `tu'u` (native, cross and WebAssembly) | All |
| [math](math/README.md) | Compile-time arithmetic, operators, short-circuit logic and scoped bindings | All |
| [functions](functions/README.md) | Multi-word dotted `fancu ... gasnu ... fanmo fancu` definitions | All |
| [blink](blink/README.md) | Bare-metal ESP32 / C3 / C5 / C6 / S3 / RP2040 / XIAO MG24 / UNO R3 & R4 / Zynq-7010 LED blink loop | All MCU targets |
| [cam](cam/README.md) | Bare-metal ESP32-S3 OV2640 camera capture (configurable pins, LCD_CAM + GDMA + PGM UART0) | `esp32-s3*` |
| [cam-ov3660](cam-ov3660/README.md) | ESP32-S3-N16R8 OV3660 camera (16-bit SCCB) + external antenna switch | `esp32-s3-n16r8` |
| [display](display/README.md) | Standard ESP32-C6 / C5 / C3 SPI/I2C displays (SSD1306, ST7789, ILI9341) | `esp32-c6`, `esp32-c5`, `esp32-c3` |
| [uno-r4-matrix](uno-r4-matrix/README.md) | Arduino UNO R4 WiFi (RA4M1) 12×8 LED matrix demo | `uno-r4-wifi` |
| [sdr-ad9363](sdr-ad9363/README.md) | 7010 AD9363 SDR board (XC7Z010CLG400 + AD9363ABCZ) RF init & SPI config | `zynq-7010` |
| [heltec-lora-v4](heltec-lora-v4/README.md) | Heltec ESP32 LoRa V4 (ESP32-S3 + SX1262 915 MHz + OLED + antenna) | `heltec-lora-v4` |
| [wukong](wukong/README.md) | ELECFREAKS micro:bit Wukong Expansion Board (8× servos, 2× DC motors) | `microbit-wukong` |
| [microsd](microsd/README.md) | Adafruit MicroSD Card Breakout Board+ [ADA254] SPI wiring & CS/bus check | `esp32-d1-mini`, `esp32*`, `rp2040`, `uno-r3` |
| [t-radar](t-radar/README.md) | LILYGO T-Radar V1.0 (Acconeer A121 PCR) SPI enable & CS check | `esp32-devkitc-32`, `esp32*` |
| [epm240](epm240/README.md) | Altera / Intel MAX II EPM240T100C5 CPLD Verilog starter (50 MHz blink & logic) | CPLD (Quartus) |

Inside any example subfolder, run `make` (or `make run`, `make asm`, `make run-wasm`, `make clean`; override the compiler with `JBOCC=...`). See the [language reference](../docs/language.md) for grammar and semantics.
