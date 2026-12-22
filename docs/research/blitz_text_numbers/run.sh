#!/usr/bin/env bash
# Host checks of docs/research/BLITZ_TEXT_NUMBERS.md (x86-64 Linux, g++). Builds in a temporary folder, reads reference/ only.
# run.sh        everything under a minute
# run.sh --all  also every non-negative float through FloatToString (every core, about 10 minutes)
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../../.." && pwd); w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
blitz=$root/reference/blitz3d; cxx="g++ -std=c++17 -O2 -ffp-contract=off -w"
part_strings() {
echo "== bbstring.cpp against blitz_exact.h"
mkdir "$w/s"; : > "$w/s/bbsys.h"; tr -d '\r' < "$blitz/bbruntime/bbstring.cpp" > "$w/s/bbstring.cpp"
cat > "$w/s/std.h" <<'H'
#pragma once
#include <cctype>
#include <cstring>
#include <stdexcept>
#include <string>
using namespace std;
#define d_new new
#define RTEX(m) throw std::runtime_error(m)
struct BBStr : std::string { BBStr() {} BBStr(const char *s) : std::string(s) {} BBStr(const std::string &s) : std::string(s) {} using std::string::operator=; };
H
$cxx -fpermissive -I"$w/s" -I"$here" "$here/check_strings.cpp" "$w/s/bbstring.cpp" -o "$w/strings" && "$w/strings"
}
part_backend() {
echo "== the compiler's own x86 back end"
mkdir -p "$w/c/x86"; tr -d '\r' < "$blitz/compiler/codegen.h" > "$w/c/codegen.h"
for f in codegen_x86.cpp codegen_x86.h tile.cpp tile.h; do tr -d '\r' < "$blitz/compiler/codegen_x86/$f" > "$w/c/x86/$f"; done
cat > "$w/c/std.h" <<'H'
#pragma once
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace std;
#define d_new new
inline char *itoa(int n, char *b, int) { sprintf(b, "%d", n); return b; }
inline string itoa(int n) { return to_string(n); }
inline int atoi(const string &s) { return atoi(s.c_str()); }
H
$cxx -I"$w/c" "$here/backend.cpp" "$w/c/x86/codegen_x86.cpp" "$w/c/x86/tile.cpp" -o "$w/backend" && "$w/backend" | awk '/^====/{print} /esp,ebp/{on=0} on{print} /ebp,esp/{on=1}'
}
part_x87() {
echo "== x87 arithmetic and compares"; $cxx "$here/x87_arithmetic.cpp" -o "$w/x87" && "$w/x87"
}
part_crt() {
echo "== rounding of the runtime's maths results"; $cxx "$here/crt_rounding.cpp" -o "$w/crt" && "$w/crt"
}
# The parts are independent: run them side by side, print them in order, fail if one fails.
pids=()
for p in strings backend x87 crt; do ( set -e; "part_$p" ) > "$w/$p.log" 2>&1 & pids+=($!); done
bad=0; k=0
for p in strings backend x87 crt; do wait "${pids[$k]}" || { bad=1; echo "FAILED: $p"; }; cat "$w/$p.log"; k=$((k + 1)); done
if [[ ${1:-} == --all ]]; then
  echo "== every float"; $cxx -pthread -I"$root/src" "$here/float_to_string_all.cpp" "$root/src/core/blitz_primitives.cpp" -o "$w/all" && "$w/all"
fi
exit "$bad"
