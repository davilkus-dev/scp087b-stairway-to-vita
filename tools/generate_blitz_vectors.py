#!/usr/bin/env python3
"""Emit a C++17 fixture derived from the Blitz3D sources cited by D-115."""

import argparse
from decimal import Decimal, ROUND_HALF_UP
import math
from pathlib import Path
import re
import struct


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def from_bits(word):
    return struct.unpack("<f", struct.pack("<I", word))[0]


def f32(value):
    return from_bits(bits(value))


def seed_state(seed):
    return (seed & 0x7fffffff) or 1


def draw(state):
    # Equivalent to the Schrage step in bbruntime/bbmath.cpp:29-33.
    state = state * 48271 % 2147483647
    return state, ((state & 65535) + 0.5) / 65536


def rand(state, first, last):
    low, high = sorted((first, last))
    state, unit = draw(state)
    return state, low + int(f32(unit * f32(high - low + 1)))


def rnd(state, first, last):
    state, unit = draw(state)
    first, last = f32(first), f32(last)
    return state, f32(first + f32(unit * f32(last - first)))


def to_int(value):
    # x87 FISTP with _RC_NEAR and the invalid-operation exception masked.
    if math.isfinite(value):
        result = round(value)
        if -(1 << 31) <= result < 1 << 31:
            return result
    return -(1 << 31)


def mid(value, start, count):
    if start < 1:
        raise ValueError("Blitz string offsets are one-based")
    return value[start - 1:] if count < 0 else value[start - 1:start - 1 + count]


def instr(value, needle, start):
    if start < 1:
        raise ValueError("Blitz string offsets are one-based")
    return value.find(needle, start - 1) + 1


def trim(value):
    # bbTrim uses isgraph in the C locale.
    unprintable = bytes([*range(0x21), *range(0x7f, 0x100)])
    return value.strip(unprintable)


def string_to_int(value):
    match = re.match(rb"[\t\n\v\f\r ]*([+-]?[0-9]+)", value)
    return int(match[1]) if match else 0


def string_to_float(value):
    match = re.match(rb"[\t\n\v\f\r ]*([+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)", value)
    return f32(float(match[1])) if match else 0.0


def float_to_string(value):
    # stdutil/stdutil.cpp:187-247, with legacy CRT six-digit decimal rounding.
    if math.isnan(value):
        return b"NaN"
    sign = "-" if math.copysign(1.0, value) < 0 else ""
    if math.isinf(value):
        return (sign + "Infinity").encode("ascii")
    exact = Decimal.from_float(abs(value))
    exponent = exact.adjusted() if value else 0
    rounded = exact.quantize(Decimal((0, (1,), exponent - 5)), rounding=ROUND_HALF_UP)
    exponent = rounded.adjusted() if value else 0
    if exponent < -4 or exponent >= 8:
        mantissa = format(rounded.scaleb(-exponent), "f").rstrip("0").rstrip(".")
        return f"{sign}{mantissa}e{exponent:+04d}".encode("ascii")
    fixed = format(rounded, "f")
    fixed = fixed.rstrip("0").rstrip(".") if "." in fixed else fixed
    if "." not in fixed:
        fixed += ".0"
    return (sign + fixed).encode("ascii")


def word(value):
    return f"0x{value & 0xffffffff:08x}u"


def decimal_int(value):
    return "(-2147483647 - 1)" if value == -(1 << 31) else str(value)


def byte_text(value):
    escaped = "".join(chr(byte) if 0x20 <= byte <= 0x7e and byte not in (34, 92)
                      else f"\\{byte:03o}" for byte in value)
    return f'{{"{escaped}", {len(value)}}}'


def table(type_name, name, rows):
    return (f"inline constexpr {type_name} {name}[] = {{\n"
            + "".join("    {" + ", ".join(row) + "},\n" for row in rows)
            + "};\n")


def rng_rows():
    # Seeding resets the stream. Rand and Rnd consume the same state, even for equal bounds.
    state = 0x1234
    for seed in (None, 0, -1, -2147483648, -12345, 1, 12345, 2147483647):
        if seed is not None:
            state = seed_state(seed)
            yield "RngOp::Seed", word(seed), "0u", "0u", word(state)
        state, expected = rand(state, 6, -3)
        yield "RngOp::Rand", word(6), word(-3), word(expected), word(state)
        state, expected = rnd(state, 2.25, -1.5)
        yield "RngOp::Rnd", word(bits(2.25)), word(bits(-1.5)), word(bits(expected)), word(state)
        state, expected = rand(state, -4, -4)
        yield "RngOp::Rand", word(-4), word(-4), word(expected), word(state)
        state, expected = rnd(state, -0.5, -0.5)
        yield "RngOp::Rnd", word(bits(-0.5)), word(bits(-0.5)), word(bits(expected)), word(state)
        state, expected = rand(state, 0, 63)
        yield "RngOp::Rand", "0u", word(63), word(expected), word(state)


def rounding_rows():
    inputs = {bits(x) for x in (0.0, -0.0, -1.1, 1.1, -2147483648, 2147483520, 2147483648,
                              math.inf, -math.inf, math.nan)}
    for value in (-3.5, -2.5, -1.5, -0.5, 0.5, 1.5, 2.5, 3.5):
        tie = bits(value)
        inputs.update((tie - 1, tie, tie + 1))
    return ((word(x), decimal_int(to_int(from_bits(x)))) for x in sorted(inputs))


def signed_integer_float(fn, value):
    return math.copysign(0.0, value) if fn(value) == 0 else fn(value)


def math_tables():
    dtor, rtod = f32(math.pi / 180), f32(180 / math.pi)
    angles = (-180.0, -90.0, -30.0, 0.0, 30.0, 45.0, 90.0, 180.0)
    values = (-3.75, -0.5, -0.0, 0.0, 0.5, 3.75)
    atan_pairs = ((0.0, 1.0), (1.0, 0.0), (-1.0, 0.0), (1.0, 1.0), (1.0, -1.0),
                  (-1.0, -1.0), (-1.0, 1.0))
    yield table("Binary", "kAtan2", ((word(bits(y)), word(bits(x)),
                                    word(bits(f32(math.atan2(y, x)) * rtod))) for y, x in atan_pairs))
    for name, fn in (("Sin", math.sin), ("Cos", math.cos)):
        yield table("Unary", "k" + name, ((word(bits(x)), word(bits(fn(f32(x * dtor))))) for x in angles))
    for name, fn in (("Floor", math.floor), ("Ceil", math.ceil)):
        yield table("Unary", "k" + name, ((word(bits(x)), word(bits(signed_integer_float(fn, x)))) for x in values))
    for axis in ("Pitch", "Yaw", "Roll"):
        rows = []
        for angle in (0.0, -0.5, 1.0, 1.75):
            c, s = math.cos(angle), math.sin(angle)
            columns = {
                "Pitch": (1, 0, 0, 0, c, s, 0, -s, c),
                "Yaw": (c, 0, s, 0, 1, 0, -s, 0, c),
                "Roll": (c, s, 0, -s, c, 0, 0, 0, 1),
            }
            rows.append((word(bits(angle)), "{" + ", ".join(word(bits(x)) for x in columns[axis]) + "}"))
        yield table("Rotation", "k" + axis + "Matrix", rows)


def string_tables():
    cases = ((b"", 1, -1), (b"ABC", 2, -1), (b"ABC", 1, 0), (b"ABC", 5, 7),
             (b"ABC", 3, 1), (b"A\x00C", 2, 2))
    yield table("Mid", "kMid", ((byte_text(s), str(i), str(n), byte_text(mid(s, i, n))) for s, i, n in cases))
    searches = ((b"", b"", 1), (b"abab", b"ab", 2), (b"abab", b"x", 1), (b"abc", b"", 4),
                (b"abc", b"", 5), (b"A\x00C", b"\x00", 1))
    yield table("Instr", "kInstr", ((byte_text(s), byte_text(part), str(i), str(instr(s, part, i)))
                                    for s, part, i in searches))
    sizes = ((b"", 0), (b"abcd", 0), (b"abcd", 2), (b"abcd", 6), (b"A\x00C", 2))
    for name, fn in (("Left", lambda s, n: s[:n]), ("Right", lambda s, n: s[-n:] if n else b"")):
        yield table("SizedString", "k" + name, ((byte_text(s), str(n), byte_text(fn(s, n))) for s, n in sizes))
    texts = (b"", b"\t \r\n", b"\tAb C \n", b"\x80Az\x00aZ\xff")
    for name, fn in (("Trim", trim), ("Upper", bytes.upper), ("Lower", bytes.lower)):
        yield table("String", "k" + name, ((byte_text(s), byte_text(fn(s))) for s in texts))
    ints = (b"", b"words", b"  +42 points", b"\t-0032", b"12\x0034", b"2147483647", b"-2147483648")
    yield table("StringToInt", "kStringToInt", ((byte_text(s), decimal_int(string_to_int(s))) for s in ints))
    floats = (b"", b"words", b" -.5e2!", b"+1.25", b" -0.0", b"1.25e+", b"9.99e-5", b"2.5\x00e3")
    yield table("StringToFloat", "kStringToFloat", ((byte_text(s), word(bits(string_to_float(s)))) for s in floats))
    yield table("IntToString", "kIntToString", ((decimal_int(n), byte_text(str(n).encode("ascii")))
                                               for n in (0, 42, -42, 2147483647, -2147483648)))
    numbers = (0.0, -0.0, 12.0, -0.25, 1.234567, 123456.5, 0.001, 0.0001, 0.00001,
               10000000, 100000000, -1.5e12, math.inf, -math.inf, math.nan)
    yield table("FloatToString", "kFloatToString", ((word(bits(n)), byte_text(float_to_string(f32(n)))) for n in numbers))


def generate():
    declaration = """// Generated by tools/generate_blitz_vectors.py. Do not edit.
#pragma once

#include <cstdint>
#include <string_view>

namespace blitz_vectors {

enum class RngOp { Seed, Rand, Rnd };
struct Rng { RngOp op; std::uint32_t a, b, result, state; };
struct FloatToInt { std::uint32_t value; std::int32_t expected; };
struct Unary { std::uint32_t value, expected; };
struct Binary { std::uint32_t a, b, expected; };
struct Rotation { std::uint32_t radians, expected[9]; };
struct Mid { std::string_view value; int start, count; std::string_view expected; };
struct Instr { std::string_view value, needle; int start, expected; };
struct SizedString { std::string_view value; int size; std::string_view expected; };
struct String { std::string_view value, expected; };
struct StringToInt { std::string_view value; std::int32_t expected; };
struct StringToFloat { std::string_view value; std::uint32_t expected; };
struct IntToString { std::int32_t value; std::string_view expected; };
struct FloatToString { std::uint32_t value; std::string_view expected; };

inline constexpr float kAngleTolerance = 0.00002f;
inline constexpr float kMatrixTolerance = 0.000002f;
"""
    tables = [table("Rng", "kRng", rng_rows()), table("FloatToInt", "kFloatToInt", rounding_rows()),
              *math_tables(), *string_tables()]
    return declaration + "\n" + "\n".join(tables) + "\n} // namespace blitz_vectors\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, help="write a header to this path, or emit to stdout")
    args = parser.parse_args()
    result = generate()
    if args.output:
        args.output.write_bytes(result.encode("ascii"))
    else:
        print(result, end="")


if __name__ == "__main__":
    main()
