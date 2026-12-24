#!/bin/sh
set -e
JBO="$1"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
S="$ROOT/stdlib"
T="$ROOT/tests/stdlib/codecs"

run_codec() {
    op="$1"; fix="$2"; shift 2
    out=$(cat "$@" "$T/$fix.jbo" "$op" "$T/check.jbo" "$op" "$T/roundtrip.jbo" "$op" "$T/result.jbo" | "$JBO" --run --no-loop-limit -)
    last=$(printf '%s\n' "$out" | tail -n 1)
    if [ "$last" != "true" ]; then
        echo "FAIL: $fix -> $last" >&2
        exit 1
    fi
}

run_codec "$S/base64/codec.jbo" base64 "$S/bytes/buffers.jbo" "$S/base64/alphabet.jbo"
run_codec "$S/bytes/transform.jbo" json "$S/bytes/buffers.jbo" "$S/bytes/rules.jbo" "$S/json/string.jbo"
run_codec "$S/bytes/transform.jbo" yaml "$S/bytes/buffers.jbo" "$S/bytes/rules.jbo" "$S/yaml/string.jbo"
run_codec "$S/bytes/transform.jbo" css "$S/bytes/buffers.jbo" "$S/bytes/rules.jbo" "$S/css/string.jbo"
run_codec "$S/bytes/transform.jbo" html "$S/bytes/buffers.jbo" "$S/bytes/rules.jbo" "$S/bytes/entities.jbo" "$S/html/text.jbo"
run_codec "$S/bytes/transform.jbo" xml "$S/bytes/buffers.jbo" "$S/bytes/rules.jbo" "$S/bytes/entities.jbo" "$S/xml/text.jbo"
run_codec "$S/bytes/transform.jbo" csv "$S/bytes/buffers.jbo" "$S/bytes/rules.jbo" "$S/csv/field.jbo"

out=$(cat "$S/bytes/buffers.jbo" "$S/csv/columns.jbo" "$T/record.jbo" "$S/csv/record.jbo" "$T/fields.jbo" "$S/csv/record.jbo" "$T/result.jbo" | "$JBO" --run --no-loop-limit -)
last=$(printf '%s\n' "$out" | tail -n 1)
if [ "$last" != "true" ]; then
    echo "FAIL: csv record -> $last" >&2
    exit 1
fi

echo "All 8 stdlib codec tests passed."
