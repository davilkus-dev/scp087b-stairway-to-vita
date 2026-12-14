#!/usr/bin/env python3
"""Build and run the host differential test of docs/BLITZ_RUNTIME_AUDIT.md (standard library only).

    python3 tests/blitz_audit/run_audit.py [--compiler g++]

Compiles tests/blitz_audit/audit_primitives.cpp (which includes src/core/blitz_primitives.cpp) with the host C++
compiler and prints its output. It is a throwaway report tool, not part of the game build or of the unittest suite.
The x87 FISTP check needs an x86 host; elsewhere that check reports mismatches."""

import argparse
import pathlib
import subprocess
import sys
import tempfile


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compiler", default="g++")
    args = ap.parse_args()
    here = pathlib.Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory() as tmp:
        exe = pathlib.Path(tmp) / "audit_primitives"
        cmd = [args.compiler, "-std=c++17", "-O2", "-ffp-contract=off", "-fno-fast-math", "-Wno-unused-result",
               str(here / "audit_primitives.cpp"), "-o", str(exe)]
        subprocess.run(cmd, check=True)
        sys.exit(subprocess.run([str(exe)]).returncode)


if __name__ == "__main__":
    main()
