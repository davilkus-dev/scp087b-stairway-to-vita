#!/usr/bin/env python3
"""Cross-check of the two models of Blitz's float-to-string used in this repository (standard library only).

tools/generate_blitz_vectors.py (float_to_string: Decimal, half-up on the exact value) feeds the D-115 vectors and
tests/bb_interp.py; tests/blitz_audit/blitz_ref.h (ftoa) is a C++ transcription of stdutil.cpp:187-247 with a model of the
legacy CRT's _ecvt/_gcvt. Both rest on the same assumptions about that CRT; this checks that they agree with each other
on random float bit patterns, and so that neither has a slip in the control flow of ftoa."""

import pathlib
import random
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import generate_blitz_vectors as vec  # noqa: E402


def main():
    rnd = random.Random(99)
    words = [rnd.getrandbits(32) for _ in range(300000)]
    words += [struct.unpack("<I", struct.pack("<f", v))[0] for v in (0.0, -0.0, 1.0, 0.5, 1e-4, 1e-5, 9999999.0, 1e8, 1e38, 1e-38, 1234565.0, 99999.5)]
    with tempfile.TemporaryDirectory() as tmp:
        exe = pathlib.Path(tmp) / "ftoa_dump"
        subprocess.run(["g++", "-std=c++17", "-O1", str(HERE / "ftoa_dump.cpp"), "-o", str(exe)], check=True)
        out = subprocess.run([str(exe)], input="\n".join("%08x" % w for w in words), capture_output=True, text=True, check=True).stdout.split("\n")
    bad = checked = 0
    first = None
    for w, theirs in zip(words, out):
        v = struct.unpack("<f", struct.pack("<I", w))[0]
        mine = vec.float_to_string(v).decode("ascii")
        checked += 1
        if mine != theirs:
            bad += 1
            first = first or (hex(w), mine, theirs)
    print(("DIFF" if bad else "PASS"), "tools/generate_blitz_vectors.float_to_string vs blitz_ref.h ftoa:", checked, "checked,", bad, "differ", first or "")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
