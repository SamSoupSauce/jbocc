# Quoted Printing and ESP32-C3 / C6 / S3 UART0 Demo

[print.jbo](print.jbo) demonstrates quoted output using `mi cusku lu ... li'u`, optional compile-time English translation with `-e` / `--english`, and building a bare-metal ESP32-C3, ESP32-C6, or ESP32-S3 UART0 firmware image.

## Desktop and WebAssembly

Run directly from the repository root:

```sh
jbocc --run examples/print/print.jbo
# mi citka ti

jbocc --run -e examples/print/print.jbo
# I eat this.
```

Compile to a native executable:

```sh
jbocc -e examples/print/print.jbo -o print-demo
./print-demo
# I eat this.
```

Compile to WebAssembly and run with Node.js:

```sh
jbocc --wasm print.wasm -e examples/print/print.jbo
node examples/run.mjs print.wasm
# I eat this.
```

Or use the local [Makefile](Makefile) from `examples/print`:

```sh
make run          # evaluate directly
make run-english  # evaluate with English translation
make              # build native ./print executable
make run-wasm     # build print.wasm and run via ../run.mjs
make esp32-c3     # build print.bin for ESP32-C3
make esp32-c6     # build print-c6.bin for ESP32-C6
make esp32-s3     # build print-s3.bin for ESP32-S3
make clean
```

Quoted printing asserts no facts. See [Quoted printing](../../docs/language.md#quoted-printing) for the supported English translation vocabulary.

## ESP32-C3, ESP32-C6, and ESP32-S3 UART0 firmware

ESP32-C3 and ESP32-C6 require Clang with RISC-V support (`JBOCC_CLANG`) and `ld.lld`; ESP32-S3 requires `xtensa-esp32s3-elf-gcc` (`JBOCC_XTENSA_CC`). All three require Espressif `esptool` v5 (`JBOCC_ESPTOOL`) for `.bin` generation.

```sh
# ESP32-C3
jbocc --target esp32-c3 -S examples/print/print.jbo -o print.S
jbocc --target esp32-c3 -c examples/print/print.jbo -o print.o
jbocc --target esp32-c3 examples/print/print.jbo -o print.elf
jbocc --target esp32-c3 examples/print/print.jbo -o print.bin
esptool --chip esp32c3 image-info print.bin

# ESP32-C6
jbocc --target esp32-c6 examples/print/print.jbo -o print-c6.bin
esptool --chip esp32c6 image-info print-c6.bin

# ESP32-S3
jbocc --target esp32-s3 examples/print/print.jbo -o print-s3.bin
esptool --chip esp32s3 image-info print-s3.bin
```

Load addresses in SRAM:
- **ESP32-C3**: code `0x40380000`, data `0x3fc90000`
- **ESP32-C6**: code `0x40800000`, data `0x40810000`
- **ESP32-S3**: code `0x40378000`, data `0x3fc98000`

Startup disables the boot watchdogs, writes precomputed lines to the ROM-configured UART0 FIFO with CRLF, then waits for interrupts.

**Flashing replaces the existing bootloader at offset `0x0`.** Back up the board first. Use a compatible 4 MB+ ESP32-C3, ESP32-C6, or ESP32-S3 development board with 40 MHz DIO flash and standard ROM UART0 settings, without secure boot or flash encryption. Never flash the `.elf` or `.o` file.

```sh
esptool --chip esp32c3 --port /dev/ttyUSB0 write-flash 0x0 print.bin
esptool --chip esp32c6 --port /dev/ttyUSB0 write-flash 0x0 print-c6.bin
esptool --chip esp32s3 --port /dev/ttyUSB0 write-flash 0x0 print-s3.bin
```

Open UART0 at 115200 baud, 8N1, and reset the board. The expected line after the ROM log is `mi citka ti`. Set `JBOCC_C3_QEMU`, `JBOCC_C6_QEMU`, or `JBOCC_S3_QEMU` to include optional emulated boot checks in CTest.
