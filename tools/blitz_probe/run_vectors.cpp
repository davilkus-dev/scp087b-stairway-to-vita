#include "run_vectors.h"
#include "blitz_vectors.h"
#include "core/blitz_primitives.h"

#include <cinttypes>
#include <cmath>
#include <cstring>
#include <exception>

namespace {

namespace blitz = core::blitz;
namespace vectors = blitz_vectors;

template <class T> T FromWord(std::uint32_t bits) {
    static_assert(sizeof(T) == sizeof(bits));
    T value;
    std::memcpy(&value, &bits, sizeof(bits));
    return value;
}

std::uint32_t FloatBits(float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

class Checks {
  public:
    explicit Checks(std::FILE *log) : log_(log) {}

    template <class Row, std::size_t N, class Match> void Table(const char *name, const Row (&rows)[N], Match match) {
        unsigned passed = 0;
        for (std::size_t i = 0; i < N; ++i) {
            try {
                if (match(rows[i])) {
                    ++passed;
                    continue;
                }
            } catch (const std::exception &error) {
                std::fprintf(log_, "  exception: %s\n", error.what());
            }
            std::fprintf(log_, "FAIL %s case=%zu\n", name, i + 1);
        }
        total_ += N;
        passed_ += passed;
        std::fprintf(log_, "%s %u/%zu\n", name, passed, N);
    }

    bool Int(std::int64_t actual, std::int64_t expected) const {
        if (actual == expected) {
            return true;
        }
        std::fprintf(log_, "  got %" PRId64 ", expected %" PRId64 "\n", actual, expected);
        return false;
    }

    bool Word(std::uint32_t actual, std::uint32_t expected) const {
        if (actual == expected) {
            return true;
        }
        std::fprintf(log_, "  got 0x%08" PRIx32 ", expected 0x%08" PRIx32 "\n", actual, expected);
        return false;
    }

    bool Near(float actual, std::uint32_t expectedBits, float tolerance) const {
        if (std::fabs(actual - FromWord<float>(expectedBits)) <= tolerance) {
            return true;
        }
        std::fprintf(log_, "  tolerance=%g\n", static_cast<double>(tolerance));
        return Word(FloatBits(actual), expectedBits);
    }

    bool Bytes(std::string_view actual, std::string_view expected) const {
        if (actual == expected) {
            return true;
        }
        PrintBytes("got", actual);
        PrintBytes("expected", expected);
        return false;
    }

    template <std::size_t N, class Function>
    void Unary(const char *name, const vectors::Unary (&rows)[N], Function run, float tolerance = 0.0f) {
        Table(name, rows, [&](const auto &row) {
            const float actual = run(FromWord<float>(row.value));
            return tolerance == 0.0f ? Word(FloatBits(actual), row.expected) : Near(actual, row.expected, tolerance);
        });
    }

    template <std::size_t N, class Function>
    void Rotations(const char *name, const vectors::Rotation (&rows)[N], Function run) {
        Table(name, rows, [&](const auto &row) {
            const auto actual = run(FromWord<float>(row.radians));
            for (std::size_t i = 0; i < actual.size(); ++i) {
                if (!Near(actual[i], row.expected[i], vectors::kMatrixTolerance)) {
                    std::fprintf(log_, "  matrix component=%zu\n", i);
                    return false;
                }
            }
            return true;
        });
    }

    bool Finish() const {
        const bool passed = passed_ == total_;
        std::fprintf(log_, "%s %u/%u\n", passed ? "PASS" : "FAIL", passed_, total_);
        return passed;
    }

  private:
    void PrintBytes(const char *label, std::string_view bytes) const {
        std::fprintf(log_, "  %s bytes:", label);
        for (unsigned char byte : bytes) {
            std::fprintf(log_, " %02x", static_cast<unsigned>(byte));
        }
        std::fputc('\n', log_);
    }

    std::FILE *log_;
    unsigned total_ = 0;
    unsigned passed_ = 0;
};

} // namespace

bool RunBlitzVectors(std::FILE *log) {
    Checks checks(log);
    blitz::Random random;
    checks.Table("RNG", vectors::kRng, [&](const auto &row) {
        std::uint32_t result = 0;
        switch (row.op) {
        case vectors::RngOp::Seed:
            random.Seed(FromWord<std::int32_t>(row.a));
            break;
        case vectors::RngOp::Rand:
            result =
                static_cast<std::uint32_t>(random.Rand(FromWord<std::int32_t>(row.a), FromWord<std::int32_t>(row.b)));
            break;
        case vectors::RngOp::Rnd:
            result = FloatBits(random.Rnd(FromWord<float>(row.a), FromWord<float>(row.b)));
            break;
        }
        const bool output = checks.Word(result, row.result);
        const bool state = checks.Word(static_cast<std::uint32_t>(random.SeedValue()), row.state);
        return output && state;
    });
    checks.Table("ToInt", vectors::kFloatToInt,
                 [&](const auto &row) { return checks.Int(blitz::ToInt(FromWord<float>(row.value)), row.expected); });
    checks.Unary("Sin", vectors::kSin, blitz::Sin, vectors::kAngleTolerance);
    checks.Unary("Cos", vectors::kCos, blitz::Cos, vectors::kAngleTolerance);
    checks.Unary("Floor", vectors::kFloor, blitz::Floor);
    checks.Unary("Ceil", vectors::kCeil, blitz::Ceil);
    checks.Table("Atan2", vectors::kAtan2, [&](const auto &row) {
        return checks.Near(blitz::Atan2(FromWord<float>(row.a), FromWord<float>(row.b)), row.expected,
                           vectors::kAngleTolerance);
    });
    checks.Rotations("PitchMatrix", vectors::kPitchMatrix, blitz::PitchMatrix);
    checks.Rotations("YawMatrix", vectors::kYawMatrix, blitz::YawMatrix);
    checks.Rotations("RollMatrix", vectors::kRollMatrix, blitz::RollMatrix);
    checks.Table("Left", vectors::kLeft,
                 [&](const auto &row) { return checks.Bytes(blitz::Left(row.value, row.size), row.expected); });
    checks.Table("Right", vectors::kRight,
                 [&](const auto &row) { return checks.Bytes(blitz::Right(row.value, row.size), row.expected); });
    checks.Table("Mid", vectors::kMid, [&](const auto &row) {
        return checks.Bytes(blitz::Mid(row.value, row.start, row.count), row.expected);
    });
    checks.Table("Instr", vectors::kInstr, [&](const auto &row) {
        return checks.Int(blitz::Instr(row.value, row.needle, row.start), row.expected);
    });
    checks.Table("Trim", vectors::kTrim,
                 [&](const auto &row) { return checks.Bytes(blitz::Trim(row.value), row.expected); });
    checks.Table("Upper", vectors::kUpper,
                 [&](const auto &row) { return checks.Bytes(blitz::Upper(row.value), row.expected); });
    checks.Table("Lower", vectors::kLower,
                 [&](const auto &row) { return checks.Bytes(blitz::Lower(row.value), row.expected); });
    checks.Table("StringToInt", vectors::kStringToInt,
                 [&](const auto &row) { return checks.Int(blitz::StringToInt(row.value), row.expected); });
    checks.Table("StringToFloat", vectors::kStringToFloat, [&](const auto &row) {
        return checks.Word(FloatBits(blitz::StringToFloat(row.value)), row.expected);
    });
    checks.Table("IntToString", vectors::kIntToString,
                 [&](const auto &row) { return checks.Bytes(blitz::IntToString(row.value), row.expected); });
    checks.Table("FloatToString", vectors::kFloatToString, [&](const auto &row) {
        return checks.Bytes(blitz::FloatToString(FromWord<float>(row.value)), row.expected);
    });
    return checks.Finish();
}
