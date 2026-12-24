# jbo — The Lojban Compiler

[![CI](https://github.com/jbo-org/compiler/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/jbo-org/compiler/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/jbo-org/compiler?label=latest%20release)](https://github.com/jbo-org/compiler/releases/latest)
[![License MPL 2.0](https://img.shields.io/badge/license-MPL--2.0-blue)](LICENSE)

jbo compiles a small subset of Lojban to native assembly, WebAssembly, or bare-metal firmware across 78 targets—including Linux/macOS/Windows/FreeBSD/OpenBSD/NetBSD/Android hosts, PowerPC64 LE, SPARC64, CUDA PTX, all Raspberry Pi boards, Espressif ESP8266 / ESP32 / C3 / C5 / C6 / P4 / S3 (including N8R8, N16R8, antenna switching, displays, OV2640/OV3660 cameras), RP2040/RP2350, XIAO SAMD21/MG24, Arduino UNO R3/R4/Q, Nordic nRF52/nRF54L15, Teensy 2.0++/4.1, STM32 Nucleo, Artemis ATP, ADF4351 RF, Zynq-7010 + AD9363 SDR, SenseCAP, LinkStar, and reComputer Orin NX.

```sh
jbo --eval "mi citka ti .i mi citka ma" -o meal
./meal
jbo --run --eval "mi citka ti .i mi citka ma"
# ma = ti
```

**Version note.** Math and function definitions are available on `main` after [v0.2.0](https://github.com/jbo-org/compiler/releases/tag/v0.2.0). [Build from source](#build-from-source) or download a [recent CI artifact](https://github.com/jbo-org/compiler/actions/workflows/ci.yml) to try them.

## Math and functions

```text
fancu .area .of .rectangle(width, height) namcu gasnu
    xruti width * height.
fanmo fancu.

.area .of .rectangle(6, 7).
```

The call prints `42`. The dotted words form one name. Functions require a return type (`namcu`, `jetnu`, `lerfu`, or `noda`) before `gasnu`, and return values explicitly with `xruti <expr>`. The two words `fanmo fancu` close the function. With period separators the same program fits on one line or wraps across many.

```sh
jbo --run --eval "fancu .area .of .rectangle(w,h) namcu gasnu xruti w*h. fanmo fancu. .area .of .rectangle(6,7)."
```

```sh
jbo --run examples/functions/functions.jbo
jbo --run --eval '2 ** 3 + 4 * 5'
jbo examples/math/math.jbo -o math-demo
./math-demo
```

See [examples/functions](examples/functions/README.md), [examples/math](examples/math/README.md), the [examples index](examples/README.md) and the [operator reference](docs/language.md#math-and-functions). These extensions are folded at compile time.

## Install a release

Choose the host that will **run jbocc**. Every build can generate assembly for all seven hosts and [ESP32-C3 / C6 / S3](#esp32-c3-esp32-c6-and-esp32-s3-firmware). Download the archive and [SHA256SUMS](https://github.com/jbo-org/compiler/releases/latest/download/SHA256SUMS) from the same release.

| Host | Target name | Latest download |
|---|---|---|
| Linux x86-64 | `linux-x64` | [jbocc-linux-x64.tar.gz](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-linux-x64.tar.gz) |
| Linux ARM64 | `linux-arm64` | [jbocc-linux-arm64.tar.gz](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-linux-arm64.tar.gz) |
| Linux RISC-V 64, RV64GC LP64D | `linux-riscv` | [jbocc-linux-riscv.tar.gz](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-linux-riscv.tar.gz) |
| macOS Intel | `macos-x64` | [jbocc-macos-x64.tar.gz](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-macos-x64.tar.gz) |
| macOS Apple Silicon | `macos-arm64` | [jbocc-macos-arm64.tar.gz](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-macos-arm64.tar.gz) |
| Windows x64 | `windows-x64` | [jbocc-windows-x64.zip](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-windows-x64.zip) |
| Windows ARM64 | `windows-arm64` | [jbocc-windows-arm64.zip](https://github.com/jbo-org/compiler/releases/latest/download/jbocc-windows-arm64.zip) |

### Linux and macOS

In the download directory, set `host` to the target name from the table. This installs for your user and updates the current shell. Add the export line to your shell profile for future sessions.

```sh
host=linux-x64
archive="jbocc-$host.tar.gz"
(
  set -eu
  grep -F "  $archive" SHA256SUMS > "$archive.sha256"
  if [ "$(uname -s)" = Darwin ]; then
    shasum -a 256 -c "$archive.sha256"
  else
    sha256sum -c "$archive.sha256"
  fi
  mkdir -p "$HOME/.local/bin" "$HOME/.local/share/jbocc"
  tar -xzf "$archive" -C "$HOME/.local/share/jbocc"
  install -m 755 "$HOME/.local/share/jbocc/jbocc" "$HOME/.local/bin/jbocc"
)
export PATH="$HOME/.local/bin:$PATH"
jbo --help
```

### Windows PowerShell

Run in the download directory. Select `windows-arm64` for ARM devices or `windows-x64` for Intel and AMD machines.

```powershell
$platform = 'windows-x64'
$archive = "jbocc-$platform.zip"
$hash = (Get-FileHash $archive -Algorithm SHA256).Hash
if ((Get-Content SHA256SUMS) -notcontains "$hash  $archive") { throw 'Checksum mismatch' }
$bin = Join-Path $env:LOCALAPPDATA 'Programs\jbocc'
Expand-Archive -LiteralPath $archive -DestinationPath $bin -Force
$userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
if (($userPath -split ';') -notcontains $bin) {
    [Environment]::SetEnvironmentVariable('Path', "$bin;$userPath", 'User')
}
$env:Path = "$bin;$env:Path"
jbo --help
```

## Command line

```text
jbo [options] (FILE | - | --eval STR)
```

Supply exactly one input. With no input jbo writes `Error: no input files` to stderr and exits with status 2. Use `-` explicitly to read stdin.

| Option | Behavior |
|---|---|
| `--eval "STR"` | Compile a quoted source string. Accepts multiple lines. |
| `-t NAME`, `--target NAME` | Select a target (see `--list-targets`). Defaults to the compiler host. |
| `--list-targets` | List all 42 assembly targets. |
| `-S`, `--asm` | Write assembly and stop before assembling. |
| `-c`, `--compile` | Write a relocatable object without linking. |
| `-o FILE`, `--output FILE` | Set the executable, object or assembly filename. Use `-S -o -` for stdout. |
| `--wasm FILE` | Write a WebAssembly module to FILE. |
| `--run` | Evaluate the program and print its results. |
| `--emit` | List instructions for natural sentences. |
| `-e`, `--english` | Translate supported quoted print statements into English. |
| `-h`, `--help` | Show usage. |

The default is to build an executable. Choose at most one of `-c`, `-S`, `--run`, `--emit` and `--wasm`. The options `--target` and `-o` apply to native compilation only. See the [language reference](docs/language.md) for the grammar, vocabulary, scope rules and limitations.

```sh
jbo --run -e --eval "mi cusku lu mi citka ti li'u"
# I eat this.
printf 'mi citka ti\nxu mi citka ti\n' | jbo --run -
# yes
jbo --emit --eval "mi citka ti"
# ASSERT citka(mi, ti)
```

### Native compiler driver

Run these examples from the repository root. Each command selects a different stopping point.

```sh
jbo -S examples/scope/scope.jbo        # scope.S
jbo -c examples/scope/scope.jbo        # scope.o
jbo scope.o -o scope                   # link the saved object
./scope
jbo examples/scope/scope.jbo -o demo   # compile and link in one command
jbo -S -o - examples/scope/scope.jbo   # inspect assembly on stdout
jbo -c -o meal.o --eval "mi citka ti"
```

The default executable is `a.out` on Linux and macOS, or `a.exe` for Windows. With `-S` or `-c`, the compiler replaces the input extension with `.S` or `.o` in the current directory. Stdin and inline sources default to `a.S` or `a.o`. On Windows, use `jbo examples/scope/scope.jbo -o demo.exe` and run `.\demo.exe`.

**Toolchain requirements.** Assembly emission, WebAssembly and evaluation work with jbo alone. Object generation and linking pass assembly to the system toolchain without generating C. Install GCC or Clang on Linux, Xcode Command Line Tools on macOS, or Clang with the Visual Studio C++ tools and Windows SDK on Windows. The driver uses `cc` on Linux and `clang` on Windows and macOS. Set `JBOCC_CC` to override the native tool executable. Use a single executable path without extra flags.

Cross-compiling uses Clang (`JBOCC_CLANG` overrides its path). Cross-linking requires a target linker and any platform SDKs or runtime libraries. Linux x64 and RV64GC use a standalone `_start` and direct Linux syscalls, with LLD for cross-linking. Other desktop targets export `main` and use the platform C runtime. The driver currently links one complete program object (`.o` or `.obj`) at a time.

```sh
jbo -S --target macos-arm64 examples/scope/scope.jbo -o apple.S
jbo -c --target windows-x64 examples/scope/scope.jbo -o win.o
jbo --target linux-riscv examples/scope/scope.jbo -o scope-rv
qemu-riscv64 ./scope-rv
```

### ESP32-C3, ESP32-C6, and ESP32-S3 firmware

`esp32-c3` (RV32IMC, ILP32), `esp32-c6` (RV32IMAC, ILP32), and `esp32-s3` (Xtensa LX7) are bare-metal output targets. `esp32-c3` and `esp32-c6` use Clang's RISC-V target (`JBOCC_CLANG`) and LLD; `esp32-s3` uses Espressif's `xtensa-esp32s3-elf-gcc` (`JBOCC_XTENSA_CC`). Final conversion to a flash image uses Espressif's `esptool` v5 (`JBOCC_ESPTOOL`).

```sh
# ESP32-C3
jbo --target esp32-c3 -S examples/print/print.jbo -o print.S
jbo --target esp32-c3 -c examples/print/print.jbo -o print.o
jbo --target esp32-c3 examples/print/print.jbo -o print.elf
jbo --target esp32-c3 examples/print/print.jbo -o print.bin
esptool --chip esp32c3 image-info print.bin

# ESP32-C6
jbo --target esp32-c6 examples/print/print.jbo -o print-c6.bin
esptool --chip esp32c6 image-info print-c6.bin

# ESP32-S3
jbo --target esp32-s3 examples/print/print.jbo -o print-s3.bin
esptool --chip esp32s3 image-info print-s3.bin
```

The default image is `a.bin`. Naming the output with a `.elf` suffix stops after linking. SRAM load addresses are `0x40380000`/`0x3fc90000` (ESP32-C3), `0x40800000`/`0x40810000` (ESP32-C6), and `0x40378000`/`0x3fc98000` (ESP32-S3). Startup disables the boot watchdogs, writes precomputed lines to the ROM-configured UART0 FIFO with CRLF, then waits for interrupts. UART text output is limited to 64 KiB. There is no USB CDC driver, ESP-IDF startup, partition table or OTA support.

**Flashing replaces the existing bootloader at offset 0x0.** Back up the board first. Use a compatible 4 MB+ ESP32-C3, ESP32-C6, or ESP32-S3 development board with 40 MHz DIO flash and standard ROM UART0 settings. This unsigned image is for boards without secure boot or flash encryption. Never flash the ELF or object file. Substitute your serial port below.

```sh
esptool --chip esp32c3 --port /dev/ttyUSB0 write-flash 0x0 print.bin
esptool --chip esp32c6 --port /dev/ttyUSB0 write-flash 0x0 print-c6.bin
esptool --chip esp32s3 --port /dev/ttyUSB0 write-flash 0x0 print-s3.bin
```

Open UART0 at 115200 baud, 8N1, and reset the board. The expected line after the ROM log is `mi citka ti`. The ESP32-C3 firmware has been boot-tested in Espressif QEMU; physical hardware remains unverified. Set `JBOCC_C3_QEMU`, `JBOCC_C6_QEMU`, or `JBOCC_S3_QEMU` to include optional emulated boot checks in CTest.

#### Blink an external LED

With power disconnected, wire **GPIO3 → 1 kΩ resistor → red LED anode**, with the LED cathode connected to **GND**. The [ESP32-C3-DevKitM-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html) and [ESP32-C6-DevKitC-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c6/esp32-c6-devkitc-1/user_guide.html) pinouts break out GPIO3, and GPIO3 is also supported on ESP32-S3. This uses an ordinary external LED, independent of any onboard addressable RGB LED.

```sh
jbo --target esp32-c3 examples/blink/blink.jbo -o blink.bin
jbo --target esp32-c6 examples/blink/blink.jbo -o blink-c6.bin
jbo --target esp32-s3 examples/blink/blink.jbo -o blink-s3.bin
```

[examples/blink](examples/blink/README.md) ([blink.jbo](examples/blink/blink.jbo)) sets GPIO3 high for 500 ms and low for 500 ms in a repeating loop. Only the function arguments are folded, so the GPIO transitions happen at runtime. Use the same flash precautions and offset as above. See the [ESP32 GPIO, delay and camera reference](docs/language.md#esp32-gpio-delay-and-camera).

#### ESP32-S3 camera capture (OV2640 + LCD_CAM)

[examples/cam](examples/cam/README.md) ([cam.jbo](examples/cam/cam.jbo)) configures an ESP32-S3 DVP camera using board-configurable pin variables (no hardcoded pinout), initializes an OV2640 sensor over open-drain SCCB, captures a QQVGA (`160x120`) YUV422 frame via `LCD_CAM` + `GDMA` into internal SRAM, and streams the grayscale luminance channel over UART0 as a binary `P5` PGM image.

```sh
jbo --emit examples/cam/cam.jbo
jbo --target esp32-s3 -S examples/cam/cam.jbo -o cam.S
jbo --target esp32-s3 examples/cam/cam.jbo -o cam.bin
esptool --chip esp32s3 image-info cam.bin
```

### Additional targets: Raspberry Pi, RP2040, XIAO MG24, Arduino UNO R3/R4, ESP32/C5/S3 variants, Zynq-7010

Run `jbo --list-targets` to see all 78 supported targets:

- **Android (all 4 NDK ABIs, Termux auto-detected):** `android-arm64` (`arm64-v8a`), `android-armv7` (`armeabi-v7a`), `android-x64` (`x86_64`), `android-x86` (`x86`)

- **Additional architectures & GPU:** `linux-ppc64le` (PowerPC64 LE ELF `puts`), `linux-sparc64` (SPARC V9 64-bit ELF `puts`), `cuda-ptx` (NVIDIA CUDA PTX 7.0 `sm_50` kernel emitting `vprintf`)

- **BSD hosts (ELF `puts`, auto-detected natively):** `freebsd-x64`, `freebsd-arm64`, `openbsd-x64`, `openbsd-arm64`, `netbsd-x64`, `netbsd-arm64`

- **All Raspberry Pi boards (Linux):** `rpi-armv6` (Pi 1, Zero, Zero W), `rpi-armv7` (Pi 2/3/4/Zero 2 W 32-bit), `rpi-arm64` / `linux-arm64` (Pi 3/4/5/Zero 2 W/CM3/4/5 64-bit) — compatible with Seeed Studio 2-Channel CAN-Bus(FD) Shield HAT (MCP2518FD SPI)
- **Seeed Studio SenseCAP M4 Square:** `sensecap-m4-square` (x86-64 Linux edge gateway, LoRaWAN network; emits static `linux-x64` ELF)
- **Seeed Studio SenseCAP Multi (LoRaWAN Gateway):** `sensecap-multi` (ARM64 Linux, PoE, multiple LoRaWAN servers; alias of `linux-arm64`)
- **Seeed Studio LinkStar-H68K V2:** `linkstar-h68k-v2` (RK3568 quad Cortex-A55 ARM64, 4 GB RAM, 32 GB eMMC, Dual 2.5GbE + Dual 1GbE, Armbian/OpenWrt; alias of `linux-arm64`)
- **Seeed Studio reComputer J4012 Classic / Super:** `recomputer-j4012`, `recomputer-j4012-super` (NVIDIA Orin NX 16GB, 8-core Cortex-A78AE v8.2 ARM64, JetPack 5.x/6.2, 100/157 TOPS; alias of `linux-arm64`)
- **ESP32-WROOM-32 2.4 GHz:** `esp32` (Xtensa LX6, `xtensa-esp32-elf-gcc` / `JBOCC_XTENSA_ESP32_CC`)
- **ESP32-DevKitC-32 (ESP-32S CP2102 + GPIO 1-into-2 Shield):** `esp32-devkitc-32` (ESP32-WROOM-32 Xtensa LX6, 4 MB Flash, CP2102 USB-UART)
- **Type-C D1 Mini NodeMCU ESP32:** `esp32-d1-mini` (ESP32-WROOM-32 Xtensa LX6, 4 MB Flash, 5V USB-C, Wi-Fi/BLE)
- **ESP32-C5 / XIAO ESP32-C5 (2.4/5 GHz Wi-Fi 6):** `esp32-c5` (RV32IMAC, 8 MB Flash, 8 MB PSRAM)
- **ESP32-S3 variants:** `esp32-s3` (4 MB), `esp32-s3-n8r8` (8 MB Flash, 8 MB Octal PSRAM), `esp32-s3-n16r8` (16 MB Flash, 8 MB Octal PSRAM, external antenna switch via `.antenna .mode(pin, ext).`, OV2640/OV3660 camera)
- **RP2040 / Raspberry Pi Pico:** `rp2040` (ARM Cortex-M0+, `arm-none-eabi-gcc` / `JBOCC_ARM_CC`)
- **Seeed Studio XIAO MG24 (EFR32MG24):** `xiao-mg24` (ARM Cortex-M33, `arm-none-eabi-gcc`)
- **Seeed Studio XIAO SAMD21:** `xiao-samd21` (ATSAMD21G18A ARM Cortex-M0+ @ 48 MHz, 256 KB Flash, 32 KB RAM, pin `0..10`)
- **Arduino UNO R3:** `uno-r3` (AVR ATmega328P, `avr-gcc` / `JBOCC_AVR_CC`)
- **Arduino UNO R4 WiFi [ABX00087]:** `uno-r4-wifi` (Renesas RA4M1 ARM Cortex-M4F + 12×8 LED matrix; see [examples/uno-r4-matrix](examples/uno-r4-matrix/README.md))
- **7010 AD9363 SDR Board (XC7Z010CLG400 + AD9363ABCZ):** `zynq-7010` (ARM Cortex-A9 + PS7 SPI0 AD9363; see [examples/sdr-ad9363](examples/sdr-ad9363/README.md))
- **Heltec ESP32 LoRa V4 (ESP32-S3 + SX1262 915 MHz + OLED):** `heltec-lora-v4` (16 MB Flash, 2 MB PSRAM, `.lora .spi`/`.init`/`.tx`, I2C OLED; see [examples/heltec-lora-v4](examples/heltec-lora-v4/README.md))
- **Arduino UNO Q 2GB [ABX00162] / 4GB / GeeekPi Starter Kit / Modulino Knob & Pixels Bundles:** `uno-q-mpu` (Qualcomm Dragonwing QRB2210 ARM64 Debian Linux) and `uno-q-mcu` (STM32U585 ARM Cortex-M33; Qwiic I2C Modulino Knob rotary encoder & Modulino Pixels RGB LED module compatible)
- **ESP32-P4-WIFI6-DEV-KIT:** `esp32-p4` (dual-core RISC-V RV32IMACF @ 400 MHz, 16 MB Flash, + ESP32-C6 Wi-Fi 6 co-processor, MIPI-CSI/DSI, Ethernet)
- **KLAYERS ESP32-P4 Dev Board (100 Mbps RJ45 Ethernet):** `klayers-p4-eth` (dual-core RISC-V RV32IMACF @ 400 MHz, 16 MB Flash, RJ45 100 Mbps)
- **ESP32-P4-NANO RISC-V Dev Board:** `esp32-p4-nano` (dual-core RV32IMACF @ 400 MHz, 16 MB Flash, 32 MB PSRAM, MIPI-CSI/DSI, H.264, 100M RJ45, PoE header)
- **Waveshare ESP32-S3 2.06" AMOLED Touch Watch (ESP32-S3R8):** `waveshare-s3-watch` (32 MB Flash, 8 MB PSRAM, CO5300 AMOLED + FT3168 touch)
- **M5Stack NanoC6 Dev Kit:** `m5stack-nanoc6` (ESP32-C6, Wi-Fi 6, Zigbee, IR TX GPIO 3, Grove SDA=2/SCL=1, Blue LED=7, RGB LED=20, Button=9)
- **M5Stack M5StickS3:** `m5sticks3` (ESP32-S3, 8 MB Flash, Mini IoT dev kit)
- **ELECFREAKS micro:bit Wukong Expansion Board:** `microbit-wukong` (nRF52833 ARM Cortex-M4, `.servo .set(ch, angle).`, `.motor .set(ch, speed).`; see [examples/wukong](examples/wukong/README.md))
- **FREENOVE ESP8266 Dev Board:** `esp8266` (Xtensa LX106 @ 160 MHz, `xtensa-lx106-elf-gcc` / `JBOCC_XTENSA_LX106_CC`, `esptool --chip esp8266`)
- **Hosyond ESP8266 ESP-12E CP2102 NodeMCU Lua:** `esp8266-nodemcu` (Xtensa LX106 @ 160 MHz, 4 MB Flash, CP2102 USB-UART)
- **D1 Mini NodeMCU ESP8266 Type-C:** `esp8266-d1-mini` (Xtensa LX106 @ 160 MHz, 4 MB Flash, USB-C)
- **RAKwireless WisBlock Meshtastic Starter Kit (RAK19007 + RAK4631):** `rak4631` (nRF52840 Cortex-M4F + SX1262 915 MHz LoRa, `.lora .spi`/`.init`/`.tx`)
- **Waveshare ESP32-S3 1.69" E6 Full-Color e-Paper Dev Board:** `waveshare-s3-epaper` (ESP32-S3, 16 MB Flash, SPI E6 e-paper via `.display .init(3).`)
- **XTEINK X3 3.7" Pocket eBook Reader:** `xteink-x3` (ESP32-C3, 16 MB Flash, SPI e-paper via `.display .init(3).`)
- **Nordic Semiconductor nRF54L15-DK:** `nrf54l15-dk` (ARM Cortex-M33 @ 128 MHz, Bluetooth 6.x/Thread/Matter/Zigbee, P1 `0..31`, UARTE00)
- **Raytac AN54LQ-DB-15 (Nordic nRF54L15 Demo Board):** `an54lq-db-15` (ARM Cortex-M33 @ 128 MHz, 31 GPIO, BLE, chip antenna, UARTE00)
- **Raytac AN54LQ-UAT (Nordic nRF54L15 Bluetooth 6.0 UART AT Module):** `an54lq-uat` (ARM Cortex-M33 @ 128 MHz, u.FL external antenna, UARTE00)
- **KLAYERS ESP32-S3 3.49" IPS Touchscreen (172×640):** `klayers-s3-349` (ESP32-S3R8, 16 MB Flash, 8 MB PSRAM, `.display .init(4).`)
- **Waveshare RP2350 GEEK Dev Board:** `rp2350-geek` (RP2350 ARM Cortex-M33, 16 MB Flash, GPIO `0..29`, UART0, 1 MHz timer, 1.14" ST7789 LCD)
- **Waveshare RP2350B-Plus-W Dev Board:** `rp2350b-plus-w` (RP2350B ARM Cortex-M33, Wi-Fi/Bluetooth, GPIO `0..29`, UART0, 1 MHz timer)
- **RP2350 Matrix Dev Board (8×8 RGB LED Matrix + 6-axis IMU):** `rp2350-matrix` (RP2350 ARM Cortex-M33, GPIO `0..29`, UART0, 1 MHz timer)
- **Arduino Nano ESP32 [ABX00083]:** `nano-esp32` (u-blox NORA-W106 ESP32-S3, 16 MB Flash, 8 MB PSRAM, USB-C, Wi-Fi/BLE)
- **Teensy 4.1 (without Ethernet):** `teensy41` (NXP i.MX RT1062 ARM Cortex-M7 @ 600 MHz, LPUART1, GPIO `0..41`, SysTick 600 MHz)
- **Teensy 2.0++ (AT90USB1286):** `teensy2pp` (AVR AT90USB1286 @ 16 MHz, `avr-gcc -mmcu=at90usb1286` / `JBOCC_AVR_CC`)
- **SparkFun RedBoard Artemis ATP:** `artemis-atp` (Ambiq Apollo3 ARM Cortex-M4F, 1 MB Flash, USB-C, Qwiic I2C, MEMS mic, GPIO `0..47`)
- **RF Signal Generator Dev Board (35 MHz–4.4 GHz, ADF4351):** `adf4351-rf` (STM32 ARM Cortex-M, 3-wire SPI `LE`/`CLK`/`DAT`, lock detect, SMA OUT+/OUT-)
- **STM32 NUCLEO-L010RB (Nucleo-64):** `nucleo-l010rb` (STM32L010RB ARM Cortex-M0+, 128 KB Flash, 20 KB RAM, PA0..PA15)
- **ThinkNode M2 LoRa ESP32 Dev Board:** `thinknode-m2` (ESP32-S3 + SX1262 915 MHz LoRa + 1.3" I2C OLED, 16 MB Flash)
- **ESP32-C6 2.06" AMOLED Touch Watch (410×502):** `esp32-c6-watch` (ESP32-C6, RV32IMAC, 16 MB Flash, display support)
- **ESP32 16MB + 1.9" ST7789 170×320 TFT LCD:** `esp32-st7789-19` (Xtensa LX6, 16 MB Flash, CH340 USB-C)
- **ESP32-2432S028R (2.8" ILI9341 240×320 Resistive Touch, CYD):** `esp32-2432s028r` (ESP32 Xtensa LX6, 4 MB Flash, Wi-Fi/BT)
- **ESP32-S3 Ethernet Dev Board with PoE:** `esp32-s3-eth-poe` (ESP32-S3, 16 MB Flash, RJ45 10/100 PoE, camera interface, TF card)
- **Waveshare ESP32-S3-CAM-OV3660 Dev Board:** `esp32-s3-cam-ov3660` (ESP32-S3, 16 MB Flash, OV3660 DVP camera, SPI/QSPI display, audio mic/speaker)
- **Adafruit MicroSD Card Breakout Board+ [ADA254]:** 5V-ready SPI microSD breakout (74HC4050 level shifter + 3.3V regulator; see [examples/microsd](examples/microsd/README.md))
- **LILYGO T-Radar V1.0 (Acconeer A121 PCR):** 60 GHz pulsed coherent radar SPI expansion board (`CS`/`CLK`/`MISO`/`MOSI`/`INTERRUPT`/`ENABLE`; see [examples/t-radar](examples/t-radar/README.md))
- **Altera / Intel MAX II EPM240 CPLD Board:** 240-LE CPLD (50 MHz clock, 10-pin JTAG); Verilog starter in [examples/epm240](examples/epm240/README.md)

See [examples/display](examples/display/README.md) for standard ESP32-C6/C5/C3 displays (SSD1306, ST7789, ILI9341) and [examples/cam-ov3660](examples/cam-ov3660/README.md) for ESP32-S3-N16R8 OV3660 + external antenna.

### WebAssembly

```sh
jbo --wasm scope.wasm examples/scope/scope.jbo
node examples/run.mjs scope.wasm
```

The module exports memory and run(). It imports env.write(i32 pointer, i32 byteCount) for UTF-8 output. [examples/run.mjs](examples/run.mjs) provides the host interface.

## Build from source

Use a C11 compiler and CMake 3.20 or newer for the commands below. Run these commands from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Run `./build/jbocc --help` on Unix or `.\build\Release\jbocc.exe --help` with the Visual Studio generator. CTest uses GNU binutils on Linux x64, Node.js for WebAssembly and a multi-target Clang for cross-assembly on Linux.

## Continuous integration

Pushes, pull requests and manual dispatch build seven compiler artifacts. Download the artifact named `jbocc-<host>` from the Actions run. Choose the machine that runs the compiler. The `--target` option selects the output platform independently and defaults to the host.

| Compiler host | Build and checks |
|---|---|
| linux-x64, linux-arm64, macos-x64, macos-arm64, windows-x64 | Native Release builds and example execution |
| linux-riscv | Static RV64GC LP64D cross-build on Linux x64. QEMU runs the compiler and a program it generates. |
| windows-arm64 | MSVC ARM64 cross-build on Windows x64. CI checks the PE architecture, then downloads and runs the artifact on Windows ARM64. |

Extract the downloaded ZIP. Windows includes jbocc.exe directly. On Linux and macOS unpack the enclosed tar.gz to preserve executable permissions. The archives include license notices and the source revision. Python 3 runs the math and native driver tests.

## GitHub Releases

Push a version tag on a commit containing this workflow to publish a release. The workflow accepts three numeric components with an optional lowercase v prefix, such as `v1.2.3` or `1.2.3`. A suffix like `-rc.1` marks a prerelease. Build metadata such as `+build.4` is optional.

```sh
git tag -a v1.2.3 -m "jbo v1.2.3"
git push origin v1.2.3
```

CI waits for all seven builds and Windows ARM64 verification, checks the five tarballs and two Windows ZIPs, and attaches them with SHA256SUMS and generated notes to the [release](https://github.com/jbo-org/compiler/releases). Pushes to main test packaging without publishing. Pull requests, manual runs and unrelated tags cannot publish. Only the publication job gets contents write permission. Use a new version for each release.

## License

[Mozilla Public License 2.0](LICENSE). The bundled [argparse](vendor/argparse/LICENSE) library uses the MIT license.

## Standard Library (`stdlib/`)

The `stdlib/` directory stages 16 standard library packages (`base64`, `bytes`,
`css`, `csv`, `html`, `http`, `io`, `json`, `net`, `serialization`, `signals`,
`socket`, `tls`, `unix`, `xml`, `yaml`), each with a `jbo.package.json`
manifest.
