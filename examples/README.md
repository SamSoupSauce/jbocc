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
| [if](if/README.md) | Compile-time conditionals with `ganai ... gi ... fanmo ganai` (`if`/`then`/`end if`) | All |
| [while](while/README.md) | Compile-time while loops with `cabna ... gasnu ... fanmo cabna` (`while`/`do`/`end while`) | All |
| [for](for/README.md) | Compile-time for loops with `ro ...; ...; ... gasnu ... fanmo ro` (`for`/`do`/`end for`) | All |
| [do-while](do-while/README.md) | Compile-time do-while loops with `gasnu ... cabna <cond> fanmo gasnu` (`do`/`while`/`end do`) | All |
| [array](array/README.md) | Homogeneous compile-time arrays with `cnino liste <name> [vasru n] <type>` | All |
| [list](list/README.md) | Heterogeneous dynamic lists with `cnino porsi <name>` | All |
| [map](map/README.md) | Heterogeneous maps (any-type keys & values) with `cnino mapti <name>` | All |
| [overloading](overloading/README.md) | Fixed bit-sized types (`i8..u64`, `f32/f64`) and `pamei` operator overloading | All |
| [struct](struct/README.md) | Named structs with dotted names (`stura .name ... fanmo stura`) and typed fields | All |
| [methods](methods/README.md) | Type methods (`pe <type>`) and calls (`gasnu .m(...) fi <obj>`) with `sevzi` and `vasru` inheritance | All |
| [package](package/README.md) | Package namespaces (`girzu`), global reset (`girzu .`), and imports (`pilno`) | All |
| [types](types/README.md) | v0.6.0 arena-backed `.lerfu` string struct, resizing methods, and first-class structs | All |
| [english](english/README.md) | Alternate input token language (`-il en` / `--input-language lang/en.json`) | All |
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

## Per-target examples

Every one of the **78 build targets** has a dedicated subfolder under `examples/<target>/` with a `<target>.jbo` program, `Makefile`, and `README.md`.

| Target | Example | Description |
|---|---|---|
| `linux-arm64` | [linux-arm64](linux-arm64/README.md) | Linux ARM64 — AArch64 ELF host ABI check with 64-bit register math |
| `macos-x64` | [macos-x64](macos-x64/README.md) | macOS Intel x86-64 — Mach-O Intel x86-64 host check with Mach-O symbol math |
| `macos-arm64` | [macos-arm64](macos-arm64/README.md) | macOS Apple Silicon ARM64 — Mach-O Apple Silicon ARM64 host check with page math |
| `windows-x64` | [windows-x64](windows-x64/README.md) | Windows x64 — Win64 PE/COFF shadow-space ABI check |
| `windows-arm64` | [windows-arm64](windows-arm64/README.md) | Windows ARM64 — Win64 ARM64 PE/COFF host check |
| `linux-x64` | [linux-x64](linux-x64/README.md) | Linux x86-64 — Bare-metal static Linux x86-64 syscall check |
| `linux-riscv` | [linux-riscv](linux-riscv/README.md) | Linux RISC-V 64 (RV64GC) — Static RV64GC LP64D syscall check |
| `freebsd-x64` | [freebsd-x64](freebsd-x64/README.md) | FreeBSD x86-64 — FreeBSD ELF x86-64 hosted puts check |
| `freebsd-arm64` | [freebsd-arm64](freebsd-arm64/README.md) | FreeBSD ARM64 — FreeBSD ELF AArch64 hosted puts check |
| `openbsd-x64` | [openbsd-x64](openbsd-x64/README.md) | OpenBSD x86-64 — OpenBSD ELF x86-64 hosted puts check |
| `openbsd-arm64` | [openbsd-arm64](openbsd-arm64/README.md) | OpenBSD ARM64 — OpenBSD ELF AArch64 hosted puts check |
| `netbsd-x64` | [netbsd-x64](netbsd-x64/README.md) | NetBSD x86-64 — NetBSD ELF x86-64 hosted puts check |
| `netbsd-arm64` | [netbsd-arm64](netbsd-arm64/README.md) | NetBSD ARM64 — NetBSD ELF AArch64 hosted puts check |
| `linux-ppc64le` | [linux-ppc64le](linux-ppc64le/README.md) | Linux PowerPC64 LE — PowerPC64 LE ELFv2 TOC-relative puts check |
| `linux-sparc64` | [linux-sparc64](linux-sparc64/README.md) | Linux SPARC64 — SPARC V9 64-bit hosted puts check |
| `cuda-ptx` | [cuda-ptx](cuda-ptx/README.md) | NVIDIA CUDA PTX — PTX 7.0 sm_50 kernel emitting global byte array via vprintf |
| `android-arm64` | [android-arm64](android-arm64/README.md) | Android ARM64 (arm64-v8a) — Android NDK arm64-v8a ELF host check |
| `android-armv7` | [android-armv7](android-armv7/README.md) | Android ARMv7 (armeabi-v7a) — Android NDK armeabi-v7a ELF host check |
| `android-x64` | [android-x64](android-x64/README.md) | Android x86_64 — Android NDK x86_64 emulator/device check |
| `android-x86` | [android-x86](android-x86/README.md) | Android x86 (i686) — Android NDK 32-bit x86 cdecl ELF check |
| `sensecap-m4-square` | [sensecap-m4-square](sensecap-m4-square/README.md) | SenseCAP M4 Square — LoRaWAN x86-64 edge gateway EU/US channel math |
| `sensecap-multi` | [sensecap-multi](sensecap-multi/README.md) | SenseCAP Multi — ARM64 PoE multi-server LoRaWAN gateway check |
| `linkstar-h68k-v2` | [linkstar-h68k-v2](linkstar-h68k-v2/README.md) | LinkStar-H68K V2 — RK3568 4-core A55, 2.5GbE, 4GB RAM, 32GB eMMC check |
| `recomputer-j4012` | [recomputer-j4012](recomputer-j4012/README.md) | reComputer J4012 Classic — Jetson Orin NX 16GB, 100 TOPS JetPack 5.x check |
| `recomputer-j4012-super` | [recomputer-j4012-super](recomputer-j4012-super/README.md) | reComputer J4012 Super — Jetson Orin NX 16GB, 157 TOPS MAXN 40W check |
| `rpi-armv6` | [rpi-armv6](rpi-armv6/README.md) | Raspberry Pi ARMv6 — Pi 1 / Zero / Zero W ARMv6 32-bit Linux check |
| `rpi-armv7` | [rpi-armv7](rpi-armv7/README.md) | Raspberry Pi ARMv7 — Pi 2 / 3 / 4 / Zero 2 W ARMv7 32-bit Linux check |
| `rpi-arm64` | [rpi-arm64](rpi-arm64/README.md) | Raspberry Pi ARM64 — Pi 3 / 4 / 5 / CM4 / CM5 AArch64 + CAN-Bus(FD) HAT check |
| `esp8266` | [esp8266](esp8266/README.md) | Freenove ESP8266 — ESP8266 onboard LED (GPIO 2) blink @ 160 MHz |
| `esp8266-nodemcu` | [esp8266-nodemcu](esp8266-nodemcu/README.md) | Hosyond ESP8266 NodeMCU ESP-12E — NodeMCU CP2102 ESP-12E D4 (GPIO 2) heartbeat |
| `esp8266-d1-mini` | [esp8266-d1-mini](esp8266-d1-mini/README.md) | D1 Mini ESP8266 Type-C — D1 Mini Type-C D4/D2 dual-pin toggle |
| `esp32` | [esp32](esp32/README.md) | ESP32-WROOM-32 — ESP32-WROOM-32 GPIO 2 onboard LED blink |
| `esp32-devkitc-32` | [esp32-devkitc-32](esp32-devkitc-32/README.md) | ESP32-DevKitC-32 — DevKitC-32 30-pin terminal shield GPIO 16/17 alternating |
| `esp32-d1-mini` | [esp32-d1-mini](esp32-d1-mini/README.md) | Type-C D1 Mini ESP32 — D1 Mini ESP32 GPIO 2 fast pulse |
| `esp32-st7789-19` | [esp32-st7789-19](esp32-st7789-19/README.md) | ESP32 16MB + 1.9" ST7789 — ESP32 1.9-inch ST7789 170x320 backlight pulse on GPIO 32 |
| `esp32-2432s028r` | [esp32-2432s028r](esp32-2432s028r/README.md) | ESP32-2432S028R (CYD) — Cheap Yellow Display 2.8" ILI9341 backlight GPIO 21 + RGB red GPIO 4 |
| `esp32-c3` | [esp32-c3](esp32-c3/README.md) | ESP32-C3 — ESP32-C3 RV32IMC GPIO 3 blink |
| `xteink-x3` | [xteink-x3](xteink-x3/README.md) | XTEINK X3 eBook Reader — XTEINK X3 ESP32-C3 SPI e-paper clear demo |
| `esp32-c5` | [esp32-c5](esp32-c5/README.md) | ESP32-C5 — ESP32-C5 dual-band 2.4/5 GHz Wi-Fi 6 GPIO 6 blink |
| `esp32-c6` | [esp32-c6](esp32-c6/README.md) | ESP32-C6 — ESP32-C6 ST7789 240x240 display demo |
| `m5stack-nanoc6` | [m5stack-nanoc6](m5stack-nanoc6/README.md) | M5Stack NanoC6 — NanoC6 blue LED (GPIO 7) + IR TX (GPIO 3) demo |
| `esp32-c6-watch` | [esp32-c6-watch](esp32-c6-watch/README.md) | ESP32-C6 2.06" AMOLED Watch — C6 410x502 AMOLED watch ST7789/display test rect |
| `esp32-p4` | [esp32-p4](esp32-p4/README.md) | ESP32-P4-WIFI6-DEV-KIT — ESP32-P4 400 MHz RV32IMACF high-pin GPIO 40 blink |
| `esp32-p4-nano` | [esp32-p4-nano](esp32-p4-nano/README.md) | ESP32-P4-NANO — ESP32-P4-NANO 32MB PSRAM GPIO 26 status pulse |
| `klayers-p4-eth` | [klayers-p4-eth](klayers-p4-eth/README.md) | KLAYERS ESP32-P4 Ethernet — KLAYERS P4 100 Mbps RJ45 status GPIO 32 blink |
| `esp32-s3` | [esp32-s3](esp32-s3/README.md) | ESP32-S3 — ESP32-S3 OV2640 camera capture (LCD_CAM + GDMA) |
| `esp32-s3-n8r8` | [esp32-s3-n8r8](esp32-s3-n8r8/README.md) | ESP32-S3-N8R8 — S3 DevKitC-1 N8R8 onboard RGB/LED GPIO 48 pulse |
| `esp32-s3-n16r8` | [esp32-s3-n16r8](esp32-s3-n16r8/README.md) | ESP32-S3-N16R8 — S3-N16R8 external antenna switch + OV3660 16-bit SCCB capture |
| `heltec-lora-v4` | [heltec-lora-v4](heltec-lora-v4/README.md) | Heltec ESP32 LoRa V4 (ESP32-S3 + SX1262 915 MHz + 0.96" OLED). |
| `thinknode-m2` | [thinknode-m2](thinknode-m2/README.md) | ThinkNode M2 LoRa — ThinkNode M2 SX1262 915 MHz LoRa init + I2C OLED |
| `waveshare-s3-watch` | [waveshare-s3-watch](waveshare-s3-watch/README.md) | Waveshare S3 2.06" Watch — S3R8 32MB Flash watch GPIO 21 haptic/LED pulse |
| `waveshare-s3-epaper` | [waveshare-s3-epaper](waveshare-s3-epaper/README.md) | Waveshare S3 1.69" E6 e-Paper — S3 Spectra 6 full-color e-paper init(3) & clear |
| `klayers-s3-349` | [klayers-s3-349](klayers-s3-349/README.md) | KLAYERS S3 3.49" IPS — S3 172x640 IPS touchscreen display init(4) & clear |
| `nano-esp32` | [nano-esp32](nano-esp32/README.md) | Arduino Nano ESP32 — Nano ESP32 [ABX00083] onboard LED GPIO 48 blink |
| `esp32-s3-eth-poe` | [esp32-s3-eth-poe](esp32-s3-eth-poe/README.md) | ESP32-S3 Ethernet PoE — S3 PoE camera + RJ45 capture demo |
| `esp32-s3-cam-ov3660` | [esp32-s3-cam-ov3660](esp32-s3-cam-ov3660/README.md) | Waveshare ESP32-S3-CAM-OV3660 — S3-CAM OV3660 16-bit SCCB capture demo |
| `m5sticks3` | [m5sticks3](m5sticks3/README.md) | M5Stack M5StickS3 — M5StickS3 mini IoT status LED GPIO 10 pulse |
| `rp2040` | [rp2040](rp2040/README.md) | RP2040 / Raspberry Pi Pico — Pico onboard LED (GPIO 25) blink |
| `rp2350-geek` | [rp2350-geek](rp2350-geek/README.md) | Waveshare RP2350 GEEK — RP2350 GEEK 1.14" LCD backlight GPIO 25 pulse |
| `rp2350b-plus-w` | [rp2350b-plus-w](rp2350b-plus-w/README.md) | Waveshare RP2350B-Plus-W — RP2350B-Plus-W Wi-Fi/BT GPIO 25 blink |
| `rp2350-matrix` | [rp2350-matrix](rp2350-matrix/README.md) | RP2350 Matrix — RP2350 8x8 RGB Matrix Dout pin (GPIO 25) pulse |
| `xiao-mg24` | [xiao-mg24](xiao-mg24/README.md) | Seeed XIAO MG24 — EFR32MG24 Cortex-M33 LED pin 0 blink |
| `xiao-samd21` | [xiao-samd21](xiao-samd21/README.md) | Seeed XIAO SAMD21 — ATSAMD21G18A Cortex-M0+ pin 10 blink |
| `uno-r3` | [uno-r3](uno-r3/README.md) | Arduino UNO R3 — ATmega328P onboard D13 LED blink |
| `uno-r4-wifi` | [uno-r4-wifi](uno-r4-wifi/README.md) | Arduino UNO R4 WiFi — RA4M1 12x8 LED matrix corner frame |
| `uno-q-mpu` | [uno-q-mpu](uno-q-mpu/README.md) | Arduino UNO Q MPU — Qualcomm QRB2210 Debian ARM64 MPU + Modulino Qwiic note |
| `uno-q-mcu` | [uno-q-mcu](uno-q-mcu/README.md) | Arduino UNO Q MCU — STM32U585 PA5 status LED blink |
| `microbit-wukong` | [microbit-wukong](microbit-wukong/README.md) | micro:bit Wukong — Wukong servo S0 sweep + motor M1 drive |
| `rak4631` | [rak4631](rak4631/README.md) | RAKwireless RAK4631 — nRF52840 + SX1262 915 MHz LoRa init & TX |
| `nrf54l15-dk` | [nrf54l15-dk](nrf54l15-dk/README.md) | Nordic nRF54L15-DK — nRF54L15 Cortex-M33 @ 128 MHz P1.10 LED blink |
| `an54lq-db-15` | [an54lq-db-15](an54lq-db-15/README.md) | Raytac AN54LQ-DB-15 — nRF54L15 chip-antenna demo board P1.09 blink |
| `an54lq-uat` | [an54lq-uat](an54lq-uat/README.md) | Raytac AN54LQ-UAT — nRF54L15 BLE 6.0 u.FL AT module P1.07 pulse |
| `teensy2pp` | [teensy2pp](teensy2pp/README.md) | Teensy 2.0++ — AT90USB1286 onboard D6 LED blink |
| `teensy41` | [teensy41](teensy41/README.md) | Teensy 4.1 — i.MX RT1062 @ 600 MHz pin 13 onboard LED blink |
| `artemis-atp` | [artemis-atp](artemis-atp/README.md) | SparkFun Artemis ATP — Apollo3 Cortex-M4F pin 47 LED pulse |
| `adf4351-rf` | [adf4351-rf](adf4351-rf/README.md) | ADF4351 RF Signal Generator — STM32 + ADF4351 3-wire SPI LE/CLK/DAT pulse |
| `nucleo-l010rb` | [nucleo-l010rb](nucleo-l010rb/README.md) | ST NUCLEO-L010RB — STM32L010RB Nucleo-64 LD2 (PA5) blink |
| `zynq-7010` | [zynq-7010](zynq-7010/README.md) | 7010 AD9363 SDR Board — XC7Z010 + AD9363ABCZ RF init @ 2400 MHz + SPI reg write |
