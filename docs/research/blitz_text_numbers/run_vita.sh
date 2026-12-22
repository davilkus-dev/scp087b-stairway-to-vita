#!/usr/bin/env bash
# The port's text and number functions and the VitaSDK's newlib on an emulated Cortex-A9 (FPSCR 0). Needs ~/vitasdk and a
# Python with the `unicorn` package: PYTHON=/path/to/venv/bin/python run_vita.sh. Under two minutes.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../../.." && pwd); w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
arm=${VITASDK:-$HOME/vitasdk}/bin/arm-vita-eabi-g++; flags="-std=c++17 -O2 -ffp-contract=off -I$root/src"
$arm $flags -fno-tree-loop-distribute-patterns -c "$here/vita_probe.cpp" -o "$w/probe.o"
$arm $flags -c "$root/src/core/blitz_primitives.cpp" -o "$w/prim.o"
keep=$(grep -oE '^(X|F1|F2)[ (]*[a-z0-9_]+|(F1|F2)\([a-z0-9_]+' "$here/vita_probe.cpp" | grep -oE '[a-z][a-z0-9_]+$' | sort -u | sed 's/^/-Wl,--undefined=/')
$arm -nostartfiles -static -Wl,-Ttext-segment=0x10000 -Wl,--gc-sections -Wl,-e,_start -Wl,--undefined=p_init $keep "$w/probe.o" "$w/prim.o" \
  -Wl,--start-group -lstdc++ -lm -lc -lgcc -lsupc++ -Wl,--end-group -o "$w/probe.elf"
g++ -O2 -ffp-contract=off "$here/vita_reference.cpp" -o "$w/ref"
export VITA_PROBE_DIR=$w PYTHONDONTWRITEBYTECODE=1
pids=(); for p in text round math; do "${PYTHON:-python3}" "$here/vita_check.py" $p > "$w/$p.log" 2>&1 & pids+=($!); done
bad=0; k=0
for p in text round math; do wait "${pids[$k]}" || { bad=1; echo "FAILED: $p"; }; echo "== $p"; cat "$w/$p.log"; k=$((k + 1)); done
exit "$bad"
