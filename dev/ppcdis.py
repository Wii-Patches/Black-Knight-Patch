"""Disassemble a range of a main.dol (devkitPPC objdump, Gekko aware):
ppcdis.py <dol> <start> <end|+len>"""

import os, subprocess, sys, tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from dol import Dol

OBJDUMP = os.environ.get("DEVKITPPC", "/opt/devkitpro/devkitPPC") + "/bin/powerpc-eabi-objdump"


def dis(d, a, b):
    data = d.read(a, b - a)
    with tempfile.NamedTemporaryFile(suffix=".bin") as f:
        f.write(data)
        f.flush()
        out = subprocess.run(
            [
                OBJDUMP,
                "-D",
                "-b",
                "binary",
                "-m",
                "powerpc:common",
                "-EB",
                "-M",
                "gekko",
                "--adjust-vma=0x%X" % a,
                f.name,
            ],
            capture_output=True,
            text=True,
        ).stdout
    for ln in out.splitlines():
        parts = ln.split("\t")
        if len(parts) >= 3 and parts[0].strip().endswith(":"):
            print("%08X  %s" % (int(parts[0].strip()[:-1], 16), " ".join(parts[2:]).strip()))


if __name__ == "__main__":
    d = Dol(sys.argv[1])
    a = int(sys.argv[2], 16)
    e = sys.argv[3]
    b = a + int(e[1:], 16) if e.startswith("+") else int(e, 16)
    dis(d, a, b)
