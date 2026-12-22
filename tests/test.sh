set -eu
compiler=${1:-./build/jbocc}
check() {
    mode=--run
    if [ "${3:-}" = --emit ]; then mode=; fi
    actual=$(printf '%s\n' "$1" | "$compiler" $mode ${3:-} -)
    [ "$actual" = "$2" ] || { echo "Expected $2, got $actual"; exit 1; }
}
check "$(cat examples/example/example.jbo)" 'yes
ma = mi
unknown
ma = ti'
check 'MI prami do
mi prami ma' 'ASSERT prami(mi, do)
FIND prami(mi, ma)' --emit
check 'mi prami ma
mi nelci ta
mi prami ti
mi prami ti
mi prami do
mi prami ma' 'unknown
ma = do, ti'
for bad in 'mi prami' 'mi foo do' 'ma prami ma' 'xu mi prami ma' 'mi nelci xyz'; do
    if result=$(printf 'xu mi prami do\n%s\n' "$bad" | "$compiler" - 2>&1); then exit 1; fi
    case "$result" in "line 2:"*) ;; *) exit 1 ;; esac
done
echo '8 checks passed'

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
run_asm() {
    "$compiler" --asm -o - "$1" > "$tmp/program.S"
    as --64 "$tmp/program.S" -o "$tmp/program.o"
    ld "$tmp/program.o" -o "$tmp/program"
    "$tmp/program" > "$tmp/result"
    diff -u "$2" "$tmp/result"
}
for op in je ja; do
    for a in false true; do
        for b in false true; do
            echo "test $op $a $b"
        done
    done
done > "$tmp/table"
printf 'test na false\ntest na true\n' >> "$tmp/table"
printf 'false\nfalse\nfalse\ntrue\nfalse\ntrue\ntrue\ntrue\ntrue\nfalse\n' > "$tmp/expected"
run_asm "$tmp/table" "$tmp/expected"
printf 'true\ntrue\nfalse\n' > "$tmp/expected"
run_asm examples/logic/logic.jbo "$tmp/expected"
printf 'test mi prami do\nmi prami do\ntest na (na (mi prami do))\nmi prami ma\nxu do prami mi\n' > "$tmp/order"
printf 'false\ntrue\nma = do\nunknown\n' > "$tmp/expected"
run_asm "$tmp/order" "$tmp/expected"
for bad in 'je true' 'na' 'ja true false true' '(true' 'ma prami do' 'mi foo do' 'true)' 'xor true false'; do
    if printf 'mi prami do\ntest %s\n' "$bad" | "$compiler" - --asm > "$tmp/out" 2> "$tmp/error"; then exit 1; fi
    test ! -s "$tmp/out"
    grep -q '^line 2:' "$tmp/error"
done
echo '10 truth table cases, 3 nested/example results, 4 order/query results and 8 invalid expressions passed'
printf 'yes\nyes\nunknown\nyes\nyes\nunknown\n' > "$tmp/expected"
run_asm examples/natural/natural.jbo "$tmp/expected"
"$compiler" --run examples/natural/natural.jbo > "$tmp/result"
diff -u "$tmp/expected" "$tmp/result"
check "mi ja'a je'a prami do .i ma se prami mi" 'ma = do'
for word in te ve xe "na'e" "no'e" "to'e"; do
    printf 'mi %s prami do\nxu mi %s prami do\nxu mi prami do\n' "$word" "$word" | "$compiler" --run - > "$tmp/cmavo"
    printf 'yes\nunknown\n' | diff -u - "$tmp/cmavo"
done
for verb in dunda zvati ponse djuno zgana tavla; do
    printf 'mi %s ti\nxu mi %s ti\nmi %s ma\n' "$verb" "$verb" "$verb" | "$compiler" --run - > "$tmp/verb"
    printf 'yes\nma = ti\n' | diff -u - "$tmp/verb"
done
if echo 'mi klama do' | "$compiler" - 2>"$tmp/error"; then exit 1; fi
grep -q catalog "$tmp/error"
echo 'Natural syntax and vocabulary checks passed'
for mode in '' -e --english; do
    if [ -n "$mode" ]; then echo 'I eat this.'; else echo 'mi citka ti'; fi > "$tmp/expected"
    "$compiler" --run $mode examples/print/print.jbo > "$tmp/result"
    diff -u "$tmp/expected" "$tmp/result"
    "$compiler" --asm -o - $mode examples/print/print.jbo > "$tmp/program.S"
    as --64 "$tmp/program.S" -o "$tmp/program.o"
    ld "$tmp/program.o" -o "$tmp/program"
    "$tmp/program" > "$tmp/result"
    diff -u "$tmp/expected" "$tmp/result"
done
check "mi cusku lu do nelci mi li'u .i xu do nelci mi" 'You like me.
unknown' --english
for mode in '' --asm; do
    if echo "mi cusku lu mi klama do li'u" | "$compiler" - --english $mode > "$tmp/out" 2>"$tmp/error"; then exit 1; fi
    grep -q 'line 1: unsupported English translation' "$tmp/error"
    test ! -s "$tmp/out"
done
echo 'Print checks passed'
"$compiler" --help | grep -q "^Usage: jbocc "
"$compiler" --help | grep -q -- '--english'
"$compiler" -h | grep -q -- '-e'
for args in '--c' '--bogus' '--emit --asm' 'examples/print/print.jbo examples/print/print.jbo'; do
    if "$compiler" $args > "$tmp/out" 2>&1; then exit 1; fi
done
for example in example natural scope; do
    "$compiler" --run "examples/$example/$example.jbo" > "$tmp/expected"
    run_asm "examples/$example/$example.jbo" "$tmp/expected"
    grep -q '^_start:' "$tmp/program.S"
    grep -q 'syscall' "$tmp/program.S"
    if grep -Eq '#include|puts@|call ' "$tmp/program.S"; then exit 1; fi
done
"$compiler" -S -o - examples/scope/scope.jbo > "$tmp/short.S"
diff -u "$tmp/program.S" "$tmp/short.S"
minimal_case() {
    echo "$1" > "$tmp/input"
    printf '%b' "$2" > "$tmp/expected"
    run_asm "$tmp/input" "$tmp/expected"
    if grep -E "$3" "$tmp/program.S"; then exit 1; fi
}
minimal_case '' '' 'rodata|write|include'
minimal_case 'mi citka ti' '' 'rodata|write|include'
minimal_case 'test na (je true false)' 'true\n' 'facts|find|terms|bool ja'
minimal_case 'test ja false (mi citka ti)' 'false\n' 'find|terms|bool (je|na)'
minimal_case 'xu mi citka ti' 'unknown\n' 'find|terms|bool (ja|je|na)'
"$compiler" --asm -o - examples/logic/logic.jbo > "$tmp/program.S"
minimal_case 'ma prami do' 'unknown\n' 'facts|stdbool'
minimal_case 'ma prami do .i ti prami do .i mi prami do .i do se prami mi .i ma prami do .i mi prami ma' 'unknown\nma = mi, ti\nma = do\n' 'terms|find'
if grep -Eq "fact_|stdbool" "$tmp/program.S"; then exit 1; fi
minimal_case 'xu mi prami do .i mi prami do .i xu do se prami mi' 'unknown\nyes\n' 'terms|find'
printf 'ma = ti, ta, tu\nma = ti, ta\nma = ti\n' > "$tmp/expected"
run_asm examples/scope/scope.jbo "$tmp/expected"
if grep -Eq 'fact|stdbool|= false' "$tmp/program.S"; then exit 1; fi
"$compiler" --run examples/scope/scope.jbo > "$tmp/result"
diff -u "$tmp/expected" "$tmp/result"
cat > "$tmp/local" <<'JBO'
mi citka ti
tu'e
mi citka ti
mi citka ta
xu mi citka ti
tu'u
tu'e
xu mi citka ta
xu mi citka ti
tu'u
JBO
printf 'yes\nunknown\nyes\n' > "$tmp/expected"
run_asm "$tmp/local" "$tmp/expected"
"$compiler" --run "$tmp/local" > "$tmp/result"
diff -u "$tmp/expected" "$tmp/result"
sed 's/^xu /test /' "$tmp/local" > "$tmp/local-test"
printf 'true\nfalse\ntrue\n' > "$tmp/expected"
run_asm "$tmp/local-test" "$tmp/expected"
for bad in "tu'e" "tu'u"; do
    if echo "$bad" | "$compiler" - --asm > "$tmp/out" 2>"$tmp/error"; then exit 1; fi
    grep -q '^line 1:' "$tmp/error"
    test ! -s "$tmp/out"
done
cat > "$tmp/block" <<'JBO'
tu'e
mi citka ta
mi citka ta
test mi citka ta
tu'u
test mi citka ta
JBO
printf 'true\nfalse\n' > "$tmp/expected"
run_asm "$tmp/block" "$tmp/expected"
if "$compiler" </dev/null > "$tmp/out" 2> "$tmp/error"; then exit 1; fi
test ! -s "$tmp/out"
printf 'Error: no input files\n' | diff -u - "$tmp/error"
"$compiler" -S -o - --eval "mi cusku lu mi citka ti li'u" -e > "$tmp/inline"
"$compiler" -S -o - --target linux-x64 -e examples/print/print.jbo > "$tmp/file"
diff -u "$tmp/file" "$tmp/inline"
"$compiler" --list-targets > "$tmp/targets"
test "$(wc -l < "$tmp/targets")" -eq 78
while read -r target; do
    "$compiler" -S -o - --target="$target" --eval "$(cat examples/scope/scope.jbo)" > "$tmp/inline"
    "$compiler" -S -o - -t "$target" examples/scope/scope.jbo > "$tmp/file"
    diff -u "$tmp/file" "$tmp/inline"
done < "$tmp/targets"
"$compiler" --run --eval 'test je true false' | grep -qx false
"$compiler" --wasm "$tmp/new.wasm" --eval "$(cat examples/logic/logic.jbo)"
"$compiler" --wasm "$tmp/old.wasm" examples/logic/logic.jbo
cmp "$tmp/old.wasm" "$tmp/new.wasm"
for args in '--eval foo examples/print/print.jbo' '--target bad examples/print/print.jbo' '--run --target linux-x64 examples/print/print.jbo' '--run --asm examples/print/print.jbo'; do
    if "$compiler" $args > "$tmp/out" 2>&1; then exit 1; fi
done
driver=$(realpath "$compiler")
cp examples/scope/scope.jbo "$tmp/demo.jbo"
(
    cd "$tmp"
    "$driver" -S demo.jbo
    grep -q '^_start:' demo.S
    "$driver" -c demo.jbo
    test -s demo.o
    "$driver" demo.o -o 'demo binary'
    "$driver" demo.jbo
    ./a.out > result
    './demo binary' > linked
    diff -u linked result
    "$driver" --eval "mi cusku lu mi citka ti li'u" -e -o say
    ./say | grep -qx 'I eat this.'
    "$driver" -S --eval 'mi citka ti' -o 'name with spaces.S'
    test -s 'name with spaces.S'
    for opts in '-S -c' '-c --run' '-o demo.jbo' '-o -' '--run -o file'; do
        if "$driver" $opts demo.jbo 2>err; then exit 1; fi
    done
    test -s demo.jbo
)
(
    cd "$tmp"
    printf 'mi citka ti\n' | "$driver" -c -
    test -s a.o
    "$driver" -S --eval 'mi citka ti'
    test -s a.S
    if JBOCC_CC=missing-jbocc-tool "$driver" demo.jbo -o no-tool 2>err; then exit 1; fi
    grep -q 'missing-jbocc-tool' err
    test ! -e no-tool
)
"$compiler" --emit examples/blink/blink.jbo > "$tmp/blink"
printf 'GPIO_OUTPUT 3\nLOOP\nGPIO_HIGH 3\nDELAY_MS 500\nGPIO_LOW 3\nDELAY_MS 500\nEND_LOOP\n' > "$tmp/expected"
diff -u "$tmp/expected" "$tmp/blink"
"$compiler" -S -o - -t esp32-c3 examples/blink/blink.jbo > "$tmp/blink.S"
grep -q 'j .Lrepeat' "$tmp/blink.S"
grep -q '0x60004000' "$tmp/blink.S"
grep -q '0x40000050' "$tmp/blink.S"
"$compiler" -S -o - -t esp32-c6 examples/blink/blink.jbo > "$tmp/blink-c6.S"
grep -q 'j .Lrepeat' "$tmp/blink-c6.S"
grep -q '0x600b1c00' "$tmp/blink-c6.S"
grep -q '0x60091000' "$tmp/blink-c6.S"
grep -q '0x60090000' "$tmp/blink-c6.S"
grep -q '0x40000040' "$tmp/blink-c6.S"
grep -q '0x40860000' "$tmp/blink-c6.S"
"$compiler" -S -o - -t esp32-c6 examples/print/print.jbo > "$tmp/print-c6.S"
grep -q '0x600b1c00' "$tmp/print-c6.S"
grep -q '0x60000000' "$tmp/print-c6.S"
grep -q 'andi a0, a0, 0xff' "$tmp/print-c6.S"
if "$compiler" --run examples/blink/blink.jbo > "$tmp/out" 2>&1; then exit 1; fi
grep -q 'microcontroller target' "$tmp/out"
for bad in '.gpio .output(12)' '.gpio .output(2)' '.gpio .output(18)' '.gpio .output(3.5)' '.gpio .high(3)' '.delay(-1)' '.delay(0.1)' '.delay(9999999)' 'rapli. .delay(1).' 'fanmo rapli.' 'rapli. fanmo rapli.' 'rapli. .delay(1). fanmo rapli. .delay(2).'; do
    if "$compiler" --eval "$bad" -t esp32-c3 -S -o - > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done
for good in 0 1 2 3 6 7 10 11 14 18 19 20 21 22 23; do
    "$compiler" --eval ".gpio .output($good). .gpio .high($good)." -t esp32-c6 -S -o - > "$tmp/c6-pin.S"
    test -s "$tmp/c6-pin.S"
done
for bad in 4 5 8 9 12 13 15 16 17 24 25 30 31 -1; do
    if "$compiler" --eval ".gpio .output($bad)." -t esp32-c6 -S -o - > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done
"$compiler" -S -o - -t esp32-s3 examples/print/print.jbo > "$tmp/print-s3.S"
grep -q '0x60008000' "$tmp/print-s3.S"
grep -q '0x6001f000' "$tmp/print-s3.S"
grep -q 'extui a4, a4, 16, 10' "$tmp/print-s3.S"
grep -q 'waiti 0' "$tmp/print-s3.S"
"$compiler" -S -o - -t esp32-s3 examples/blink/blink.jbo > "$tmp/blink-s3.S"
grep -q '0x60023000' "$tmp/blink-s3.S"
grep -q '0x60004560' "$tmp/blink-s3.S"
grep -q 'j .Lrepeat' "$tmp/blink-s3.S"
"$compiler" --emit examples/cam/cam.jbo > "$tmp/cam-emit"
printf 'CAM_SCCB 4 5\nCAM_SYNC 15 13 6 7\nCAM_DATA 11 9 8 10 12 18 17 16\nCAM_INIT 10\nCAM_CAPTURE\n' > "$tmp/expected"
diff -u "$tmp/expected" "$tmp/cam-emit"
"$compiler" -S -o - -t esp32-s3 examples/cam/cam.jbo > "$tmp/cam-s3.S"
grep -q '0x600c001c' "$tmp/cam-s3.S"
grep -q '0x60041004' "$tmp/cam-s3.S"
grep -q '0x6003f048' "$tmp/cam-s3.S"
grep -q '\.Lsccb_write:' "$tmp/cam-s3.S"
grep -q '\.Lcam_capture:' "$tmp/cam-s3.S"
grep -q '\.Lov2640_qqvga:' "$tmp/cam-s3.S"
grep -q 'P5\\n160 120\\n255\\n' "$tmp/cam-s3.S"
for t in esp32-c3 esp32-c6; do
    if "$compiler" -S -o - -t "$t" examples/cam/cam.jbo > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    grep -q 'esp32-s3' "$tmp/err"
done
if "$compiler" --run examples/cam/cam.jbo > "$tmp/out" 2>&1; then exit 1; fi
grep -q 'esp32-s3' "$tmp/out"
for good in 1 2 3 18 21 38 40 42 47 48; do
    "$compiler" --eval ".gpio .output($good). .gpio .high($good)." -t esp32-s3 -S -o - > "$tmp/s3-pin.S"
    test -s "$tmp/s3-pin.S"
done
grep -q '0x60004014' "$tmp/s3-pin.S"
grep -q '0x60004030' "$tmp/s3-pin.S"
for bad in 0 19 20 22 25 26 32 33 37 43 44 45 46 49 -1; do
    if "$compiler" --eval ".gpio .output($bad)." -t esp32-s3 -S -o - > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done
for bad in '.cam .init(10).' '.cam .capture().' '.cam .sccb(4, 4).' '.cam .sccb(4, 5). .cam .sync(4, 13, 6, 7).' '.cam .sccb(4, 5). .cam .sync(15, 13, 6, 7). .cam .data(11, 9, 8, 10, 12, 18, 17, 16). .cam .init(0).' '.cam .sccb(4, 5). .cam .sync(15, 13, 6, 7). .cam .data(11, 9, 8, 10, 12, 18, 17, 16). .cam .init(25).' '.cam .reg(48, 255, 1).' '.cam .sccb(4, 5). .cam .reg(200, 0, 0).'; do
    if "$compiler" --eval "$bad" -t esp32-s3 -S -o - > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done
"$compiler" --eval ".cam .sccb(40, 39). .cam .sync(10, 13, 38, 47). .cam .data(15, 17, 18, 16, 14, 12, 11, 48). .cam .init(20). .cam .reg(48, 255, 1). .cam .capture()." -t esp32-s3 -S -o - > "$tmp/xiao-cam.S"
grep -q '0x60004030' "$tmp/xiao-cam.S"
grep -q '0x60004034' "$tmp/xiao-cam.S"

# Verify new targets and hardware built-ins.
"$compiler" --eval "led = 2. .gpio .output(led). rapli. .gpio .high(led). .delay(500). .gpio .low(led). .delay(500). fanmo rapli." -t esp32 -S -o - > "$tmp/esp32.S"
grep -q '0x3ff48000' "$tmp/esp32.S"
grep -q '0x3ff44008' "$tmp/esp32.S"
"$compiler" -S -o - -t esp32-c5 examples/blink/blink.jbo > "$tmp/c5.S"
grep -q '0x600b1c00' "$tmp/c5.S"
grep -q '0x60091000' "$tmp/c5.S"
"$compiler" -S -o - -t esp32-s3-n8r8 examples/blink/blink.jbo > "$tmp/s3-n8r8.S"
grep -q '0x60023000' "$tmp/s3-n8r8.S"
"$compiler" -S -o - -t esp32-s3-n16r8 examples/cam-ov3660/cam-ov3660.jbo > "$tmp/ov3660.S"
grep -q '\.Lsccb_write16:' "$tmp/ov3660.S"
grep -q '\.Lov3660_qqvga:' "$tmp/ov3660.S"
"$compiler" -S -o - -t esp32-c6 examples/display/display.jbo > "$tmp/disp.S"
grep -q '\.Ldisp_rect:' "$tmp/disp.S"
grep -q '\.Lspi_byte:' "$tmp/disp.S"
"$compiler" --eval '.display .i2c(6, 7). .display .init(0). .display .clear(0). .display .pixel(10, 10, 1).' -t esp32-c6 -S -o - > "$tmp/oled.S"
grep -q '\.Lssd1306_cmd:' "$tmp/oled.S"
"$compiler" -S -o - -t rp2040 examples/blink/blink.jbo > "$tmp/rp2040.S"
grep -q 'cortex-m0plus' "$tmp/rp2040.S"
grep -q '0xd0000014' "$tmp/rp2040.S"
"$compiler" -S -o - -t xiao-mg24 examples/blink/blink.jbo > "$tmp/mg24.S"
grep -q 'cortex-m33' "$tmp/mg24.S"
grep -q '0x5003c004' "$tmp/mg24.S"
"$compiler" -S -o - -t uno-r3 examples/blink/blink.jbo > "$tmp/uno-r3.S"
grep -q 'sbi 0x0a, 3' "$tmp/uno-r3.S"
grep -q 'rjmp .Lrepeat' "$tmp/uno-r3.S"
"$compiler" -S -o - -t uno-r4-wifi examples/uno-r4-matrix/uno-r4-matrix.jbo > "$tmp/uno-r4.S"
grep -q 'cortex-m4' "$tmp/uno-r4.S"
grep -q '\.Lmatrix_show:' "$tmp/uno-r4.S"
"$compiler" -S -o - -t zynq-7010 examples/sdr-ad9363/sdr-ad9363.jbo > "$tmp/zynq.S"
grep -q 'cortex-a9' "$tmp/zynq.S"
grep -q '0xe0006000' "$tmp/zynq.S"
for t in rpi-armv6 rpi-armv7 rpi-arm64; do
    "$compiler" -S -o - -t "$t" examples/print/print.jbo > "$tmp/$t.S"
    test -s "$tmp/$t.S"
done
grep -q 'armv6' "$tmp/rpi-armv6.S"
grep -q 'armv7-a' "$tmp/rpi-armv7.S"
grep -q 'adrp x0' "$tmp/rpi-arm64.S"
"$compiler" -S -o - -t heltec-lora-v4 examples/heltec-lora-v4/heltec-lora-v4.jbo > "$tmp/heltec.S"
grep -q '\.Llora_busy:' "$tmp/heltec.S"
grep -q '\.Llora_cmd2:' "$tmp/heltec.S"
grep -q '\.Ls3_oled_cmd:' "$tmp/heltec.S"
if "$compiler" -S -o - -t esp32-s3 examples/heltec-lora-v4/heltec-lora-v4.jbo > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
grep -q 'heltec-lora-v4' "$tmp/err"
"$compiler" -S -o - -t esp32-p4 examples/blink/blink.jbo > "$tmp/p4.S"
grep -q '0x50116000' "$tmp/p4.S"
grep -q '0x500e0000' "$tmp/p4.S"
"$compiler" -S -o - -t m5stack-nanoc6 examples/blink/blink.jbo > "$tmp/nanoc6.S"
grep -q '0x60091000' "$tmp/nanoc6.S"
"$compiler" -S -o - -t waveshare-s3-watch examples/blink/blink.jbo > "$tmp/watch.S"
grep -q '0x60023000' "$tmp/watch.S"
"$compiler" -S -o - -t uno-q-mpu examples/print/print.jbo > "$tmp/unoq-mpu.S"
grep -q 'adrp x0' "$tmp/unoq-mpu.S"
"$compiler" -S -o - -t uno-q-mcu examples/blink/blink.jbo > "$tmp/unoq-mcu.S"
grep -q 'cortex-m33' "$tmp/unoq-mcu.S"
grep -q '0x42020018' "$tmp/unoq-mcu.S"
"$compiler" -S -o - -t microbit-wukong examples/wukong/wukong.jbo > "$tmp/wukong.S"
grep -q '\.Lwukong_cmd:' "$tmp/wukong.S"
grep -q '0x40003000' "$tmp/wukong.S"
if "$compiler" -S -o - -t uno-r3 examples/wukong/wukong.jbo > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
grep -q 'microbit-wukong' "$tmp/err"
"$compiler" --eval "led = 2. .gpio .output(led). rapli. .gpio .high(led). .delay(500). .gpio .low(led). .delay(500). fanmo rapli." -t esp8266 -S -o - > "$tmp/esp8266.S"
grep -q '0x60000900' "$tmp/esp8266.S"
grep -q '0x60000304' "$tmp/esp8266.S"
"$compiler" --eval ".lora .spi(43, 44, 45, 42, 38, 46, 47). .lora .init(915). .lora .tx(131, 0)." -t rak4631 -S -o - > "$tmp/rak4631.S"
grep -q '\.Lrak_lora_cmd2:' "$tmp/rak4631.S"
grep -q '0x40003000' "$tmp/rak4631.S"
"$compiler" --eval ".display .spi(10, 11, 12, 13, 14). .display .init(3). .display .clear(0)." -t waveshare-s3-epaper -S -o - > "$tmp/epaper.S"
grep -q '0x60004024' "$tmp/epaper.S"
grep -q '\.Ldelay_us:' "$tmp/epaper.S"
"$compiler" --eval ".display .spi(4, 5, 6, 7, 10). .display .init(3). .display .clear(0)." -t xteink-x3 -S -o - > "$tmp/xteink.S"
grep -q '0x60004000' "$tmp/xteink.S"
"$compiler" --eval "led = 10. .gpio .output(led). rapli. .gpio .high(led). .delay(250). .gpio .low(led). .delay(250). fanmo rapli." -t nrf54l15-dk -S -o - > "$tmp/nrf54.S"
grep -q 'cortex-m33' "$tmp/nrf54.S"
grep -q '0x500d8208' "$tmp/nrf54.S"
"$compiler" --eval ".display .spi(10, 11, 12, 13, 14). .display .init(4). .display .clear(0)." -t klayers-s3-349 -S -o - > "$tmp/klayers.S"
grep -q '0x60004024' "$tmp/klayers.S"
grep -q '\.Ldelay_us:' "$tmp/klayers.S"
"$compiler" -S -o - -t rp2350-geek examples/blink/blink.jbo > "$tmp/rp2350.S"
grep -q 'cortex-m33' "$tmp/rp2350.S"
grep -q '0x4002801c' "$tmp/rp2350.S"
"$compiler" -S -o - -t nano-esp32 examples/blink/blink.jbo > "$tmp/nano.S"
grep -q '0x60023000' "$tmp/nano.S"
"$compiler" --eval "led = 13. .gpio .output(led). rapli. .gpio .high(led). .delay(500). .gpio .low(led). .delay(500). fanmo rapli." -t teensy41 -S -o - > "$tmp/teensy41.S"
grep -q 'cortex-m7' "$tmp/teensy41.S"
grep -q '0x401bc084' "$tmp/teensy41.S"
"$compiler" -S -o - -t thinknode-m2 examples/heltec-lora-v4/heltec-lora-v4.jbo > "$tmp/thinknode.S"
grep -q '\.Llora_cmd2:' "$tmp/thinknode.S"
grep -q '\.Ls3_oled_cmd:' "$tmp/thinknode.S"
"$compiler" -S -o - -t esp32-c6-watch examples/blink/blink.jbo > "$tmp/c6watch.S"
grep -q '0x60091000' "$tmp/c6watch.S"
"$compiler" --eval "led = 2. .gpio .output(led). .gpio .high(led)." -t esp32-st7789-19 -S -o - > "$tmp/st19.S"
grep -q '0x3ff48000' "$tmp/st19.S"
"$compiler" -S -o - -t esp32-s3-eth-poe examples/cam/cam.jbo > "$tmp/ethpoe.S"
grep -q '\.Lcam_capture:' "$tmp/ethpoe.S"
"$compiler" -S -o - -t esp32-d1-mini examples/microsd/microsd.jbo > "$tmp/d1mini.S"
grep -q '0x3ff48000' "$tmp/d1mini.S"
grep -q 'j .Lrepeat' "$tmp/d1mini.S"
"$compiler" -S -o - -t rp2350b-plus-w examples/blink/blink.jbo > "$tmp/rp2350bw.S"
grep -q 'cortex-m33' "$tmp/rp2350bw.S"
grep -q '0x4002801c' "$tmp/rp2350bw.S"
"$compiler" --eval "led = 10. .gpio .output(led). rapli. .gpio .high(led). .delay(250). .gpio .low(led). .delay(250). fanmo rapli." -t an54lq-db-15 -S -o - > "$tmp/an54lq.S"
grep -q 'cortex-m33' "$tmp/an54lq.S"
grep -q '0x500d8208' "$tmp/an54lq.S"
"$compiler" --eval "led = 2. .gpio .output(led). rapli. .gpio .high(led). .delay(500). .gpio .low(led). .delay(500). fanmo rapli." -t esp8266-nodemcu -S -o - > "$tmp/nodemcu.S"
grep -q '0x60000900' "$tmp/nodemcu.S"
grep -q '0x60000304' "$tmp/nodemcu.S"
"$compiler" -S -o - -t esp32-devkitc-32 examples/t-radar/t-radar.jbo > "$tmp/tradar.S"
grep -q '0x3ff48000' "$tmp/tradar.S"
grep -q 'j .Lrepeat' "$tmp/tradar.S"
"$compiler" --eval "led = 2. .gpio .output(led). rapli. .gpio .high(led). .delay(500). .gpio .low(led). .delay(500). fanmo rapli." -t esp8266-d1-mini -S -o - > "$tmp/esp8266d1.S"
grep -q '0x60000900' "$tmp/esp8266d1.S"
grep -q '0x60000304' "$tmp/esp8266d1.S"
"$compiler" --eval "led = 10. .gpio .output(led). rapli. .gpio .high(led). .delay(250). .gpio .low(led). .delay(250). fanmo rapli." -t an54lq-uat -S -o - > "$tmp/an54lquat.S"
grep -q 'cortex-m33' "$tmp/an54lquat.S"
grep -q '0x500d8208' "$tmp/an54lquat.S"
"$compiler" -S -o - -t rp2350-matrix examples/blink/blink.jbo > "$tmp/rp2350mat.S"
grep -q 'cortex-m33' "$tmp/rp2350mat.S"
grep -q '0x4002801c' "$tmp/rp2350mat.S"
"$compiler" -S -o - -t m5sticks3 examples/blink/blink.jbo > "$tmp/m5sticks3.S"
grep -q '0x60023000' "$tmp/m5sticks3.S"
"$compiler" --eval "led = 2. .gpio .output(led). .gpio .high(led)." -t esp32-2432s028r -S -o - > "$tmp/cyd.S"
grep -q '0x3ff48000' "$tmp/cyd.S"
"$compiler" -S -o - -t klayers-p4-eth examples/blink/blink.jbo > "$tmp/klayersp4.S"
grep -q '0x50116000' "$tmp/klayersp4.S"
grep -q '0x500e0000' "$tmp/klayersp4.S"
"$compiler" -S -o - -t teensy2pp examples/blink/blink.jbo > "$tmp/teensy2pp.S"
grep -q 'sbi 0x0a, 3' "$tmp/teensy2pp.S"
grep -q 'rjmp .Lrepeat' "$tmp/teensy2pp.S"
"$compiler" -S -o - -t artemis-atp examples/blink/blink.jbo > "$tmp/artemis.S"
grep -q 'cortex-m4' "$tmp/artemis.S"
"$compiler" -S -o - -t adf4351-rf examples/blink/blink.jbo > "$tmp/adf4351.S"
grep -q 'cortex-m33' "$tmp/adf4351.S"
"$compiler" -S -o - -t esp32-s3-cam-ov3660 examples/cam-ov3660/cam-ov3660.jbo > "$tmp/s3cam3660.S"
grep -q '\.Lsccb_write16:' "$tmp/s3cam3660.S"
grep -q '\.Lov3660_qqvga:' "$tmp/s3cam3660.S"
"$compiler" -S -o - -t nucleo-l010rb examples/blink/blink.jbo > "$tmp/nucleo.S"
grep -q 'cortex-m33' "$tmp/nucleo.S"
"$compiler" -S -o - -t esp32-p4-nano examples/blink/blink.jbo > "$tmp/p4nano.S"
grep -q '0x50116000' "$tmp/p4nano.S"
grep -q '0x500e0000' "$tmp/p4nano.S"
"$compiler" -S -o - -t sensecap-m4-square examples/print/print.jbo > "$tmp/sensecap.S"
grep -q '^_start:' "$tmp/sensecap.S"
grep -q 'syscall' "$tmp/sensecap.S"
"$compiler" -S -o - -t xiao-samd21 examples/blink/blink.jbo > "$tmp/samd21.S"
grep -q 'cortex-m4' "$tmp/samd21.S"
for t in sensecap-multi linkstar-h68k-v2 recomputer-j4012 recomputer-j4012-super freebsd-arm64 openbsd-arm64 netbsd-arm64; do
    "$compiler" -S -o - -t "$t" examples/print/print.jbo > "$tmp/$t.S"
    grep -q 'adrp x0' "$tmp/$t.S"
done
for t in freebsd-x64 openbsd-x64 netbsd-x64; do
    "$compiler" -S -o - -t "$t" examples/print/print.jbo > "$tmp/$t.S"
    grep -q 'leaq Loutput' "$tmp/$t.S"
done
"$compiler" -S -o - -t linux-ppc64le examples/print/print.jbo > "$tmp/ppc64le.S"
grep -q 'bl puts' "$tmp/ppc64le.S"
"$compiler" -S -o - -t linux-sparc64 examples/print/print.jbo > "$tmp/sparc64.S"
grep -q 'call puts' "$tmp/sparc64.S"
"$compiler" -S -o - -t cuda-ptx examples/print/print.jbo > "$tmp/cuda.ptx"
grep -q '\.version 7\.0' "$tmp/cuda.ptx"
grep -q 'vprintf' "$tmp/cuda.ptx"
"$compiler" -S -o - -t android-arm64 examples/print/print.jbo > "$tmp/a-arm64.S"
grep -q 'adrp x0' "$tmp/a-arm64.S"
"$compiler" -S -o - -t android-armv7 examples/print/print.jbo > "$tmp/a-armv7.S"
grep -q 'armv7-a' "$tmp/a-armv7.S"
"$compiler" -S -o - -t android-x64 examples/print/print.jbo > "$tmp/a-x64.S"
grep -q 'leaq Loutput' "$tmp/a-x64.S"
"$compiler" -S -o - -t android-x86 examples/print/print.jbo > "$tmp/a-x86.S"
grep -q 'pushl \$Loutput' "$tmp/a-x86.S"

# Conditionals: ganai (if) ... gi (then) ... fanmo ganai (end if)
printf "x is greater than five\n20\n" > "$tmp/expected"
"$compiler" --run examples/if/if.jbo > "$tmp/if-out"
diff -u "$tmp/expected" "$tmp/if-out"
"$compiler" --run --eval "ganai true gi 42. fanmo ganai." | grep -qx '42'
"$compiler" --run --eval "ganai false gi 42. fanmo ganai." | test ! -s /dev/stdin
"$compiler" --run --eval "a = 3. ganai a == 3 gi ganai a > 1 gi 7. fanmo ganai. fanmo ganai." | grep -qx '7'
"$compiler" --run --eval "ganai 0 gi ganai 1 gi 99. fanmo ganai. 88. fanmo ganai. 11." | grep -qx '11'
"$compiler" --run --eval "ganai 1 gi 5 fanmo ganai" | grep -qx '5'
for bad in 'ganai true' 'ganai gi 1. fanmo ganai.' 'fanmo ganai.' 'ganai true gi 1.' 'ganai x = 1 gi 1. fanmo ganai.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# While loops: cabna (while) ... gasnu (do) ... fanmo cabna (end while)
printf "1\n2\n3\n4\n5\n15\n" > "$tmp/expected"
"$compiler" --run examples/while/while.jbo > "$tmp/while-out"
diff -u "$tmp/expected" "$tmp/while-out"
"$compiler" --run --eval "i = 0. cabna i < 3 gasnu i. i += 1. fanmo cabna." > "$tmp/w1"
printf "0\n1\n2\n" | diff -u - "$tmp/w1"
"$compiler" --run --eval "cabna false gasnu 99. fanmo cabna. 7." | grep -qx '7'
"$compiler" --run --eval "i = 0. cabna i < 4 gasnu ganai i % 2 == 0 gi i. fanmo ganai. i += 1. fanmo cabna." > "$tmp/w2"
printf "0\n2\n" | diff -u - "$tmp/w2"
"$compiler" --run --eval "a = 0. c = 0. cabna a < 2 gasnu b = 0. cabna b < 2 gasnu c += 1. b += 1. fanmo cabna. a += 1. fanmo cabna. c." | grep -qx '4'
for bad in 'cabna true' 'cabna gasnu 1. fanmo cabna.' 'fanmo cabna.' 'cabna true gasnu 1.' 'cabna true gasnu 1. fanmo cabna.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# For loops: ro (for) init; cond; step gasnu (do) ... fanmo ro (end for)
printf "1\n2\n3\n4\n5\n15\n" > "$tmp/expected"
"$compiler" --run examples/for/for.jbo > "$tmp/for-out"
diff -u "$tmp/expected" "$tmp/for-out"
"$compiler" --run --eval "ro i; i < 3; i += 1 gasnu i. fanmo ro." > "$tmp/f1"
printf "0\n1\n2\n" | diff -u - "$tmp/f1"
"$compiler" --run --eval "sum = 0. ro r = 0; r < 2; r += 1 gasnu ro c = 0; c < 3; c += 1 gasnu sum += 1. fanmo ro. fanmo ro. sum." | grep -qx '6'
"$compiler" --run --eval "ganai false gi ro i = 0; i < 5; i += 1 gasnu i. fanmo ro. fanmo ganai. 42." | grep -qx '42'
for bad in 'ro i = 0; i < 3 gasnu 1. fanmo ro.' 'ro ; i < 3; i += 1 gasnu 1. fanmo ro.' 'ro i = 0; i < 3; i += 1 gasnu 1.' 'fanmo ro.' 'ro i = 0; i < 3; i += 1 gasnu 1. fanmo cabna.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# Do-while loops: gasnu (do) ... cabna (while) cond ... fanmo gasnu (end do)
printf "1\n2\n3\n99\n" > "$tmp/expected"
"$compiler" --run examples/do-while/do-while.jbo > "$tmp/dw-out"
diff -u "$tmp/expected" "$tmp/dw-out"
"$compiler" --run --eval "x = 10. gasnu x. cabna x < 5. fanmo gasnu." | grep -qx '10'
"$compiler" --run --eval "ganai false gi gasnu 99. cabna true. fanmo gasnu. fanmo ganai. 7." | grep -qx '7'
for bad in 'gasnu 1. fanmo gasnu.' 'fanmo gasnu.' 'gasnu 1. cabna false.' 'gasnu 1. cabna false. fanmo cabna.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# Arrays: cnino liste <name> [vasru n] <type>
printf "12\nhello world\nlojban array\n70\ntrue\n" > "$tmp/expected"
"$compiler" --run examples/array/array.jbo > "$tmp/arr-out"
diff -u "$tmp/expected" "$tmp/arr-out"
"$compiler" --run --eval "cnino liste empty namcu. klani empty." | grep -qx '0'
"$compiler" --run --eval "cnino liste s vasru 2 lerfu. s[0]." > "$tmp/arr-empty"
printf "\n" | diff -u - "$tmp/arr-empty"
"$compiler" --run --eval "cnino liste b vasru 2 jetnu. b[0] = -1. b[1] = 5. b[0]. b[1]." > "$tmp/arr-bool"
printf "false\ntrue\n" | diff -u - "$tmp/arr-bool"
"$compiler" --run --eval "cnino liste f vasru 3 * 4 strings. klani f." | grep -qx '12'
for bad in \
    'cnino liste a vasru -1 namcu.' \
    'cnino liste a vasru 2 bogus.' \
    'cnino liste a vasru 2 namcu. cnino liste a vasru 2 namcu.' \
    'cnino liste a vasru 2 namcu. a[2] = 1.' \
    'cnino liste a vasru 2 namcu. a[0] = lu hi li'\''u.' \
    'cnino liste a vasru 2 lerfu. a[0] = 42.' \
    'cnino liste a vasru 2 namcu. a[0] = true.' \
    'cnino liste a namcu. a[0] = 1.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# Heterogeneous dynamic lists: cnino porsi <name>
printf "5\nmixed list\n42\ntrue\n3.5\ntrue\n45.5\n" > "$tmp/expected"
"$compiler" --run examples/list/list.jbo > "$tmp/list-out"
diff -u "$tmp/expected" "$tmp/list-out"
"$compiler" --run --eval "cnino porsi empty. klani empty." | grep -qx '0'
"$compiler" --run --eval "cnino porsi p. p[3] = 7. klani p. p[0]. p[3]." > "$tmp/list-grow"
printf "4\n\n7\n" | diff -u - "$tmp/list-grow"
for bad in \
    'cnino porsi p. cnino porsi p.' \
    'cnino porsi p. p[-1] = 1.' \
    'cnino liste a vasru 2 namcu. jmina a 1.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# Heterogeneous maps: cnino mapti <name> (any-type key & value)
printf "5\njbocc\nanswer\n100\ntrue\ncoi ro do\n123\n" > "$tmp/expected"
"$compiler" --run examples/map/map.jbo > "$tmp/map-out"
diff -u "$tmp/expected" "$tmp/map-out"
"$compiler" --run --eval 'cnino mapti m. m[1] = "one". m[true] = "yes". m["1"] = "str". klani m. m[1]. m[true]. m["1"].' > "$tmp/map-keys"
printf "3\none\nyes\nstr\n" | diff -u - "$tmp/map-keys"
"$compiler" --run --eval 'cnino mapti m. m["k"] = 1. m["k"] = 2. klani m. m["k"].' > "$tmp/map-upd"
printf "1\n2\n" | diff -u - "$tmp/map-upd"
for bad in \
    'cnino mapti m. cnino mapti m.' \
    'cnino mapti m extra.' \
    'cnino mapti m. jmina m 1.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done

# Structs: stura .dotted .name [vasru .t1, .t2] ... fanmo stura + operator overloading
printf "5\n7\n9\n-1\n-2\n-3\ntrue\nfalse\n32\n" > "$tmp/expected"
"$compiler" --run examples/struct/struct.jbo > "$tmp/struct-out"
diff -u "$tmp/expected" "$tmp/struct-out"
"$compiler" --run --eval "stura .pair ckaji .a klesi du u8. ckaji .b klesi du u8. fanmo stura. cnino .pair p1. cnino .pair p2. p1.a = 1. p2.a = 2. p1.a + p2.a." | grep -qx '3'
"$compiler" --run --eval "stura .flag ckaji .ok klesi du jetnu. fanmo stura. cnino .flag f. f.ok = 5. ganai f.ok gi 42. fanmo ganai." | grep -qx '42'
# Single template struct
"$compiler" --run --eval "stura .a ckaji .x klesi du i32. fanmo stura. stura .b vasru .a ckaji .y klesi du i32. fanmo stura. cnino .b i. i.x = 10. i.y = 20. i.x + i.y." | grep -qx '30'
# Multiple template structs + transitive template
"$compiler" --run --eval "stura .a ckaji .x klesi du i32. fanmo stura. stura .b ckaji .y klesi du i32. fanmo stura. stura .c vasru .a, .b ckaji .z klesi du i32. fanmo stura. cnino .c i. i.x = 1. i.y = 2. i.z = 3. i.x + i.y + i.z." | grep -qx '6'
for bad in \
    'stura point ckaji .x klesi du i32. fanmo stura.' \
    'stura .p ckaji .x klesi du i32.' \
    'fanmo stura.' \
    'stura .p ckaji .x klesi du bogus. fanmo stura.' \
    'stura .p ckaji .x klesi du i32. ckaji .x klesi du i32. fanmo stura.' \
    'stura .p vasru .missing ckaji .x klesi du i32. fanmo stura.' \
    'stura .a ckaji .x klesi du i32. fanmo stura. stura .b ckaji .x klesi du i32. fanmo stura. stura .c vasru .a, .b fanmo stura.' \
    'stura .p ckaji .x klesi du u8. fanmo stura. cnino .p a. a.x = 300.' \
    'stura .p ckaji .x klesi du i32. fanmo stura. cnino .p a. a.y = 1.' \
    'stura .p ckaji .x klesi du i32. fanmo stura. cnino .p a. a.x = "hi".' \
    'stura .legacy x: i32. fanmo stura.' \
    'cnino .missing a.'; do
    if "$compiler" --eval "$bad" --run > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done
