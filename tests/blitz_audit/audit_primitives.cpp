// Throwaway host differential test for docs/BLITZ_RUNTIME_AUDIT.md: src/core/blitz_primitives.cpp (the port) against
// the Blitz3D runtime routines of blitz_ref.h. Prints one line per check: PASS/DIFF, counts and the first mismatches.
// Build and run through tests/blitz_audit/run_audit.py (host g++ or clang++, standard library only).
#include "blitz_ref.h"

#include "../../src/core/blitz_math.h"
#include "../../src/core/blitz_primitives.cpp"

#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace {

std::mt19937_64 gen(0x5eed);

float FromBits(std::uint32_t w) {
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
std::uint32_t Bits(float f) {
    std::uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

int g_diffs = 0;
void Report(const char *name, long checked, long mismatches, const std::string &first) {
    std::printf("%s %-46s checked=%ld mismatches=%ld%s%s\n", mismatches ? "DIFF" : "PASS", name, checked, mismatches,
                first.empty() ? "" : "  first: ", first.c_str());
    if (mismatches) {
        ++g_diffs;
    }
}

std::string Esc(const std::string &s) {
    std::string o;
    for (unsigned char c : s) {
        char b[8];
        if (c >= 0x20 && c < 0x7f && c != '\\') {
            o += (char)c;
        } else {
            std::snprintf(b, sizeof b, "\\x%02x", c);
            o += b;
        }
    }
    return o;
}

// ---- RNG ---------------------------------------------------------------------------------------------------------
void TestRng() {
    const std::int32_t seeds[] = {0, 1, -1, 0x1234, 0x7fffffff, (std::int32_t)0x80000000, (std::int32_t)0x80000001, 123456789, 65536};
    long checked = 0, bad = 0;
    std::string first;
    for (std::int32_t s : seeds) {
        core::blitz::Random r;
        r.Seed(s);
        ref::bbSeedRnd(s);
        for (int i = 0; i < 200000; ++i) {
            const int kind = (int)(gen() % 4);
            std::string what;
            bool same = false;
            if (kind == 0) { // Rand(from, to) small ranges, either order
                int a = (int)(gen() % 2001) - 1000, b = (int)(gen() % 2001) - 1000;
                int x = r.Rand(a, b), y = ref::bbRand(a, b);
                same = x == y;
                what = "Rand";
            } else if (kind == 1) { // Rand(n) = Rand(n, 1)
                int a = (int)(gen() % 300) - 20;
                int x = r.Rand(a), y = ref::bbRand(a, 1);
                same = x == y;
                what = "Rand(n)";
            } else if (kind == 2) { // Rnd(from, to)
                float a = FromBits((std::uint32_t)gen()), b = FromBits((std::uint32_t)gen());
                if (!std::isfinite(a) || !std::isfinite(b)) {
                    a = 1; b = 2;
                }
                float x = r.Rnd(a, b), y = ref::bbRnd(a, b);
                same = Bits(x) == Bits(y) || (x != x && y != y);
                what = "Rnd";
            } else { // Rnd(n) = Rnd(n, 0)
                float a = (float)((double)(gen() % 100000) / 7.0);
                float x = r.Rnd(a), y = ref::bbRnd(a, 0.0f);
                same = Bits(x) == Bits(y);
                what = "Rnd(n)";
            }
            ++checked;
            same = same && r.SeedValue() == ref::bbRndSeed();
            if (!same) {
                ++bad;
                if (first.empty()) first = what + " seed " + std::to_string(s) + " draw " + std::to_string(i);
            }
        }
    }
    Report("Rand/Rnd/SeedRnd streams (9 seeds x 200k draws)", checked, bad, first);

    // Wide ranges: Blitz's int arithmetic wraps, the port widens to 64 bits.
    long wide = 0, wbad = 0;
    std::string wfirst;
    const std::int32_t edges[] = {(std::int32_t)0x80000000, -2000000000, -1, 0, 1, 2000000000, 0x7fffffff};
    for (std::int32_t a : edges)
        for (std::int32_t b : edges) {
            core::blitz::Random r;
            r.Seed(777);
            ref::bbSeedRnd(777);
            const int x = r.Rand(a, b), y = ref::bbRand(a, b);
            ++wide;
            if (x != y) {
                ++wbad;
                if (wfirst.empty())
                    wfirst = "Rand(" + std::to_string(a) + "," + std::to_string(b) + "): port " + std::to_string(x) +
                             ", Blitz " + std::to_string(y);
            }
        }
    Report("Rand with ranges wider than 2^31", wide, wbad, wfirst);
}

// ---- float -> int ---------------------------------------------------------------------------------------------------
void TestToInt() {
    long checked = 0, bad = 0;
    std::string first;
    auto check = [&](float v) {
        ++checked;
        const int a = core::blitz::ToInt(v), b = ref::fistp(v);
        if (a != b) {
            ++bad;
            if (first.empty()) {
                char buf[96];
                std::snprintf(buf, sizeof buf, "%a: port %d, fistp %d", v, a, b);
                first = buf;
            }
        }
    };
    for (int i = 0; i < 6000000; ++i) check(FromBits((std::uint32_t)gen()));
    for (int i = 0; i < 2000000; ++i) check((float)((double)(std::int64_t)(gen() % 40000001) / 2.0 - 10000000.0));
    for (int i = -300; i <= 300; ++i) {
        check(i * 0.5f);
        check(std::nextafter(i * 0.5f, 1e9f));
        check(std::nextafter(i * 0.5f, -1e9f));
    }
    const float edges[] = {2147483520.0f, 2147483648.0f, -2147483648.0f, -2147483904.0f, 2147483904.0f, INFINITY,
                           -INFINITY, NAN, 8388607.5f, 8388608.0f, 16777216.0f, -0.0f, 0.5f, 1.5f, 2.5f, -0.5f, -1.5f,
                           -2.5f, 0.49999997f, 0.50000006f};
    for (float v : edges) check(v);
    Report("ToInt (x87 FISTP, _RC_NEAR) vs core::blitz::ToInt", checked, bad, first);
}

// ---- strings ---------------------------------------------------------------------------------------------------------
std::string RandomString(int maxLen, bool high) {
    const int len = (int)(gen() % (maxLen + 1));
    std::string s;
    for (int i = 0; i < len; ++i) {
        const int pick = (int)(gen() % 10);
        unsigned char c;
        if (pick < 5) c = (unsigned char)('a' + gen() % 4);
        else if (pick < 7) c = (unsigned char)(" =,;\t\r\n=_[]"[gen() % 12]);
        else if (pick < 8) c = (unsigned char)('A' + gen() % 3);
        else if (high) c = (unsigned char)(gen() % 256);
        else c = (unsigned char)(0x21 + gen() % 0x5e);
        s += (char)c;
    }
    return s;
}

void TestStrings() {
    long checked[8] = {};
    long bad[8] = {};
    std::string first[8];
    const char *names[8] = {"Left", "Right", "Mid", "Instr", "Trim", "Upper", "Lower", "legal-arg exceptions"};
    for (int i = 0; i < 400000; ++i) {
        const std::string s = RandomString(14, true);
        const int n = (int)(gen() % 20);
        const int start = 1 + (int)(gen() % 20);
        const int cnt = (int)(gen() % 22) - 3;
        const std::string needle = RandomString(3, true);
        auto cmp = [&](int k, const std::string &a, const std::string &b, const std::string &what) {
            ++checked[k];
            if (a != b) {
                ++bad[k];
                if (first[k].empty()) first[k] = what + ": port \"" + Esc(a) + "\" Blitz \"" + Esc(b) + "\"";
            }
        };
        std::string desc = "s=\"" + Esc(s) + "\" n=" + std::to_string(n);
        cmp(0, std::string(core::blitz::Left(s, n)), ref::bbLeft(s, n), "Left " + desc);
        cmp(1, std::string(core::blitz::Right(s, n)), ref::bbRight(s, n), "Right " + desc);
        cmp(2, std::string(core::blitz::Mid(s, start, cnt)), ref::bbMid(s, start, cnt),
            "Mid " + desc + " start=" + std::to_string(start) + " cnt=" + std::to_string(cnt));
        {
            ++checked[3];
            const int a = (int)core::blitz::Instr(s, needle, start), b = ref::bbInstr(s, needle, start);
            if (a != b) {
                ++bad[3];
                if (first[3].empty())
                    first[3] = "Instr " + desc + " needle=\"" + Esc(needle) + "\" start=" + std::to_string(start) +
                               ": port " + std::to_string(a) + " Blitz " + std::to_string(b);
            }
        }
        cmp(4, std::string(core::blitz::Trim(s)), ref::bbTrim(s), "Trim " + desc);
        cmp(5, core::blitz::Upper(s), ref::bbUpper(s), "Upper " + desc);
        cmp(6, core::blitz::Lower(s), ref::bbLower(s), "Lower " + desc);
    }
    for (int k = 0; k < 7; ++k) Report((std::string(names[k]) + " on random byte strings").c_str(), checked[k], bad[k], first[k]);

    // Arguments the Blitz runtime rejects (RTEX) against what the port does with them.
    struct Row {
        const char *what;
        bool blitzError;
        bool portThrows;
    };
    std::vector<Row> rows;
    auto portThrows = [](const std::function<void()> &f) {
        try { f(); } catch (const std::exception &) { return true; }
        return false;
    };
    auto blitzErrors = [](const std::function<void()> &f) {
        try { f(); } catch (const ref::RuntimeError &) { return true; }
        return false;
    };
    const std::string s = "abc";
    rows.push_back({"Left(s,-1)", blitzErrors([&] { ref::bbLeft(s, -1); }), portThrows([&] { core::blitz::Left(s, -1); })});
    rows.push_back({"Right(s,-1)", blitzErrors([&] { ref::bbRight(s, -1); }), portThrows([&] { core::blitz::Right(s, -1); })});
    rows.push_back({"Mid(s,0)", blitzErrors([&] { ref::bbMid(s, 0, -1); }), portThrows([&] { core::blitz::Mid(s, 0); })});
    rows.push_back({"Mid(s,-5,2)", blitzErrors([&] { ref::bbMid(s, -5, 2); }), portThrows([&] { core::blitz::Mid(s, -5, 2); })});
    rows.push_back({"Instr(s,t,0)", blitzErrors([&] { ref::bbInstr(s, "b", 0); }), portThrows([&] { core::blitz::Instr(s, "b", 0); })});
    long rb = 0;
    std::string rfirst;
    for (const Row &r : rows) {
        if (r.blitzError != r.portThrows) {
            ++rb;
            if (rfirst.empty()) rfirst = std::string(r.what) + ": Blitz error=" + (r.blitzError ? "yes" : "no") + ", port throws=" + (r.portThrows ? "yes" : "no");
        }
    }
    Report("illegal arguments raise in both (condition match)", (long)rows.size(), rb, rfirst);
    std::printf("NOTE      Blitz raises a runtime error (RTEX: execution stops with a message); the port throws std::out_of_range\n");
}

// ---- number <-> string ---------------------------------------------------------------------------------------------
void TestFloatToString() {
    long checked = 0, bad = 0;
    std::string first;
    auto check = [&](float v) {
        ++checked;
        const std::string a = core::blitz::FloatToString(v), b = ref::ftoa(v);
        if (a != b) {
            ++bad;
            if (first.size() < 400 && bad <= 4) {
                char buf[160];
                std::snprintf(buf, sizeof buf, " [%a: port \"%s\" Blitz \"%s\"]", v, a.c_str(), b.c_str());
                first += buf;
            }
        }
    };
    for (int i = 0; i < 3000000; ++i) {
        const float v = FromBits((std::uint32_t)gen());
        check(v);
    }
    for (int i = 0; i < 3000000; ++i) check((float)((double)(std::int64_t)(gen() % 2000001) / 1000.0 - 1000.0));
    for (int i = 0; i < 1000000; ++i) check((float)((double)(gen() % 100000000) / 100000.0));
    for (int e = -45; e <= 39; ++e) {
        const float p = (float)std::pow(10.0, e);
        float v = p;
        for (int k = 0; k < 40; ++k) {
            check(v); check(-v);
            v = std::nextafter(v, 1e38f);
        }
        v = p;
        for (int k = 0; k < 40; ++k) {
            check(v);
            v = std::nextafter(v, 0.0f);
        }
    }
    const float edges[] = {0.0f, -0.0f, 1.0f, 0.5f, 100000.0f, 999999.5f, 9999995.0f, 99999.995f, 1234565.0f, 1e8f,
                           16777216.0f, 3.4028235e38f, 1.17549435e-38f, 1e-45f, INFINITY, -INFINITY, NAN};
    for (float v : edges) check(v);
    Report("FloatToString vs ftoa (MODEL CRT, 7M floats)", checked, bad, first);
    std::printf("NOTE      model: legacy CRT _ecvt/_gcvt (17 digits, half-up on the 7th); one-digit E mantissa printed without '.'\n");
}

void TestStringToNumber() {
    struct Case {
        const char *text;
    };
    const char *cases[] = {"0", "12", " 12", "+5", "-7", "12abc", "abc", "", "2147483647", "2147483648", "-2147483648",
                           "-2147483649", "4294967295", "4294967296", "4294967297", "99999999999", "99999999999999999999",
                           "0x10", "1e3", "1.5", ".5", "5.", "1e", "1e+", "--1", "1 2", "inf", "-inf", "infinity", "nan",
                           "NAN", "0x1p3", "1.5e3", "1e400", "1e-400", "-0", "-0.0", "0.1", "123456789.123456789", "1d3", "\t7"};
    long ic = 0, ib = 0, fc = 0, fb = 0;
    for (const char *t : cases) {
        const std::int32_t pi = core::blitz::StringToInt(t);
        const int bi = ref::bbStrToInt(t);
        const float pf = core::blitz::StringToFloat(t);
        const float bf = ref::bbStrToFloat(t);
        ++ic; ++fc;
        const bool idiff = pi != bi;
        const bool fdiff = !(Bits(pf) == Bits(bf) || (pf != pf && bf != bf));
        if (idiff) ++ib;
        if (fdiff) ++fb;
        if (idiff || fdiff)
            std::printf("  CASE \"%s\": Int port %d / model-atoi %d%s; Float port %.9g / model-atof %.9g%s\n", Esc(t).c_str(), pi, bi,
                        idiff ? " <-- differs" : "", pf, bf, fdiff ? " <-- differs" : "");
    }
    Report("StringToInt vs MODEL atoi (wraps)", ic, ib, "");
    Report("StringToFloat vs MODEL atof (no inf/nan/hex)", fc, fb, "");
    std::printf("NOTE      the CRT atoi/atof are MODELS (reference/ has no CRT source); see the report for the status of each claim\n");
}

// ---- helpers of blitz_math.h and the math functions ---------------------------------------------------------------------
void TestMathHelpers() {
    long checked = 0, bad = 0;
    std::string first;
    for (int i = 0; i < 4000000; ++i) {
        float a = FromBits((std::uint32_t)gen()), b = FromBits((std::uint32_t)gen());
        if (!std::isfinite(a)) a = 0.5f;
        if (!std::isfinite(b)) b = 2.5f;
        ++checked;
        // game.bb:1870-1872 min#, 1874-1876 max#: If n1 < n2 Then Return n1 Else Return n2
        const float mn = a < b ? a : b, mx = a > b ? a : b;
        if (Bits(core::blitz::Min(a, b)) != Bits(mn) || Bits(core::blitz::Max(a, b)) != Bits(mx)) {
            ++bad;
            if (first.empty()) first = "min/max";
        }
        // Sqr: (float)sqrt(n) on a double against sqrtf
        if (a >= 0 && Bits((float)std::sqrt((double)a)) != Bits(std::sqrt(a))) {
            ++bad;
            if (first.empty()) first = "Sqr";
        }
    }
    for (int n = -100000; n <= 100000; ++n) {
        ++checked;
        const int e = (n % 2 == 0) ? n : n + 1; // game.bb:1879
        if (core::blitz::Even(n) != e) { ++bad; first = "even"; }
    }
    Report("min#/max#/even/Sqr (double route vs float route)", checked, bad, first);

    // Abs(float): _bbFAbs is `n>=0 ? n : -n`
    const float neg0 = -0.0f;
    const float blitzAbs = neg0 >= 0 ? neg0 : -neg0;
    std::printf("INFO      Abs(-0.0): Blitz _bbFAbs returns %s0.0 (n>=0 is true for -0.0), std::fabs returns +0.0\n",
                std::signbit(blitzAbs) ? "-" : "+");
}

} // namespace

int main() {
    TestRng();
    TestToInt();
    TestStrings();
    TestFloatToString();
    TestStringToNumber();
    TestMathHelpers();
    std::printf("\nchecks with differences: %d\n", g_diffs);
    return 0;
}
