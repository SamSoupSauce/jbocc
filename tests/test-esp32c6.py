"""Check ESP32-C6 firmware build paths and optionally boot Espressif's QEMU."""
from pathlib import Path
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile

compiler, tool = sys.argv[1:]
os.environ["JBOCC_ESPTOOL"] = tool
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    image = root / "print.bin"
    obj = root / "print.o"
    linked = root / "linked.bin"
    cmd = [compiler, "--target", "esp32-c6"]
    subprocess.check_call([*cmd, "examples/print/print.jbo", "-o", image])
    subprocess.check_call([*cmd, "-c", "examples/print/print.jbo", "-o", obj])
    subprocess.check_call([*cmd, obj, "-o", linked])
    data = image.read_bytes()
    assert data == linked.read_bytes()
    assert data[:4] == bytes([0xe9, 2, 2, 0x20])
    assert struct.unpack_from("<I", data, 4)[0] == 0x40800000
    assert struct.unpack_from("<H", data, 12)[0] == 13
    assert data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:]
    assert b"mi citka ti\r\n\0" in data
    subprocess.check_call([tool, "--chip", "esp32c6", "image-info", image])
    emulator = os.getenv("JBOCC_C6_QEMU")
    if emulator:
        flash = root / "flash.bin"
        shutil.copyfile(image, flash)
        os.truncate(flash, 4 * 1024 * 1024)
        with subprocess.Popen([emulator, "-M", "esp32c6", "-nographic", "-nic", "none",
                               "-drive", "file=flash.bin,if=mtd,format=raw"],
                              cwd=root, stdout=subprocess.PIPE) as proc:
            try:
                uart, _ = proc.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                proc.terminate()
                uart, _ = proc.communicate(timeout=5)
            else:
                sys.exit("QEMU exited before idle check")
        print(uart.decode(errors="replace"))
        assert uart.count(b"mi citka ti\r\n") == 1 and uart.count(b"entry 0x40800000") == 1

    # Exercise real GPIO instructions instead of comparing precomputed text.
    blink = root / "blink.bin"
    subprocess.check_call([*cmd, "examples/blink/blink.jbo", "-o", blink])
    data = blink.read_bytes()
    assert data[:2] == bytes([0xe9, 1])
    assert struct.unpack_from("<I", data, 4)[0] == 0x40800000
    assert struct.unpack_from("<H", data, 12)[0] == 13
    assert data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:]
    subprocess.check_call([tool, "--chip", "esp32c6", "image-info", blink])
    if emulator:
        import re
        shutil.copyfile(blink, flash)
        os.truncate(flash, 4 * 1024 * 1024)
        with subprocess.Popen([emulator, "-M", "esp32c6", "-nographic", "-nic", "none",
                               "-drive", "file=flash.bin,if=mtd,format=raw",
                               "-trace", "memory_region_ops_write"],
                              cwd=root, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as proc:
            try:
                uart, trace = proc.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                proc.terminate()
                uart, trace = proc.communicate(timeout=5)
            else:
                sys.exit("QEMU exited during blink")
        assert uart.count(b"entry 0x40800000") == 1
        writes = re.findall(rb"addr (0x[0-9a-f]+) value (0x[0-9a-f]+) size 4", trace)
        assert (b"0x60091560", b"0x280") in writes
        assert (b"0x60090010", b"0x1800") in writes
        start = writes.index((b"0x60091024", b"0x8"))
        edges = [addr for addr, mask in writes[start+1:]
                 if addr in (b"0x60091008", b"0x6009100c") and mask == b"0x8"]
        assert len(edges) >= 4
        assert all(a == (b"0x60091008" if i % 2 == 0 else b"0x6009100c")
                   for i, a in enumerate(edges))
        print(f"{len(edges)} alternating GPIO3 writes verified")

    # Verify an ESP32-C6-only GPIO pin (GPIO 18) builds a valid firmware image.
    pin18 = root / "pin18.bin"
    subprocess.check_call([*cmd, "--eval", ".gpio .output(18). .gpio .high(18).", "-o", pin18])
    subprocess.check_call([tool, "--chip", "esp32c6", "image-info", pin18])
