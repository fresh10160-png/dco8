#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Sets every factory tone's LEVEL so that they are equally loud (tests/levels.c measures them); run from anywhere"""
import re, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; T = R / "tools"; F = T / "levels.txt"
TARGET, PEAK = -17.0, -2.0
def make(): subprocess.run([sys.executable, str(T / "make_tones.py")], check=True)
def measure():
    subprocess.run(["gcc", "-O2", "-DPLAT_HOST", f"-I{R.parent}/base/include", f"-I{R}", f"-I{R}/dsp", str(R.parent / "tests/levels.c"), str(R / "dsp/engine.c"), "-lm", "-o", "/tmp/d8lev"], check=True)
    o = subprocess.run(["/tmp/d8lev"], capture_output=True, text=True, check=True).stdout
    return o, [(m[1].strip(), int(m[2]), float(m[3]), float(m[4])) for m in re.finditer(r"^ ?\d+ (.{12}).*?lev +(\d+) +LUFSm +(\S+) +peak +(\S+)", o, re.M)]
F.write_text(""); make()
for _ in range(3):
    F.write_text("".join("%s\t%d\n" % (n, max(5, min(99, round(l * 10 ** (min(TARGET - u, PEAK - p) / 40))))) for n, l, u, p in measure()[1])); make()
print(measure()[0])
