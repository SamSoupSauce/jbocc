"""Check both firmware build paths and optionally boot Espressif's QEMU."""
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
    cmd = [compiler, "--target", "esp32-c3"]
    subprocess.check_call([*cmd, "print.jbo", "-o", image])
    subprocess.check_call([*cmd, "-c", "print.jbo", "-o", obj])
    subprocess.check_call([*cmd, obj, "-o", linked])
    data = image.read_bytes()
    assert data == linked.read_bytes()
    assert data[:4] == bytes([0xe9, 2, 2, 0x20])
    assert struct.unpack_from("<I", data, 4)[0] == 0x40380000
    assert struct.unpack_from("<H", data, 12)[0] == 5
    assert data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:]
    assert b"mi citka ti\r\n\0" in data
    subprocess.check_call([tool, "--chip", "esp32c3", "image-info", image])
    emulator = os.getenv("JBOCC_C3_QEMU")
    if emulator:
        flash = root / "flash.bin"
        shutil.copyfile(image, flash)
        os.truncate(flash, 4 * 1024 * 1024)
        with subprocess.Popen([emulator, "-M", "esp32c3", "-nographic", "-nic", "none",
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
        assert uart.count(b"mi citka ti\r\n") == 1 and uart.count(b"entry 0x40380000") == 1
