#!/bin/sh
set -eu

JBOCC="$1"
TESTLIB="$2"
TMPDIR_TEST=$(mktemp -d)
trap 'rm -rf "$TMPDIR_TEST"' EXIT

cat > "$TMPDIR_TEST/ffi_e2e.jbo" <<EOF
cpacu_sorcu t "$TESTLIB".
bartu_fancu t test_add_i32 i32 i32 -> i32.
bartu_fancu t test_mul_f64 f64 f64 -> f64.
bartu_fancu t test_strlen str -> u64.
bartu_fancu t test_greeting -> str.
bartu_fancu t test_get_opaque i32 -> ptr.
bartu_fancu t test_get_size ptr ptr ptr -> void.
bartu_fancu t test_MixedCase i32 -> i32.
bartu_fancu t test_check_ptr_same ptr ptr -> i32.
bartu_fancu t test_sum_f32_buf ptr i32 -> f32.

# i32, f64, str, mixed-case calls and assignments
sum = test_add_i32(19, 23).
sum.
prod = test_mul_f64(3.5, 4.0).
prod.
msg = test_greeting().
msg.
mixed = test_MixedCase(7).
mixed.

# String literals containing periods (GLSL shader source, punctuation)
cusku "jbogl triangle loaded with 54 live FFI bindings.".
slen = test_strlen("gl_Position = vec4(aPos, 1.0);").
slen.

# null literal and opaque 64-bit pointer round-trip
np = test_get_opaque(0).
np == null.
op = test_get_opaque(1).
op != null.
same_ptr = test_check_ptr_same(op, op).
same_ptr.
diff_ptr = test_check_ptr_same(op, null).
diff_ptr.

# Raw i32 out-param buffer helpers
wb = ffi_alloc(4).
hb = ffi_alloc(4).
test_get_size(op, wb, hb).
w = ffi_read_i32(wb, 0).
h = ffi_read_i32(hb, 0).
w.
h.
ffi_free(wb).
ffi_free(hb).

# Raw f32 buffer helper passed to C
fb = ffi_alloc(12).
ffi_write_f32(fb, 0, 1.5).
ffi_write_f32(fb, 4, 2.5).
ffi_write_f32(fb, 8, 3.0).
fsum = test_sum_f32_buf(fb, 3).
fsum.
ffi_free(fb).

# FFI call inside cabna loop condition
acc = 0.
cabna test_add_i32(acc, 0) < 3 gasnu
    acc = test_add_i32(acc, 1).
fanmo cabna.
acc.
EOF

OUT=$("$JBOCC" --run "$TMPDIR_TEST/ffi_e2e.jbo")
EXPECTED="42
14
hello-from-c-ffi
22
jbogl triangle loaded with 54 live FFI bindings.
30
true
true
1
0
800
600
7
3"

if [ "$OUT" != "$EXPECTED" ]; then
    echo "FAIL: unexpected output from ffi_e2e.jbo"
    echo "--- EXPECTED ---"
    printf '%s\n' "$EXPECTED"
    echo "--- ACTUAL ---"
    printf '%s\n' "$OUT"
    exit 1
fi

# Verify `jbocc run <script-output>` invokes --run on files (with jbo_deps)
mkdir -p "$TMPDIR_TEST/pkg"
cat > "$TMPDIR_TEST/pkg/lib.jbo" <<'EOF'
lib_val = 40.
EOF
cat > "$TMPDIR_TEST/pkg/main.jbo" <<'EOF'
lib_val + 2.
EOF
cat > "$TMPDIR_TEST/pkg/jbo.package.json" <<'EOF'
{
  "name": "script-runner-test",
  "author": "test@example.com",
  "version": "0.1.0",
  "outputs": [
    {
      "name": "mylib",
      "type": "library",
      "sources": ["lib.jbo"]
    },
    {
      "name": "run-me",
      "type": "script",
      "jbo_deps": ["mylib"],
      "sources": ["main.jbo"]
    }
  ]
}
EOF

RUN_OUT=$("$JBOCC" run run-me --manifest "$TMPDIR_TEST/pkg/jbo.package.json")
if ! printf '%s\n' "$RUN_OUT" | grep -qx "42"; then
    echo "FAIL: jbocc run run-me did not output 42"
    printf '%s\n' "$RUN_OUT"
    exit 1
fi

# Single-source script output test
cat > "$TMPDIR_TEST/pkg/single.jbo" <<'EOF'
cusku "single script ok.".
EOF
cat > "$TMPDIR_TEST/pkg/single.package.json" <<'EOF'
{
  "name": "single-script-test",
  "author": "test@example.com",
  "version": "0.1.0",
  "outputs": [
    {
      "name": "solo",
      "type": "script",
      "sources": ["single.jbo"]
    }
  ]
}
EOF

SOLO_OUT=$("$JBOCC" run solo --manifest "$TMPDIR_TEST/pkg/single.package.json")
if ! printf '%s\n' "$SOLO_OUT" | grep -qx "single script ok."; then
    echo "FAIL: jbocc run solo did not output expected line"
    printf '%s\n' "$SOLO_OUT"
    exit 1
fi

# Verify string escape unescaping (cusku "a\nb")
ESC_OUT=$(printf 'cusku "a\\nb".\n' | "$JBOCC" --run -)
ESC_EXPECTED="a
b"
if [ "$ESC_OUT" != "$ESC_EXPECTED" ]; then
    echo "FAIL: escape unescaping failed"
    printf 'Expected:\n%s\nActual:\n%s\n' "$ESC_EXPECTED" "$ESC_OUT"
    exit 1
fi

# Verify cabna loop exceeds 100k iterations when FFI context is active
cat > "$TMPDIR_TEST/loop_nolimit.jbo" <<EOF
cpacu_sorcu t "$TESTLIB".
i = 0.
cabna i < 100005 gasnu
    i = i + 1.
fanmo cabna.
i.
EOF
LOOP_OUT=$("$JBOCC" --run "$TMPDIR_TEST/loop_nolimit.jbo")
if [ "$LOOP_OUT" != "100005" ]; then
    echo "FAIL: FFI loop limit check expected 100005, got '$LOOP_OUT'"
    exit 1
fi

echo "ffi_jbo_e2e PASSED"
