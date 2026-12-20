# ESP32-C3 / ESP32-C6 / ESP32-S3 LED Blink Firmware

[blink.jbo](blink.jbo) is a bare-metal firmware example for **ESP32-C3** (`rv32imc`), **ESP32-C6** (`rv32imac`), and **ESP32-S3** (`Xtensa LX7`) that drives an external active-high LED on **GPIO3** high for 500 ms and low for 500 ms in an infinite `rapli ... fanmo rapli` loop.

Only the function arguments and arithmetic are folded at compile time; the GPIO register writes and delays execute at runtime (using ROM `ets_delay_us` on C3/C6 and the 16 MHz SYSTIMER on S3). Direct execution (`--run`), desktop targets, and WebAssembly reject hardware operations.

## Wiring

With power disconnected, wire:

**GPIO3 → 1 kΩ resistor → red LED anode**, with the LED cathode connected to **GND**.

Both [ESP32-C3-DevKitM-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html) and [ESP32-C6-DevKitC-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c6/esp32-c6-devkitc-1/user_guide.html) break out GPIO3. This uses an ordinary external LED, independent of any onboard addressable RGB LED.

## Build and inspect

Requires Clang with RISC-V support, `ld.lld`, and Espressif `esptool` v5 on `PATH` (override with `JBOCC_CLANG` and `JBOCC_ESPTOOL`).

From the repository root:

```sh
jbocc --emit examples/blink/blink.jbo

# ESP32-C3
jbocc --target esp32-c3 -S examples/blink/blink.jbo -o blink.S
jbocc --target esp32-c3 examples/blink/blink.jbo -o blink.bin
esptool --chip esp32c3 image-info blink.bin

# ESP32-C6
jbocc --target esp32-c6 -S examples/blink/blink.jbo -o blink-c6.S
jbocc --target esp32-c6 examples/blink/blink.jbo -o blink-c6.bin
esptool --chip esp32c6 image-info blink-c6.bin

# ESP32-S3 (requires xtensa-esp32s3-elf-gcc / JBOCC_XTENSA_CC)
jbocc --target esp32-s3 -S examples/blink/blink.jbo -o blink-s3.S
jbocc --target esp32-s3 examples/blink/blink.jbo -o blink-s3.bin
esptool --chip esp32s3 image-info blink-s3.bin
```

Or use the local [Makefile](Makefile) from `examples/blink`:

```sh
make                          # build blink.bin for esp32-c3
make TARGET=esp32-c6          # build blink.bin for esp32-c6
make TARGET=esp32-s3          # build blink.bin for esp32-s3
make TARGET=esp32-s3 asm      # emit blink.S for esp32-s3
make emit                     # inspect operation listing
make TARGET=esp32-s3 flash PORT=/dev/ttyUSB0
make clean
```

Expected `--emit` operation listing:

```text
GPIO_OUTPUT 3
LOOP
GPIO_HIGH 3
DELAY_MS 500
GPIO_LOW 3
DELAY_MS 500
END_LOOP
```

## Flashing

**Flashing replaces the existing bootloader at offset `0x0`.** Back up the board first. Use a compatible 4 MB ESP32-C3 or ESP32-C6 development board with 40 MHz DIO flash and standard ROM settings, without secure boot or flash encryption. Never flash the `.elf` or `.o` file. Substitute your serial port below:

```sh
esptool --chip esp32c3 --port /dev/ttyUSB0 write-flash 0x0 blink.bin
# or for ESP32-C6 / ESP32-S3:
esptool --chip esp32c6 --port /dev/ttyUSB0 write-flash 0x0 blink-c6.bin
esptool --chip esp32s3 --port /dev/ttyUSB0 write-flash 0x0 blink-s3.bin
```

The ESP32-C3 firmware has been verified in Espressif QEMU by tracing alternating GPIO3 set/clear register writes (`JBOCC_C3_QEMU`, `JBOCC_C6_QEMU`, `JBOCC_S3_QEMU`); physical hardware LED timing remains unverified. See the [GPIO, delay and camera reference](../../docs/language.md#esp32-gpio-delay-and-camera).
