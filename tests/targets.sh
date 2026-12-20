set -eu
compiler=$1
clang=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Verify all 78 targets emit non-empty assembly for a portable program.
"$compiler" --list-targets > "$tmp/all-targets"
count=$(wc -l < "$tmp/all-targets")
[ "$count" -eq 78 ] || { echo "Expected 78 targets, got $count"; exit 1; }
while read -r t; do
    "$compiler" -S -o - --target "$t" examples/scope/scope.jbo > "$tmp/out.S"
    test -s "$tmp/out.S"
done < "$tmp/all-targets"
echo "All $count targets emitted assembly"

generic="examples/example/example.jbo examples/natural/natural.jbo examples/print/print.jbo examples/logic/logic.jbo examples/scope/scope.jbo examples/math/math.jbo examples/functions/functions.jbo"

# Cross-assemble host and RISC-V ESP32 targets with clang.
for pair in \
    esp32-c3:riscv32-unknown-elf \
    esp32-c5:riscv32-unknown-elf \
    esp32-c6:riscv32-unknown-elf \
    esp32-p4:riscv32-unknown-elf \
    esp32-p4-nano:riscv32-unknown-elf \
    klayers-p4-eth:riscv32-unknown-elf \
    m5stack-nanoc6:riscv32-unknown-elf \
    esp32-c6-watch:riscv32-unknown-elf \
    xteink-x3:riscv32-unknown-elf \
    linux-riscv:riscv64-linux-gnu \
    linux-x64:x86_64-linux-gnu \
    sensecap-m4-square:x86_64-linux-gnu \
    linux-arm64:aarch64-linux-gnu \
    rpi-arm64:aarch64-linux-gnu \
    uno-q-mpu:aarch64-linux-gnu \
    sensecap-multi:aarch64-linux-gnu \
    linkstar-h68k-v2:aarch64-linux-gnu \
    recomputer-j4012:aarch64-linux-gnu \
    recomputer-j4012-super:aarch64-linux-gnu \
    macos-x64:x86_64-apple-darwin \
    macos-arm64:arm64-apple-darwin \
    windows-x64:x86_64-pc-windows-msvc \
    windows-arm64:aarch64-pc-windows-msvc \
    freebsd-x64:x86_64-unknown-freebsd \
    freebsd-arm64:aarch64-unknown-freebsd \
    openbsd-x64:x86_64-unknown-openbsd \
    openbsd-arm64:aarch64-unknown-openbsd \
    netbsd-x64:x86_64-unknown-netbsd \
    netbsd-arm64:aarch64-unknown-netbsd \
    android-arm64:aarch64-linux-android \
    android-x64:x86_64-linux-android; do
    target=${pair%:*}
    triple=${pair#*:}
    files=$generic
    case "$target" in
        esp32-c3|xteink-x3|esp32-c5) files="$files examples/blink/blink.jbo" ;;
        esp32-c6|m5stack-nanoc6|esp32-c6-watch) files="$files examples/blink/blink.jbo examples/display/display.jbo" ;;
        esp32-p4|esp32-p4-nano|klayers-p4-eth) files="$files examples/blink/blink.jbo" ;;
    esac
    for file in $files; do
        "$compiler" -S -o - --target "$target" "$file" > "$tmp/p.S"
        set --
        case "$target" in
            esp32-c3|xteink-x3) set -- -march=rv32imc -mabi=ilp32 ;;
            esp32-c5|esp32-c6|m5stack-nanoc6|esp32-c6-watch) set -- -march=rv32imac -mabi=ilp32 ;;
            esp32-p4|esp32-p4-nano|klayers-p4-eth) set -- -march=rv32imafc -mabi=ilp32f ;;
            linux-riscv) set -- -march=rv64gc -mabi=lp64d ;;
        esac
        "$clang" -target "$triple" "$@" -c "$tmp/p.S" -o "$tmp/p.o"
    done
    JBOCC_CLANG="$clang" "$compiler" --target "$target" -c examples/scope/scope.jbo -o "$tmp/driver.o"
    test -s "$tmp/driver.o"
    echo "$target passed"
done

# Cross-assemble bare-metal ARM targets when arm-none-eabi-gcc is available.
if command -v "${JBOCC_ARM_CC:-arm-none-eabi-gcc}" >/dev/null 2>&1; then
    for target in rp2040 rp2350-geek rp2350b-plus-w rp2350-matrix xiao-mg24 xiao-samd21 uno-r4-wifi uno-q-mcu microbit-wukong rak4631 nrf54l15-dk an54lq-db-15 an54lq-uat teensy41 artemis-atp adf4351-rf nucleo-l010rb zynq-7010; do
        "$compiler" --target "$target" -c examples/blink/blink.jbo -o "$tmp/arm.o"
        test -s "$tmp/arm.o"
    done
    "$compiler" --target uno-r4-wifi -c examples/uno-r4-matrix/uno-r4-matrix.jbo -o "$tmp/arm.o"
    "$compiler" --target microbit-wukong -c examples/wukong/wukong.jbo -o "$tmp/arm.o"
    "$compiler" --target zynq-7010 -c examples/sdr-ad9363/sdr-ad9363.jbo -o "$tmp/arm.o"
    echo "ARM MCU + Zynq targets passed"
fi

# Cross-assemble AVR targets when avr-gcc is available.
if command -v "${JBOCC_AVR_CC:-avr-gcc}" >/dev/null 2>&1; then
    for target in uno-r3 teensy2pp; do
        "$compiler" --target "$target" -c examples/blink/blink.jbo -o "$tmp/avr.o"
        test -s "$tmp/avr.o"
    done
    echo "AVR targets passed"
fi

# Cross-assemble Xtensa ESP32-S3 targets when xtensa-esp32s3-elf-gcc is available.
if command -v "${JBOCC_XTENSA_CC:-xtensa-esp32s3-elf-gcc}" >/dev/null 2>&1; then
    for file in $generic examples/blink/blink.jbo examples/cam/cam.jbo examples/cam-ov3660/cam-ov3660.jbo; do
        "$compiler" --target esp32-s3 -c "$file" -o "$tmp/s3.o"
        test -s "$tmp/s3.o"
    done
    "$compiler" --target heltec-lora-v4 -c examples/heltec-lora-v4/heltec-lora-v4.jbo -o "$tmp/s3.o"
    "$compiler" --target esp32-s3-cam-ov3660 -c examples/cam-ov3660/cam-ov3660.jbo -o "$tmp/s3.o"
    echo "esp32-s3 passed"
fi
