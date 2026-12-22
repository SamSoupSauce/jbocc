#!/usr/bin/env bash
# Build a real stripped-down Debian Bookworm Slim (i386) + full GNU Bash
# environment for v86 (WebAssembly x86 emulator) in the browser.
#
# Usage:
#   bash scripts/build_debian_vm.sh [OUT_DIR] [--fetch-v86-only]
#
# Requires one of:
#   - debootstrap + sudo (e.g. GitHub Actions ubuntu-latest)
#   - docker with linux/386 support
#
# Emits into OUT_DIR (default: docs/assets/vm):
#   - libv86.js, v86.wasm
#   - seabios.bin, vgabios.bin
#   - bzImage (real Debian i386 Linux kernel)
#   - initrd.img (stripped-down Debian Bookworm Slim rootfs with full GNU Bash)
#   - manifest.json (consumed automatically by docs/assets/jbo-vm.js)

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="$REPO_ROOT/docs/assets/vm"
FETCH_ONLY=0
V86_VERSION="0.5.494"
DEBIAN_SUITE="bookworm"
VM_VERSION="debian-${DEBIAN_SUITE}-slim-v5"

for arg in "$@"; do
  case "$arg" in
    --fetch-v86-only) FETCH_ONLY=1 ;;
    -h|--help)
      sed -n '2,18p' "$0"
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
#!/bin/bash
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root
export TERM=xterm-256color
export PS1='\[\e[32m\]debian\[\e[0m\]:\[\e[34m\]\w\[\e[0m\]\$ '

mkdir -p /proc /sys /dev /dev/pts /tmp /run /workspace
mount -t proc proc /proc 2>/dev/null || true
mount -t sysfs sysfs /sys 2>/dev/null || true
mount -t devtmpfs devtmpfs /dev 2>/dev/null || true
mount -t devpts devpts /dev/pts 2>/dev/null || true
mount -t tmpfs tmpfs /tmp 2>/dev/null || true

# Optional 9p host share mount if kernel supports virtio-9p
if grep -q 9p /proc/filesystems 2>/dev/null; then
  mkdir -p /mnt/host
  mount -t 9p -o trans=virtio,version=9p2000.L host9p /mnt/host 2>/dev/null || true
fi

hostname jbocc-debian 2>/dev/null || true
cd /workspace 2>/dev/null || cd /root

printf '\n\033[1;36mDebian GNU/Linux (%s) — stripped-down Slim VM\033[0m\n' "$(cat /etc/debian_version 2>/dev/null || echo bookworm)"
printf 'Shell: %s\n' "$(bash --version | head -n1)"
printf 'Compiler: %s\nWorkspace: /workspace (examples in /workspace/examples)\n\n' "$(command -v jbocc || echo 'not installed')"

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

strip_rootfs() {
  local rootfs="$1"
  rm -rf \
    "$rootfs/usr/share/doc"/* \
    "$rootfs/usr/share/man"/* \
    "$rootfs/usr/share/info"/* \
    "$rootfs/usr/share/lintian"/* \
    "$rootfs/usr/share/linda"/* \
    "$rootfs/var/cache/apt"/* \
    "$rootfs/var/lib/apt/lists"/* \
    "$rootfs/var/log"/* \
    "$rootfs/tmp"/* \
    "$rootfs/lib/firmware" \
    "$rootfs/usr/lib/modules"/* \
    "$rootfs/usr/lib/udev/hwdb.bin" \
    "$rootfs/usr/lib/udev/hwdb.d"/*
  if [ -d "$rootfs/usr/share/locale" ]; then
    find "$rootfs/usr/share/locale" -mindepth 1 -maxdepth 1 \
      ! -name 'C' ! -name 'en' ! -name 'en_US*' -exec rm -rf {} +
  fi
}

copy_examples_to_rootfs() {
  local rootfs="$1"
  local repo_root="$2"
  if [ -d "$repo_root/examples" ]; then
    echo "  -> Copying repo examples into /workspace/examples..."
    rm -rf "$rootfs/workspace/examples"
    mkdir -p "$rootfs/workspace/examples"
    cp -a "$repo_root/examples/." "$rootfs/workspace/examples/"
  fi
}

install_jbocc_in_rootfs() {
  local rootfs="$1"
  local repo_root="$2"
  echo "  -> Copying jbocc sources into Debian chroot..."
  rm -rf "$rootfs/tmp/jbocc-src" "$rootfs/tmp/jbocc-build"
  mkdir -p "$rootfs/tmp/jbocc-src"
  cp -a "$repo_root/CMakeLists.txt" "$repo_root/LICENSE" "$repo_root/README.md" \
        "$repo_root/src" "$repo_root/include" "$repo_root/vendor" \
        "$repo_root/lang" "$repo_root/schema" \
        "$rootfs/tmp/jbocc-src/"

  if [ ! -s "$rootfs/etc/apt/sources.list" ]; then
    echo "deb http://deb.debian.org/debian ${DEBIAN_SUITE:-bookworm} main" > "$rootfs/etc/apt/sources.list"
  fi
  if [ -f /etc/resolv.conf ]; then
    cp -L /etc/resolv.conf "$rootfs/etc/resolv.conf" 2>/dev/null || true
  fi

  mount --bind /proc "$rootfs/proc" 2>/dev/null || mount -t proc proc "$rootfs/proc" || true
  mount --bind /sys "$rootfs/sys" 2>/dev/null || mount -t sysfs sysfs "$rootfs/sys" || true
  mount --bind /dev "$rootfs/dev" 2>/dev/null || true

  local rc=0
  chroot "$rootfs" /bin/bash -e -c '
    export DEBIAN_FRONTEND=noninteractive
    export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
    apt-get update
    apt-get install -y --no-install-recommends cmake build-essential
    cmake -B /tmp/jbocc-build -S /tmp/jbocc-src \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX=/usr \
      -DBUILD_TESTING=OFF
    cmake --build /tmp/jbocc-build --parallel
    cmake --install /tmp/jbocc-build
    test -x /usr/bin/jbocc
    ls -lh /usr/bin/jbocc /usr/share/jbocc/lang/
    # Keep build-essential (make, gcc, g++, ld, libc6-dev) for Makefiles; purge cmake only
    apt-get purge -y --auto-remove cmake
    rm -rf /tmp/jbocc-src /tmp/jbocc-build /var/lib/apt/lists/* /var/cache/apt/*
  ' || rc=$?

  umount -l "$rootfs/dev" 2>/dev/null || true
  umount -l "$rootfs/sys" 2>/dev/null || true
  umount -l "$rootfs/proc" 2>/dev/null || true
  return "$rc"
}

build_with_debootstrap() {
  local rootfs="$WORK_DIR/rootfs"
  local include_pkgs="bash,coreutils,findutils,grep,sed,gawk,diffutils,tar,gzip,procps,util-linux,ncurses-base,nano,less,linux-image-686"
  echo "[2/3] Bootstrapping Debian ${DEBIAN_SUITE} (i386) with debootstrap..."
  run_root "Bootstrap stripped-down Debian ${DEBIAN_SUITE} (i386) rootfs" \
    debootstrap \
    --arch=i386 \
    --variant=minbase \
    --include="$include_pkgs" \
    "$DEBIAN_SUITE" \
    "$rootfs" \
    http://deb.debian.org/debian/

  echo "[3/3] Building & installing jbocc, configuring /init, stripping bloat, and packing initrd.img..."
  local pack_script="$WORK_DIR/pack_rootfs.sh"
  cat > "$pack_script" <<EOF
set -euo pipefail
rootfs='$rootfs'
out_dir='$OUT_DIR'
repo_root='$REPO_ROOT'
DEBIAN_SUITE='$DEBIAN_SUITE'
$(declare -f install_jbocc_in_rootfs copy_examples_to_rootfs write_init_script strip_rootfs)

vmlinuz="\$(find "\$rootfs/boot" -maxdepth 1 -name 'vmlinuz-*' | sort | tail -n1)"
if [ -z "\$vmlinuz" ]; then
  echo "Error: No Debian i386 kernel found in \$rootfs/boot" >&2
  exit 1
fi
cp "\$vmlinuz" "\$out_dir/bzImage"
chmod 0644 "\$out_dir/bzImage"
rm -f "\$rootfs/boot"/vmlinuz-* "\$rootfs/boot"/initrd.img-* "\$rootfs/boot"/System.map-*

install_jbocc_in_rootfs "\$rootfs" "\$repo_root"
copy_examples_to_rootfs "\$rootfs" "\$repo_root"
write_init_script "\$rootfs"
strip_rootfs "\$rootfs"
(cd "\$rootfs" && find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > "\$out_dir/initrd.img")
chmod 0644 "\$out_dir/initrd.img"
rm -rf "\$rootfs"
EOF
  run_root "Compile & install jbocc (i386), configure /init, strip bloat, and pack initrd.img" \
    bash "$pack_script"
}

build_with_docker() {
  local rootfs="$WORK_DIR/rootfs"
  mkdir -p "$rootfs"
  echo "[2/3] Building Debian ${DEBIAN_SUITE} Slim (linux/386) with docker..."
  local cid
  cid="$(docker create --platform linux/386 "debian:${DEBIAN_SUITE}-slim" bash -c \
    'apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends bash coreutils findutils grep sed gawk diffutils tar gzip procps util-linux ncurses-base nano less linux-image-686 && rm -rf /var/lib/apt/lists/*')"
  docker start -a "$cid"
  docker export "$cid" | tar -x -C "$rootfs"
  docker rm -f "$cid" >/dev/null

  local vmlinuz
  vmlinuz="$(find "$rootfs/boot" -maxdepth 1 -name 'vmlinuz-*' | sort | tail -n1)"
  if [ -z "$vmlinuz" ]; then
    echo "Error: No Debian i386 kernel found in $rootfs/boot" >&2
    exit 1
  fi
  cp "$vmlinuz" "$OUT_DIR/bzImage"
  rm -f "$rootfs/boot"/vmlinuz-* "$rootfs/boot"/initrd.img-* "$rootfs/boot"/System.map-*

  install_jbocc_in_rootfs "$rootfs" "$REPO_ROOT"
  copy_examples_to_rootfs "$rootfs" "$REPO_ROOT"
  write_init_script "$rootfs"
  strip_rootfs "$rootfs"
  echo "[3/3] Packing stripped-down rootfs into initrd.img..."
  (cd "$rootfs" && find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > "$OUT_DIR/initrd.img")
}

write_manifest() {
  cat > "$OUT_DIR/manifest.json" <<EOF
{
  "version": "${VM_VERSION}",
  "distro": "Debian GNU/Linux (${DEBIAN_SUITE}-slim, i386)",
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

if command -v debootstrap >/dev/null 2>&1; then
  build_with_debootstrap
elif command -v docker >/dev/null 2>&1; then
  build_with_docker
else
  echo "Error: Neither 'debootstrap' nor 'docker' is installed." >&2
  echo "Install debootstrap (recommended on Linux CI) or docker, or run with --fetch-v86-only." >&2
  exit 1
fi

write_manifest
ls -lh "$OUT_DIR"
