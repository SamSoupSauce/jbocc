#!/usr/bin/env bash
# Build jbocc itself to WebAssembly (jbocc.js + jbocc.wasm) for the live docs playground.
# Requires Emscripten (emcc) on PATH.

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="${1:-$REPO_ROOT/docs/assets}"

if ! command -v emcc >/dev/null 2>&1; then
  echo "Error: emcc (Emscripten) not found on PATH." >&2
  echo "Install emsdk or run this inside GitHub Actions (mymindstorm/setup-emsdk)." >&2
  exit 1
fi

mkdir -p "$OUT_DIR"

SRC_FILES=(
  "$REPO_ROOT/vendor/argparse/argparse.c"
  "$REPO_ROOT/src/main.c"
  "$REPO_ROOT/src/source.c"
  "$REPO_ROOT/src/driver.c"
  "$REPO_ROOT/src/arithmetic.c"
  "$REPO_ROOT/src/array.c"
  "$REPO_ROOT/src/arena.c"
  "$REPO_ROOT/src/mempool.c"
  "$REPO_ROOT/src/events.c"
  "$REPO_ROOT/src/threads.c"
  "$REPO_ROOT/src/segment.c"
  "$REPO_ROOT/src/intrinsic.c"
  "$REPO_ROOT/src/types.c"
  "$REPO_ROOT/src/struct.c"
  "$REPO_ROOT/src/package.c"
  "$REPO_ROOT/src/lang.c"
  "$REPO_ROOT/src/cimport.c"
  "$REPO_ROOT/src/jbo_vm.c"
  "$REPO_ROOT/src/vm_lower.c"
  "$REPO_ROOT/src/ffi_runtime.c"
  "$REPO_ROOT/src/ffi_input.c"
  "$REPO_ROOT/src/ffi_web_glfw.c"
  "$REPO_ROOT/src/ffi_web_gl.c"
  "$REPO_ROOT/src/pkg_manifest.c"
  "$REPO_ROOT/src/natural.c"
  "$REPO_ROOT/src/backend.c"
  "$REPO_ROOT/src/print.c"
  "$REPO_ROOT/src/esp8266.c"
  "$REPO_ROOT/src/esp32.c"
  "$REPO_ROOT/src/esp32_lx6.c"
  "$REPO_ROOT/src/esp32s3.c"
  "$REPO_ROOT/src/arm_mcu.c"
  "$REPO_ROOT/src/avr.c"
  "$REPO_ROOT/src/zynq.c"
  "$REPO_ROOT/src/targets.c"
  "$REPO_ROOT/src/wasm.c"
)

emcc -DJBOCC_HAS_ASYNCIFY=1 -sASYNCIFY -O2 -std=c11 \
  -I"$REPO_ROOT/include" \
  -I"$REPO_ROOT/vendor/argparse" \
  "${SRC_FILES[@]}" \
  -lm \
  -sMODULARIZE=1 \
  -sEXPORT_NAME=createJbocc \
  -sFORCE_FILESYSTEM=1 \
  -sEXPORTED_RUNTIME_METHODS='["FS","callMain"]' \
  -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=33554432 \
  -sINVOKE_RUN=0 \
  -sEXIT_RUNTIME=1 \
  -o "$OUT_DIR/jbocc.js"

echo "Built $OUT_DIR/jbocc.js and $OUT_DIR/jbocc.wasm"
