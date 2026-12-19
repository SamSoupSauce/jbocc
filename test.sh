set -eu
compiler=${1:-./build/jbocc}
check() {
    mode=--run
    if [ "${3:-}" = --emit ]; then mode=; fi
    actual=$(printf '%s\n' "$1" | "$compiler" $mode ${3:-} -)
    [ "$actual" = "$2" ] || { echo "Expected $2, got $actual"; exit 1; }
}
check "$(cat example.jbo)" 'yes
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
run_asm logic.jbo "$tmp/expected"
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
run_asm natural.jbo "$tmp/expected"
"$compiler" --run natural.jbo > "$tmp/result"
diff -u "$tmp/expected" "$tmp/result"
check "mi ja'a je'a prami do .i ma se prami mi" 'ma = do'
for word in te ve xe "na'e" "no'e" "to'e"; do
    if echo "mi $word prami do" | "$compiler" - --asm 2>"$tmp/error"; then exit 1; fi
    grep -Eq 'binary|scalar' "$tmp/error"
done
if echo 'mi klama do' | "$compiler" - 2>"$tmp/error"; then exit 1; fi
grep -q catalog "$tmp/error"
echo 'Natural syntax and vocabulary checks passed'
for mode in '' -e --english; do
    if [ -n "$mode" ]; then echo 'I eat this.'; else echo 'mi citka ti'; fi > "$tmp/expected"
    "$compiler" --run $mode print.jbo > "$tmp/result"
    diff -u "$tmp/expected" "$tmp/result"
    "$compiler" --asm -o - $mode print.jbo > "$tmp/program.S"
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
for args in '--c' '--bogus' '--emit --asm' 'print.jbo print.jbo'; do
    if "$compiler" $args > "$tmp/out" 2>&1; then exit 1; fi
done
for example in example natural scope; do
    "$compiler" --run "$example.jbo" > "$tmp/expected"
    run_asm "$example.jbo" "$tmp/expected"
    grep -q '^_start:' "$tmp/program.S"
    grep -q 'syscall' "$tmp/program.S"
    if grep -Eq '#include|puts@|call ' "$tmp/program.S"; then exit 1; fi
done
"$compiler" -S -o - scope.jbo > "$tmp/short.S"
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
"$compiler" --asm -o - logic.jbo > "$tmp/program.S"
minimal_case 'ma prami do' 'unknown\n' 'facts|stdbool'
minimal_case 'ma prami do .i ti prami do .i mi prami do .i do se prami mi .i ma prami do .i mi prami ma' 'unknown\nma = mi, ti\nma = do\n' 'terms|find'
if grep -Eq "fact_|stdbool" "$tmp/program.S"; then exit 1; fi
minimal_case 'xu mi prami do .i mi prami do .i xu do se prami mi' 'unknown\nyes\n' 'terms|find'
printf 'ma = ti, ta, tu\nma = ti, ta\nma = ti\n' > "$tmp/expected"
run_asm scope.jbo "$tmp/expected"
if grep -Eq 'fact|stdbool|= false' "$tmp/program.S"; then exit 1; fi
"$compiler" --run scope.jbo > "$tmp/result"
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
"$compiler" -S -o - --target linux-x64 -e print.jbo > "$tmp/file"
diff -u "$tmp/file" "$tmp/inline"
"$compiler" --list-targets > "$tmp/targets"
test "$(wc -l < "$tmp/targets")" -eq 8
while read -r target; do
    "$compiler" -S -o - --target="$target" --eval "$(cat scope.jbo)" > "$tmp/inline"
    "$compiler" -S -o - -t "$target" scope.jbo > "$tmp/file"
    diff -u "$tmp/file" "$tmp/inline"
done < "$tmp/targets"
"$compiler" --run --eval 'test je true false' | grep -qx false
"$compiler" --wasm "$tmp/new.wasm" --eval "$(cat logic.jbo)"
"$compiler" --wasm "$tmp/old.wasm" logic.jbo
cmp "$tmp/old.wasm" "$tmp/new.wasm"
for args in '--eval foo print.jbo' '--target bad print.jbo' '--run --target linux-x64 print.jbo' '--run --asm print.jbo'; do
    if "$compiler" $args > "$tmp/out" 2>&1; then exit 1; fi
done
driver=$(realpath "$compiler")
cp scope.jbo "$tmp/demo.jbo"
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
"$compiler" --emit blink.jbo > "$tmp/blink"
printf 'GPIO_OUTPUT 3\nLOOP\nGPIO_HIGH 3\nDELAY_MS 500\nGPIO_LOW 3\nDELAY_MS 500\nEND_LOOP\n' > "$tmp/expected"
diff -u "$tmp/expected" "$tmp/blink"
"$compiler" -S -o - -t esp32-c3 blink.jbo > "$tmp/blink.S"
grep -q 'j .Lrepeat' "$tmp/blink.S"
if "$compiler" --run blink.jbo > "$tmp/out" 2>&1; then exit 1; fi
grep -q 'esp32-c3' "$tmp/out"
for bad in '.gpio .output(12)' '.gpio .output(3.5)' '.gpio .high(3)' '.delay(-1)' '.delay(0.1)' '.delay(9999999)' 'rapli. .delay(1).' 'fanmo rapli.' 'rapli. fanmo rapli.' 'rapli. .delay(1). fanmo rapli. .delay(2).'; do
    if "$compiler" --eval "$bad" -t esp32-c3 -S -o - > "$tmp/out" 2>"$tmp/err"; then exit 1; fi
    test ! -s "$tmp/out"
done
