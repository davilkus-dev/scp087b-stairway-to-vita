#include "blitz_primitives.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace core::blitz {
namespace {

constexpr float kRadiansPerDegree = 0.0174532925199432957692369076848861f;
constexpr float kDegreesPerRadian = 57.2957795130823208767981548141052f;

std::size_t Offset(int start) {
    if (start < 1) {
        throw std::out_of_range("Blitz string offset must be greater than zero");
    }
    return static_cast<std::size_t>(start - 1);
}

std::size_t Length(int size) {
    if (size < 0) {
        throw std::out_of_range("Blitz string length must be nonnegative");
    }
    return static_cast<std::size_t>(size);
}

bool IsGraphical(char byte) {
    return byte >= '!' && byte <= '~';
}

} // namespace

// bbruntime/bbmath.cpp:28-55, including the default seed from math_create.
void Random::Seed(std::int32_t seed) {
    const std::int32_t masked = seed & 0x7fffffff;
    state_ = masked == 0 ? 1 : masked;
}

std::int32_t Random::SeedValue() const {
    return state_;
}

float Random::Unit() {
    state_ = 48271 * (state_ % 44488) - 3399 * (state_ / 44488);
    if (state_ < 0) {
        state_ += 2147483647;
    }
    return (static_cast<float>(state_ & 65535) + 0.5f) / 65536.0f;
}

std::int32_t Random::Rand(std::int32_t from, std::int32_t to) {
    if (to < from) {
        std::swap(from, to);
    }
    const auto width = static_cast<std::int64_t>(to) - from + 1;
    // The truncating C++ cast here comes from bbRand itself.
    const auto offset = static_cast<std::int64_t>(Unit() * static_cast<float>(width));
    return static_cast<std::int32_t>(from + offset);
}

float Random::Rnd(float from, float to) {
    return Unit() * (to - from) + from;
}

// compiler/exprnode.cpp:237-247 and compiler/codegen_x86/codegen_x86.cpp:393-397.
std::int32_t ToInt(float value) {
    constexpr float kUpperBound = 2147483648.0f;
    if (!std::isfinite(value) || value < -kUpperBound || value >= kUpperBound) {
        return std::numeric_limits<std::int32_t>::min();
    }
    float integral = 0.0f;
    const float fraction = std::modf(value, &integral);
    const auto integer = static_cast<std::int32_t>(integral);
    const float magnitude = std::fabs(fraction);
    if (magnitude > 0.5f || (magnitude == 0.5f && integer % 2 != 0)) {
        return integer + (fraction > 0.0f ? 1 : -1);
    }
    return integer;
}

// bbruntime/bbmath.cpp:11-23, including the float rounding before atan2's degree scale.
float Sin(float degrees) {
    return static_cast<float>(std::sin(static_cast<double>(degrees * kRadiansPerDegree)));
}

float Cos(float degrees) {
    return static_cast<float>(std::cos(static_cast<double>(degrees * kRadiansPerDegree)));
}

float Atan2(float y, float x) {
    return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x))) * kDegreesPerRadian;
}

float Floor(float value) {
    return std::floor(value);
}

float Ceil(float value) {
    return std::ceil(value);
}

// blitz3d/geom.h:450-460.
Matrix PitchMatrix(float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {1, 0, 0, 0, c, s, 0, -s, c};
}

Matrix YawMatrix(float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {c, 0, s, 0, 1, 0, -s, 0, c};
}

Matrix RollMatrix(float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {c, s, 0, -s, c, 0, 0, 0, 1};
}

// bbruntime/bbstring.cpp:15-65. Byte classification follows the C locale.
std::string_view Left(std::string_view value, int size) {
    return value.substr(0, Length(size));
}

std::string_view Right(std::string_view value, int size) {
    return value.substr(value.size() - std::min(value.size(), Length(size)));
}

std::string_view Mid(std::string_view value, int start, int count) {
    return value.substr(std::min(value.size(), Offset(start)),
                        count < 0 ? std::string_view::npos : static_cast<std::size_t>(count));
}

std::size_t Instr(std::string_view value, std::string_view needle, int start) {
    const auto position = value.find(needle, Offset(start));
    return position == std::string_view::npos ? 0 : position + 1;
}

std::string_view Trim(std::string_view value) {
    while (!value.empty() && !IsGraphical(value.front())) {
        value.remove_prefix(1);
    }
    while (!value.empty() && !IsGraphical(value.back())) {
        value.remove_suffix(1);
    }
    return value;
}

std::string Upper(std::string_view value) {
    std::string result(value);
    for (char &byte : result) {
        if (byte >= 'a' && byte <= 'z') {
            byte -= 'a' - 'A';
        }
    }
    return result;
}

std::string Lower(std::string_view value) {
    std::string result(value);
    for (char &byte : result) {
        if (byte >= 'A' && byte <= 'Z') {
            byte += 'a' - 'A';
        }
    }
    return result;
}

// bbruntime/basic.cpp:145-161 and stdutil/stdutil.cpp:139-149.
std::int32_t StringToInt(std::string_view value) {
    const std::string terminated(value);
    const long parsed = std::strtol(terminated.c_str(), nullptr, 10);
    return static_cast<std::int32_t>(std::clamp(parsed, static_cast<long>(INT32_MIN), static_cast<long>(INT32_MAX)));
}

float StringToFloat(std::string_view value) {
    const std::string terminated(value);
    return static_cast<float>(std::strtod(terminated.c_str(), nullptr));
}

std::string IntToString(std::int32_t value) {
    return std::to_string(value);
}

// stdutil/stdutil.cpp:187-247. Recreate the legacy CRT's six significant digits,
// fixed/scientific cutoff and spellings in the C locale.
std::string FloatToString(float value) {
    if (std::isnan(value)) {
        return "NaN";
    }
    const char *sign = std::signbit(value) ? "-" : "";
    if (std::isinf(value)) {
        return std::string(sign) + "Infinity";
    }
    if (value == 0.0f) {
        return std::string(sign) + "0.0";
    }

    // Read one guard digit from a decimal representation of the exact binary32 input.
    char normalized[32]{};
    std::snprintf(normalized, sizeof(normalized), "%.16e", std::fabs(static_cast<double>(value)));
    const char *separator = std::strchr(normalized, 'e');
    if (separator != normalized + 18) {
        throw std::runtime_error("Blitz float formatting requires C-locale scientific notation");
    }
    int exponent = std::atoi(separator + 1);
    int significand = normalized[0] - '0';
    for (int i = 2; i < 7; ++i) {
        significand = significand * 10 + normalized[i] - '0';
    }
    if (normalized[7] >= '5') {
        ++significand;
    }
    if (significand == 1000000) {
        significand = 100000;
        ++exponent;
    }

    std::string digits = std::to_string(significand);
    if (exponent < -4 || exponent >= 8) {
        while (digits.back() == '0') {
            digits.pop_back();
        }
        if (digits.size() > 1) {
            digits.insert(1, 1, '.');
        }
        char suffix[16];
        std::snprintf(suffix, sizeof(suffix), "e%+04d", exponent);
        return sign + digits + suffix;
    }

    const int decimalPoint = exponent + 1;
    if (decimalPoint <= 0) {
        digits = "0." + std::string(static_cast<std::size_t>(-decimalPoint), '0') + digits;
    } else if (decimalPoint < 6) {
        digits.insert(static_cast<std::size_t>(decimalPoint), 1, '.');
    } else {
        digits.append(static_cast<std::size_t>(decimalPoint - 6), '0');
        digits += ".0";
    }
    const auto point = digits.find('.');
    while (digits.size() > point + 2 && digits.back() == '0') {
        digits.pop_back();
    }
    return sign + digits;
}

} // namespace core::blitz
