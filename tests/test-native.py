"""Assemble, link and check generated programs on the target OS or QEMU."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

target = sys.argv[1]
windows = os.name == "nt"
compiler = next(
    (p for p in (
        Path("build/Release/jbo.exe"),
        Path("build/Release/jbocc.exe"),
        Path("build/jbo"),
        Path("build/jbocc"),
    ) if p.exists()),
    Path("build/Release/jbocc.exe" if windows else "build/jbocc"),
)
clang = os.getenv("CLANG", "clang")
cases = [
    # When compiling (EVAL == 0), bare expressions without cusku/print emit no output.
    ("examples/functions/functions", [], ""),
    ("examples/math/math", [], ""),
    ("examples/scope/scope", [], "ma = ti, ta, tu\nma = ti, ta\nma = ti\n"),
    ("examples/example/example", [], "yes\nma = mi\nunknown\nma = ti\n"),
    ("examples/logic/logic", [], "true\ntrue\nfalse\n"),
    ("examples/natural/natural", [], "yes\nyes\nunknown\nyes\nyes\nunknown\n"),
    ("examples/print/print", [], "mi citka ti\n"),
    ("examples/print/print", ["-e"], "I eat this.\n"),
]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    asm = root / "example.S"
    obj = root / "example.o"
    exe = root / ("example.exe" if windows else "example")
    blank = root / "empty.jbo"
    blank.write_text("mi citka ti\n")
    cases.append((str(blank.with_suffix("")), [], ""))
    for name, flags, expected in cases:
        asm.write_bytes(subprocess.check_output(
            [compiler, "-S", "-o", "-", "--target", target, *flags, name + ".jbo"]))
        if target != "linux-riscv":
            inline = subprocess.check_output([compiler, "-S", "-o", "-", *flags, "--eval", Path(name + ".jbo").read_text()])
            if inline != asm.read_bytes():
                sys.exit(f"Default target mismatch for {target}: {name}")
            named = root / ("native app.exe" if windows else "native app")
            subprocess.check_call([compiler, "-c", *flags, name + ".jbo", "-o", obj])
            subprocess.check_call([compiler, obj, "-o", named])
            if subprocess.check_output([named], text=True, timeout=10) != expected:
                sys.exit("Object link mismatch")
            subprocess.check_call([compiler, *flags, name + ".jbo", "-o", named])
            if subprocess.check_output([named], text=True, timeout=10) != expected:
                sys.exit("Native driver mismatch")
        run = [exe]
        if target == "linux-riscv":
            subprocess.check_call([clang, "--target=riscv64-linux-gnu",
                                   "-march=rv64gc", "-mabi=lp64d", "-c", asm, "-o", obj])
            subprocess.check_call([os.getenv("LLD", "ld.lld"), obj, "-o", exe])
            run = [os.getenv("QEMU", "qemu-riscv64"), exe]
        elif target == "linux-x64":
            subprocess.check_call(["as", "--64", asm, "-o", obj])
            subprocess.check_call(["ld", obj, "-o", exe])
        else:
            subprocess.check_call([clang, asm, "-o", exe])
        result = subprocess.check_output(run, text=True, timeout=10)
        if result != expected:
            sys.exit(f"{target} {name}: expected {expected!r}, got {result!r}")
        print(target, name, *flags, "passed")
