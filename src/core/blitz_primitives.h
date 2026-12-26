#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace core::blitz {

class Random {
  public:
    void Seed(std::int32_t seed);
    std::int32_t SeedValue() const;
    void Restore(std::int32_t seedValue) { state_ = seedValue; } // D-197: what SeedValue() gave, unchanged
    std::int32_t Rand(std::int32_t from, std::int32_t to = 1);
    float Rnd(float from, float to = 0.0f);

  private:
    float Unit();
    std::int32_t state_ = 0x1234;
};

// FISTP's masked invalid conversion returns INT32_MIN.
std::int32_t ToInt(float value);

float Sin(float degrees);
float Cos(float degrees);
float Atan2(float y, float x);
float Floor(float value);
float Ceil(float value);

using Matrix = std::array<float, 9>; // The i, j and k columns in Blitz order.
Matrix PitchMatrix(float radians);
Matrix YawMatrix(float radians);
Matrix RollMatrix(float radians);

// Slices borrow the input bytes. Offsets are one-based and negative sizes for Mid take the rest.
std::string_view Left(std::string_view value, int size);
std::string_view Right(std::string_view value, int size);
std::string_view Mid(std::string_view value, int start, int count = -1);
std::size_t Instr(std::string_view value, std::string_view needle, int start = 1);
std::string_view Trim(std::string_view value);
std::string Upper(std::string_view value);
std::string Lower(std::string_view value);

std::int32_t StringToInt(std::string_view value);
float StringToFloat(std::string_view value);
std::string IntToString(std::int32_t value);
std::string FloatToString(float value);

} // namespace core::blitz
