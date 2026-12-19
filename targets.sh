set -eu
compiler=$1
clang=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for pair in esp32-c3:riscv32-unknown-elf linux-riscv:riscv64-linux-gnu linux-x64:x86_64-linux-gnu linux-arm64:aarch64-linux-gnu macos-x64:x86_64-apple-darwin macos-arm64:arm64-apple-darwin windows-x64:x86_64-pc-windows-msvc windows-arm64:aarch64-pc-windows-msvc; do
    target=${pair%:*}
    for file in *.jbo; do
        if [ "$file" = blink.jbo ] && [ "$target" != esp32-c3 ]; then continue; fi
        "$compiler" -S -o - --target "$target" "$file" > "$tmp/p.S"
        set --
        if [ "$target" = esp32-c3 ]; then set -- -march=rv32imc -mabi=ilp32; fi
        if [ "$target" = linux-riscv ]; then set -- -march=rv64gc -mabi=lp64d; fi
        "$clang" -target "${pair#*:}" "$@" -c "$tmp/p.S" -o "$tmp/p.o"
    done
    JBOCC_CLANG="$clang" "$compiler" --target "$target" -c scope.jbo -o "$tmp/driver.o"
    test -s "$tmp/driver.o"
    echo "$target passed"
done
