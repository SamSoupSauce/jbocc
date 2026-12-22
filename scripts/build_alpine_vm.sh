#!/usr/bin/env bash
# Build a real stripped-down Alpine Linux (x86 / i386) + GNU Bash + make + gcc
# + musl-dev + jbocc + repo examples VM image for v86 (WebAssembly x86 emulator).
#
# Usage:
#   bash scripts/build_alpine_vm.sh [OUT_DIR] [--fetch-v86-only]
#
# Emits into OUT_DIR (default: docs/assets/vm):
#   - libv86.js, v86.wasm
#   - seabios.bin, vgabios.bin
#   - bzImage (Alpine linux-virt x86 kernel)
#   - initrd.img (stripped-down Alpine rootfs with GNU Bash, make, gcc, jbocc, examples/)
#   - manifest.json (consumed automatically by docs/assets/jbo-vm.js)

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="$REPO_ROOT/docs/assets/vm"
FETCH_ONLY=0
V86_VERSION="0.5.494"
ALPINE_BRANCH="v3.21"
VM_VERSION="alpine-${ALPINE_BRANCH}-v1"

for arg in "$@"; do
  case "$arg" in
    --fetch-v86-only) FETCH_ONLY=1 ;;
    -h|--help)
      sed -n '2,14p' "$0"
      exit 0
      ;;
    *) OUT_DIR="$arg" ;;
  esac
done

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

SUDO_BIN=""
if [ "$(id -u)" -eq 0 ]; then
  SUDO_BIN=""
elif sudo -n true 2>/dev/null; then
  SUDO_BIN="sudo"
elif command -v gksudo >/dev/null 2>&1 && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
  SUDO_BIN="gksudo"
elif command -v pkexec >/dev/null 2>&1 && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
  SUDO_BIN="pkexec"
else
  SUDO_BIN="sudo"
fi

run_root() {
  local reason="$1"
  shift
  echo "[root] ${reason}"
  printf '  $'
  printf ' %q' "$@"
  printf '\n'
  if [ -z "$SUDO_BIN" ]; then
    "$@"
  elif [ "$SUDO_BIN" = "gksudo" ]; then
    local cmd_str
    cmd_str="$(printf '%q ' "$@")"
    gksudo --description "$reason" -- "$cmd_str"
  else
    "$SUDO_BIN" "$@"
  fi
}

fetch_v86_assets() {
  echo "[1/3] Fetching v86@${V86_VERSION} runtime and BIOS files..."
  curl -fsSL "https://registry.npmjs.org/v86/-/v86-${V86_VERSION}.tgz" \
    | tar -xz -C "$WORK_DIR" package/build/libv86.js package/build/v86.wasm
  cp "$WORK_DIR/package/build/libv86.js" "$OUT_DIR/libv86.js"
  cp "$WORK_DIR/package/build/v86.wasm" "$OUT_DIR/v86.wasm"

  curl -fsSL "https://raw.githubusercontent.com/copy/v86/master/bios/seabios.bin" \
    -o "$OUT_DIR/seabios.bin"
  curl -fsSL "https://raw.githubusercontent.com/copy/v86/master/bios/vgabios.bin" \
    -o "$OUT_DIR/vgabios.bin"
}

write_init_script() {
  local rootfs="$1"
  cat > "$rootfs/init" <<'EOF'
#!/bin/sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root
export TERM=xterm-256color
export PS1='\[\e[32m\]alpine\[\e[0m\]:\[\e[34m\]\w\[\e[0m\]\$ '

mkdir -p /proc /sys /dev /dev/pts /tmp /run /workspace
mount -t proc proc /proc 2>/dev/null || true
mount -t sysfs sysfs /sys 2>/dev/null || true
mount -t devtmpfs devtmpfs /dev 2>/dev/null || true
mount -t devpts devpts /dev/pts 2>/dev/null || true
mount -t tmpfs tmpfs /tmp 2>/dev/null || true

hostname jbocc-alpine 2>/dev/null || true
cd /workspace 2>/dev/null || cd /root

printf '\n\033[1;36mAlpine Linux (%s, x86) — jbocc VM\033[0m\n' "$(cat /etc/alpine-release 2>/dev/null || echo 3.21)"
printf 'Shell: %s\n' "$(bash --version 2>/dev/null | head -n1 || echo bash)"
printf 'Compiler: %s | C: %s | Make: %s\n' \
  "$(command -v jbocc || echo missing)" \
  "$(command -v gcc || echo missing)" \
  "$(command -v make || echo missing)"
printf 'Workspace: /workspace (examples in /workspace/examples)\n\n'

while true; do
  if command -v setsid >/dev/null 2>&1; then
    setsid -c /bin/bash --login -i </dev/ttyS0 >/dev/ttyS0 2>&1
  else
    /bin/bash --login -i </dev/ttyS0 >/dev/ttyS0 2>&1
  fi
  sleep 0.2
done
EOF
  chmod 0755 "$rootfs/init"
}

build_alpine_rootfs() {
  echo "[2/3] Fetching latest Alpine ${ALPINE_BRANCH} x86 minirootfs..."
  local base_url="https://dl-cdn.alpinelinux.org/alpine/${ALPINE_BRANCH}/releases/x86"
  local mini_file
  mini_file="$(curl -fsSL "${base_url}/latest-releases.yaml" | awk '/flavor: alpine-minirootfs/{f=1} f && /file:/{print $2; exit}')"
  if [ -z "$mini_file" ]; then
    echo "Error: Could not resolve latest Alpine minirootfs filename" >&2
    exit 1
  fi
  echo "  -> Downloading ${mini_file}"
  curl -fsSL "${base_url}/${mini_file}" -o "$WORK_DIR/minirootfs.tar.gz"

  echo "[3/3] Installing packages, compiling jbocc, copying examples, and packing initrd.img..."
  local pack_script="$WORK_DIR/build_alpine.sh"
  cat > "$pack_script" <<EOF
set -euo pipefail
rootfs='$WORK_DIR/rootfs'
mini_tar='$WORK_DIR/minirootfs.tar.gz'
out_dir='$OUT_DIR'
repo_root='$REPO_ROOT'
alpine_branch='$ALPINE_BRANCH'
$(declare -f write_init_script)

rm -rf "\$rootfs"
mkdir -p "\$rootfs"
tar -xzf "\$mini_tar" -C "\$rootfs"

# Configure APK repositories and DNS
cat > "\$rootfs/etc/apk/repositories" <<REPOS
https://dl-cdn.alpinelinux.org/alpine/\${alpine_branch}/main
https://dl-cdn.alpinelinux.org/alpine/\${alpine_branch}/community
REPOS
if [ -f /etc/resolv.conf ]; then
  cp -L /etc/resolv.conf "\$rootfs/etc/resolv.conf" 2>/dev/null || true
fi

# Copy jbocc sources into chroot for native x86/musl build
mkdir -p "\$rootfs/tmp/jbocc-src"
cp -a "\$repo_root/CMakeLists.txt" "\$repo_root/LICENSE" "\$repo_root/README.md" \
      "\$repo_root/src" "\$repo_root/include" "\$repo_root/vendor" \
      "\$repo_root/lang" "\$repo_root/schema" \
      "\$rootfs/tmp/jbocc-src/"

mount --bind /proc "\$rootfs/proc" 2>/dev/null || mount -t proc proc "\$rootfs/proc" || true
mount --bind /sys "\$rootfs/sys" 2>/dev/null || mount -t sysfs sysfs "\$rootfs/sys" || true
mount --bind /dev "\$rootfs/dev" 2>/dev/null || true

rc=0
chroot "\$rootfs" /bin/sh -e -c '
  export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
  apk update
  apk add --no-cache \
    linux-virt \
    bash coreutils findutils grep sed gawk less nano \
    make gcc musl-dev binutils \
    cmake

  # Build and install jbocc natively against musl
  cmake -B /tmp/jbocc-build -S /tmp/jbocc-src \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_TESTING=OFF
  cmake --build /tmp/jbocc-build --parallel
  cmake --install /tmp/jbocc-build
  test -x /usr/bin/jbocc

  # Remove build-only cmake; keep bash, make, gcc, musl-dev, binutils, jbocc
  apk del --no-cache cmake
  rm -rf /tmp/jbocc-src /tmp/jbocc-build /var/cache/apk/*
' || rc=\$?

umount -l "\$rootfs/dev" 2>/dev/null || true
umount -l "\$rootfs/sys" 2>/dev/null || true
umount -l "\$rootfs/proc" 2>/dev/null || true
if [ "\$rc" -ne 0 ]; then
  exit "\$rc"
fi

# Extract Alpine linux-virt kernel
vmlinuz="\$(find "\$rootfs/boot" -maxdepth 1 -name 'vmlinuz-*' | sort | tail -n1)"
if [ -z "\$vmlinuz" ]; then
  echo "Error: No Alpine kernel found in \$rootfs/boot" >&2
  exit 1
fi
cp "\$vmlinuz" "\$out_dir/bzImage"
chmod 0644 "\$out_dir/bzImage"
rm -rf "\$rootfs/boot"/vmlinuz-* "\$rootfs/boot"/initramfs-* "\$rootfs/boot"/System.map-* "\$rootfs/boot"/config-*
rm -rf "\$rootfs/lib/modules"/* "\$rootfs/lib/firmware"
rm -rf "\$rootfs/usr/share/man"/* "\$rootfs/usr/share/doc"/* "\$rootfs/usr/share/info"/*

# Copy repo examples into /workspace/examples
if [ -d "\$repo_root/examples" ]; then
  mkdir -p "\$rootfs/workspace/examples"
  cp -a "\$repo_root/examples/." "\$rootfs/workspace/examples/"
fi

write_init_script "\$rootfs"

# Pack rootfs into initrd.img
(cd "\$rootfs" && find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > "\$out_dir/initrd.img")
chmod 0644 "\$out_dir/initrd.img"
rm -rf "\$rootfs"
EOF

  run_root "Build Alpine Linux (x86) rootfs with bash, make, gcc, jbocc, and examples" \
    bash "$pack_script"

  echo "=== initrd.img size ==="
  gzip -l "$OUT_DIR/initrd.img"
}

write_manifest() {
  cat > "$OUT_DIR/manifest.json" <<EOF
{
  "version": "${VM_VERSION}",
  "distro": "Alpine Linux (${ALPINE_BRANCH}, x86)",
  "shell": "GNU Bash",
  "mode": "initrd",
  "memory_size": 536870912,
  "vga_memory_size": 8388608,
  "libv86": "libv86.js",
  "wasm": "v86.wasm",
  "bios": "seabios.bin",
  "vga_bios": "vgabios.bin",
  "bzimage": "bzImage",
  "initrd": "initrd.img",
  "cmdline": "console=ttyS0,115200 rdinit=/init rw quiet loglevel=1"
}
EOF
  echo "Wrote $OUT_DIR/manifest.json"
}

fetch_v86_assets

if [ "$FETCH_ONLY" -eq 1 ]; then
  echo "Fetched v86 runtime + BIOS assets into $OUT_DIR (--fetch-v86-only)."
  exit 0
fi

build_alpine_rootfs
write_manifest
ls -lh "$OUT_DIR"
