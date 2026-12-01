import math
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "tools/generate_blitz_vectors.py"
sys.path.insert(0, str(TOOL.parent))
import generate_blitz_vectors as vectors


class TestBlitzVectors(unittest.TestCase):
    def test_seed_mask_and_schrage_known_states(self):
        self.assertEqual([vectors.seed_state(seed) for seed in (0, -1, -2147483648, -12345)],
                         [1, 2147483647, 1, 2147471303])
        self.assertEqual(vectors.draw(1), (48271, 48271.5 / 65536))
        self.assertEqual(vectors.draw(48271)[0], 182605794)
        self.assertEqual(vectors.draw(182605794)[0], 1291394886)
        self.assertEqual(vectors.draw(2147483647), (0, 0.5 / 65536))

    def test_rng_mixed_calls_equal_and_reversed_bounds(self):
        state, first = vectors.rand(1, 6, -3)
        self.assertEqual((state, first), (48271, 4))
        state, second = vectors.rnd(state, 0.0, 1.0)
        self.assertEqual(state, 182605794)
        self.assertEqual(second, (22498 + 0.5) / 65536)
        self.assertEqual(vectors.rand(state, -4, -4), (1291394886, -4))

    def test_nearest_even_ties_and_neighbors(self):
        self.assertEqual([vectors.to_int(x) for x in (-3.5, -2.5, -1.5, -0.5, 0.5, 1.5, 2.5, 3.5)],
                         [-4, -2, -2, 0, 0, 2, 2, 4])
        self.assertEqual(vectors.to_int(vectors.from_bits(0x3effffff)), 0)
        self.assertEqual(vectors.to_int(vectors.from_bits(0x3f000001)), 1)
        self.assertEqual(vectors.to_int(vectors.from_bits(0xbf000001)), -1)
        self.assertEqual(vectors.to_int(2147483520.0), 2147483520)
        for invalid in (2147483648.0, -2147483904.0, math.inf, math.nan):
            self.assertEqual(vectors.to_int(invalid), -2147483648)

    def test_math_tables_have_known_basis_and_exact_zero_bits(self):
        text = "\n".join(vectors.math_tables())
        self.assertIn("{0x3f800000u, 0x00000000u, 0x42b40000u}", text)  # atan2(1, 0) = 90°
        self.assertIn("{0xbf000000u, 0x80000000u}", text)  # ceil(-0.5) = -0.0
        self.assertIn("{0x00000000u, {0x3f800000u, 0x00000000u, 0x00000000u,", text)  # pitch(0)

    def test_string_indices_and_bytes(self):
        self.assertEqual(vectors.mid(b"A\0C", 2, -1), b"\0C")
        self.assertEqual(vectors.mid(b"abc", 9, 2), b"")
        self.assertEqual(vectors.instr(b"abab", b"ab", 2), 3)
        self.assertEqual(vectors.instr(b"abc", b"", 5), 0)
        with self.assertRaises(ValueError):
            vectors.mid(b"abc", 0, 1)
        self.assertEqual(vectors.trim(b"\t \x80Az\x00aZ\xff\n"), b"Az\x00aZ")
        self.assertEqual(vectors.byte_text(b'A\x00"\\'), r'{"A\000\042\134", 4}')

    def test_numeric_string_cases(self):
        self.assertEqual(vectors.string_to_int(b" +42 text"), 42)
        self.assertEqual(vectors.string_to_int(b"12\x0034"), 12)
        self.assertEqual(vectors.string_to_float(b" -.5e2suffix"), -50.0)
        self.assertEqual(vectors.bits(vectors.string_to_float(b"-0.0")), 0x80000000)
        for value, expected in ((0.0, b"0.0"), (-0.0, b"-0.0"), (12.0, b"12.0"), (123456.5, b"123457.0"),
                                (1e-4, b"0.0001"), (1e-5, b"1e-005"), (1e7, b"10000000.0"),
                                (1e8, b"1e+008"), (-math.inf, b"-Infinity"), (math.nan, b"NaN")):
            self.assertEqual(vectors.float_to_string(vectors.f32(value)), expected)

    def test_cli_emits_stable_ascii_header(self):
        expected = vectors.generate().encode("ascii")
        with tempfile.TemporaryDirectory() as directory:
            header = Path(directory) / "blitz_vectors.h"
            subprocess.run([sys.executable, str(TOOL), "--output", str(header)], check=True)
            self.assertEqual(header.read_bytes(), expected)
            self.assertEqual(subprocess.check_output([sys.executable, str(TOOL)]), expected)
        self.assertEqual(expected.count(b"[] = {"), 21)
