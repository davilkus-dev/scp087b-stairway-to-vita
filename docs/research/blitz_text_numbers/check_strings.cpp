// The unmodified bbruntime/bbstring.cpp (compiled through a shim, see run.sh) against blitz_exact.h.
#include "std.h"
#include "blitz_exact.h"
#include <cstdio>
#include <random>
BBStr *bbString(BBStr *, int); BBStr *bbReplace(BBStr *, BBStr *, BBStr *); BBStr *bbLSet(BBStr *, int); BBStr *bbRSet(BBStr *, int);
BBStr *bbChr(int); BBStr *bbHex(int); BBStr *bbBin(int); int bbAsc(BBStr *); int bbLen(BBStr *); int bbInstr(BBStr *, BBStr *, int);
static std::mt19937 g(1);
static std::string S(int max) { std::string s; for (int n = g() % (max + 1); n > 0; --n) s += g() % 4 ? char('a' + g() % 3) : char(g() & 255); return s; }
static BBStr *N(const std::string &s) { return new BBStr(s); }
static std::string T(BBStr *s) { std::string t = *s; delete s; return t; }
int main() {
    const int n = 300000; long bad[9] = {};
    for (int i = 0; i < n; ++i) {
        const std::string s = S(12), t = S(3); std::string f = S(3); if (f.empty()) f = "a";
        const int w = g() % 16, v = static_cast<int>(g());
        bad[0] += T(bbString(N(s), w - 3)) != blitz_exact::String(s, w - 3);
        bad[1] += T(bbReplace(N(s), N(f), N(t))) != blitz_exact::Replace(s, f, t);
        bad[2] += T(bbLSet(N(s), w)) != blitz_exact::LSet(s, w);
        bad[3] += T(bbRSet(N(s), w)) != blitz_exact::RSet(s, w);
        bad[4] += T(bbChr(v)) != blitz_exact::Chr(v);
        bad[5] += T(bbHex(v)) != blitz_exact::Hex(v);
        bad[6] += T(bbBin(v)) != blitz_exact::Bin(v);
        bad[7] += bbAsc(N(s)) != blitz_exact::Asc(s);
        bad[8] += bbLen(N(s)) != blitz_exact::Len(s);
    }
    const char *names[] = {"String", "Replace", "LSet", "RSet", "Chr", "Hex", "Bin", "Asc", "Len"};
    long all = 0;
    for (int k = 0; k < 9; ++k) { std::printf("%s: %ld of %d differ\n", names[k], bad[k], n); all += bad[k]; }
    return all != 0;
}
