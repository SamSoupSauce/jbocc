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
    "$compiler" --asm "$1" > "$tmp/program.S"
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
    "$compiler" --asm $mode print.jbo > "$tmp/program.S"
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
"$compiler" -S scope.jbo > "$tmp/short.S"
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
"$compiler" --asm logic.jbo > "$tmp/program.S"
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
"$compiler" --eval "mi cusku lu mi citka ti li'u" -e > "$tmp/inline"
"$compiler" --target linux-x64 -e print.jbo > "$tmp/file"
diff -u "$tmp/file" "$tmp/inline"
"$compiler" --list-targets > "$tmp/targets"
test "$(wc -l < "$tmp/targets")" -eq 7
while read -r target; do
    "$compiler" --target="$target" --eval "$(cat scope.jbo)" > "$tmp/inline"
    "$compiler" -S -t "$target" scope.jbo > "$tmp/file"
    diff -u "$tmp/file" "$tmp/inline"
done < "$tmp/targets"
"$compiler" --run --eval 'test je true false' | grep -qx false
"$compiler" --wasm "$tmp/new.wasm" --eval "$(cat logic.jbo)"
"$compiler" --wasm "$tmp/old.wasm" logic.jbo
cmp "$tmp/old.wasm" "$tmp/new.wasm"
for args in '--eval foo print.jbo' '--target bad print.jbo' '--run --target linux-x64 print.jbo' '--run --asm print.jbo'; do
    if "$compiler" $args > "$tmp/out" 2>&1; then exit 1; fi
done
