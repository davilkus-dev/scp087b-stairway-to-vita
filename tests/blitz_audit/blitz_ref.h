// Throwaway host reference for docs/BLITZ_RUNTIME_AUDIT.md: the Blitz3D runtime routines as written in
// reference/blitz3d/, compiled on the host so the port's src/core/blitz_primitives.cpp can be compared with them.
//
// Every routine says where it comes from. Parts that the Blitz source delegates to the MSVC C runtime (atoi, atof,
// _ecvt, _gcvt, isgraph, toupper) are MODELS written from the documented behaviour of that runtime; they are marked
// MODEL, because the runtime itself is not part of reference/. Plain C++17, standard library only.
#pragma once

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

namespace ref {

// ---- bbruntime/bbmath.cpp:7-55 ------------------------------------------------------------------------------------
static int rnd_state;
static const int RND_A = 48271;
static const int RND_M = 2147483647;
static const int RND_Q = 44488;
static const int RND_R = 3399;
static const float dtor = 0.0174532925199432957692369076848861f;
static const float rtod = 57.2957795130823208767981548141052f;

inline float bbSin(float n) { return (float)sin(n * dtor); }
inline float bbCos(float n) { return (float)cos(n * dtor); }
inline float bbTan(float n) { return (float)tan(n * dtor); }
inline float bbATan2(float n, float t) { return (float)atan2(n, t) * rtod; }
inline float bbSqr(float n) { return (float)sqrt(n); }
inline float bbFloor(float n) { return (float)floor(n); }
inline float bbCeil(float n) { return (float)ceil(n); }

static inline float rnd() {
    rnd_state = RND_A * (rnd_state % RND_Q) - RND_R * (rnd_state / RND_Q);
    if (rnd_state < 0) rnd_state += RND_M;
    return (rnd_state & 65535) / 65536.0f + (.5f / 65536.0f);
}
inline float bbRnd(float from, float to) { return rnd() * (to - from) + from; }
inline int bbRand(int from, int to) {
    if (to < from) std::swap(from, to);
    // int arithmetic wraps on x86; done in unsigned here so the host does not trap
    const int width = (int)((unsigned)to - (unsigned)from + 1u);
    return (int)((unsigned)int(rnd() * width) + (unsigned)from);
}
inline void bbSeedRnd(int seed) {
    seed &= 0x7fffffff;
    rnd_state = seed ? seed : 1;
}
inline int bbRndSeed() { return rnd_state; }

// ---- bbruntime/bbstring.cpp (on std::string instead of BBStr; RTEX becomes a flagged return) -------------------------
struct RuntimeError {
    const char *msg;
};
#define CHKPOS(x) \
    if ((x) < 0) throw RuntimeError{"parameter must be positive"};
#define CHKOFF(x) \
    if ((x) <= 0) throw RuntimeError{"parameter must be greater than 0"};

inline std::string bbLeft(std::string s, int n) {
    CHKPOS(n);
    return s.substr(0, n);
}
inline std::string bbRight(std::string s, int n) {
    CHKPOS(n);
    n = (int)s.size() - n;
    if (n < 0) n = 0;
    return s.substr(n);
}
inline int bbInstr(const std::string &s, const std::string &t, int from) {
    CHKOFF(from);
    --from;
    size_t n = s.find(t, from);
    return n == std::string::npos ? 0 : (int)n + 1;
}
inline std::string bbMid(std::string s, int o, int n) {
    CHKOFF(o);
    --o;
    if (o > (int)s.size()) o = (int)s.size();
    if (n >= 0) return s.substr(o, n);
    return s.substr(o);
}
// MODEL of MSVC toupper/tolower/isgraph in the "C" locale for a (possibly negative) char.
inline int model_toupper(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
inline int model_tolower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
inline bool model_isgraph(int c) { return c >= 0x21 && c <= 0x7e; }
inline std::string bbUpper(std::string s) {
    for (size_t k = 0; k < s.size(); ++k) s[k] = (char)model_toupper(s[k]);
    return s;
}
inline std::string bbLower(std::string s) {
    for (size_t k = 0; k < s.size(); ++k) s[k] = (char)model_tolower(s[k]);
    return s;
}
inline std::string bbTrim(std::string s) {
    int n = 0, p = (int)s.size();
    while (n < (int)s.size() && !model_isgraph(s[n])) ++n;
    while (p > n && !model_isgraph(s[p - 1])) --p;
    return s.substr(n, p - n);
}
inline std::string bbLSet(std::string s, int n) {
    CHKPOS(n);
    if ((int)s.size() > n) return s.substr(0, n);
    while ((int)s.size() < n) s += ' ';
    return s;
}
inline std::string bbRSet(std::string s, int n) {
    CHKPOS(n);
    if ((int)s.size() > n) return s.substr(s.size() - n);
    while ((int)s.size() < n) s = ' ' + s;
    return s;
}
inline std::string bbChr(int n) { return std::string(1, (char)n); }
inline std::string bbHex(int n) {
    char buff[12];
    for (int k = 7; k >= 0; n >>= 4, --k) {
        int t = (n & 15) + '0';
        buff[k] = t > '9' ? t += 'A' - '9' - 1 : t;
    }
    buff[8] = 0;
    return buff;
}
inline std::string bbBin(int n) {
    char buff[36];
    for (int k = 31; k >= 0; n >>= 1, --k) buff[k] = n & 1 ? '1' : '0';
    buff[32] = 0;
    return buff;
}
inline int bbAsc(const std::string &s) { return s.size() ? (s[0] & 255) : -1; }

// ---- MODEL of the VC6 CRT atoi / atof (reference/ has no CRT source) ------------------------------------------------
// atoi = (int)atol; atol accumulates `total = 10 * total + (c - '0')` in a 32-bit long (wraps), skips isspace, takes
// one optional sign.
inline int model_atoi(const char *p) {
    while (*p == ' ' || (*p >= '\t' && *p <= '\r')) ++p;
    int c = (unsigned char)*p++;
    int sign = c;
    if (c == '-' || c == '+') c = (unsigned char)*p++;
    unsigned total = 0;
    while (c >= '0' && c <= '9') {
        total = 10u * total + (unsigned)(c - '0');
        c = (unsigned char)*p++;
    }
    return (int)(sign == '-' ? 0u - total : total);
}
// atof: decimal digits, optional fraction and exponent; no "inf", "nan" or hex.
inline double model_atof(const char *p) {
    const char *s = p;
    while (*s == ' ' || (*s >= '\t' && *s <= '\r')) ++s;
    const char *start = s;
    if (*s == '+' || *s == '-') ++s;
    bool digits = false;
    while (*s >= '0' && *s <= '9') { ++s; digits = true; }
    if (*s == '.') {
        ++s;
        while (*s >= '0' && *s <= '9') { ++s; digits = true; }
    }
    if (!digits) return 0.0;
    if (*s == 'e' || *s == 'E') {
        const char *e = s + 1;
        if (*e == '+' || *e == '-') ++e;
        if (*e >= '0' && *e <= '9') {
            while (*e >= '0' && *e <= '9') ++e;
            s = e;
        }
    }
    return strtod(std::string(start, s).c_str(), nullptr);
}
inline int bbStrToInt(const std::string &s) { return model_atoi(s.c_str()); }
inline float bbStrToFloat(const std::string &s) { return (float)model_atof(s.c_str()); }

// ---- stdutil/stdutil.cpp:139-247 ftoa, with MODELs of _ecvt / _gcvt / _finite / _isnan -------------------------------
// MODEL of the legacy CRT's _fptostr: 17 significant digits of the exact value, then half-up on the next digit only.
struct Ecvt {
    std::string digits;
    int dec = 0, sign = 0;
};
inline Ecvt model_ecvt(double v, int ndigits) {
    Ecvt r;
    r.sign = std::signbit(v) ? 1 : 0;
    v = std::fabs(v);
    if (v == 0.0) {
        r.digits = std::string(ndigits, '0');
        r.dec = 0;
        return r;
    }
    char buf[48];
    snprintf(buf, sizeof buf, "%.16e", v);
    std::string d;
    for (const char *q = buf; *q && *q != 'e'; ++q)
        if (*q != '.') d += *q;
    int e10 = atoi(strchr(buf, 'e') + 1);
    std::string kept = d.substr(0, ndigits);
    bool up = d[ndigits] >= '5';
    if (up) {
        int i = ndigits - 1;
        while (i >= 0 && kept[i] == '9') kept[i--] = '0';
        if (i < 0) {
            kept.insert(kept.begin(), '1');
            kept.pop_back();
            ++e10;
        } else {
            ++kept[i];
        }
    }
    r.digits = kept;
    r.dec = e10 + 1;
    return r;
}
// MODEL of _gcvt(value, ndec, buf): E format when magnitude < -4 or > ndec-1, else F format, trailing zeros removed.
// `e_dot` selects whether a one-digit mantissa in E format is followed by '.' (unknown: see the audit report).
inline std::string model_gcvt(double v, int ndec, bool e_dot = false) {
    Ecvt c = model_ecvt(v, ndec);
    std::string digits = c.digits;
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
    int magnitude = c.dec - 1;
    std::string out = c.sign ? "-" : "";
    if (magnitude < -4 || magnitude > ndec - 1) {
        out += digits[0];
        if (digits.size() > 1) {
            out += '.';
            out += digits.substr(1);
        } else if (e_dot) {
            out += '.';
        }
        char ex[16];
        snprintf(ex, sizeof ex, "e%c%03d", magnitude < 0 ? '-' : '+', std::abs(magnitude));
        return out + ex;
    }
    if (magnitude < 0) {
        out += "0." + std::string(-magnitude - 1, '0') + digits;
    } else if ((int)digits.size() <= magnitude + 1) {
        out += digits + std::string(magnitude + 1 - digits.size(), '0') + ".";
    } else {
        out += digits.substr(0, magnitude + 1) + "." + digits.substr(magnitude + 1);
    }
    return out;
}
inline int _finite(double n) {
    int e;
    const int eMax = 2047;
    int *pn = (int *)&n;
    e = *++pn;
    e = (e >> 20) & eMax;
    return e != eMax;
}
inline int _isnan(double n) {
    int e;
    const int eMax = 2047;
    int *pn = (int *)&n;
    e = *++pn;
    e = (e >> 20) & eMax;
    if (e != 2047) return 0;
    int fHi, fLo;
    fHi = (*pn) & 0xfffff;
    fLo = *--pn;
    return (fHi | fLo) != 0;
}
inline std::string ftoa(float n, bool e_dot = false) {
    static const int digits = 6;
    int eNeg = -4, ePos = 8;
    std::string t;
    int dec, sign;
    if (_finite(n)) {
        Ecvt c = model_ecvt(n, digits);
        t = c.digits;
        dec = c.dec;
        sign = c.sign;
        if (dec <= eNeg + 1 || dec > ePos) {
            return model_gcvt(n, digits, e_dot);
        }
        if (dec <= 0) {
            t = "0." + std::string(-dec, '0') + t;
            dec = 1;
        } else if (dec < digits) {
            t = t.substr(0, dec) + "." + t.substr(dec);
        } else {
            t = t + std::string(dec - digits, '0') + ".0";
            dec += dec - digits;
        }
        int dp1 = dec + 1, p = (int)t.length();
        while (--p > dp1 && t[p] == '0')
            ;
        t = std::string(t, 0, ++p);
        return sign ? "-" + t : t;
    }
    if (_isnan(n)) return "NaN";
    if (n > 0.0) return "Infinity";
    if (n < 0.0) return "-Infinity";
    abort();
}

// ---- x87 FISTP with the control word the runtime sets (_RC_NEAR): the real instruction, run on the host ----------------
inline int fistp(float v) {
#if defined(__x86_64__) || defined(__i386__)
    int out;
    asm volatile("flds %1\n\tfistpl %0" : "=m"(out) : "m"(v) : "st");
    return out;
#else
    (void)v;
    return 0;
#endif
}

} // namespace ref
