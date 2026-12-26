"""D-197, saving between floors: the two files of a saved run (src/core/run_save.cpp).

The C++ file is compiled for the host with tests/run_save_harness.cpp (src/core is plain C++; the game itself is never
built for a host, D-110), once with warnings as errors and once with AddressSanitizer and UBSan. The bytes are checked
against an INDEPENDENT Python encoder written here from the layout in run_save.h with `struct` and `zlib.crc32`; the
long loops (every byte, every cut, a torn write at every step, random sequences) run inside the harness.
"""
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import test_save_data as settings_file  # noqa: E402  (its Python encoder of save_a.bin / save_b.bin)

SRC = ROOT / 'src'
CXX = shutil.which('g++') or shutil.which('c++') or shutil.which('clang++')
FILE_SIZE, HEADER_SIZE, CAPACITY = 8192, 32, 8160
WARNINGS = ['-Wall', '-Wextra', '-Wpedantic', '-Wshadow', '-Werror']
SANITIZE = ['-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all']


def py_encode(seq, payload=None, section=0, classic=0, floor=0):
    """The file of run_save.h packed by hand; payload None is the "no run" mark."""
    body = payload or b''
    kind = 2 if payload is None else 1
    if payload is None:
        section = classic = floor = 0
    header = b'S87R' + struct.pack('<HHIIIHBBBBHI', 1, HEADER_SIZE, FILE_SIZE, 0, seq, len(body), kind, section,
                                   classic, 0, floor, 0)
    blob = bytearray(header + body + bytes(FILE_SIZE - HEADER_SIZE - len(body)))
    struct.pack_into('<I', blob, 12, zlib.crc32(bytes(blob)))
    return bytes(blob)


def payload_of(size, seed):
    return random.Random(seed).randbytes(size)


# (sequence, payload, section, classic, floor)
CASES = [(1, payload_of(1, 1), 0, 0, 0), (2, payload_of(7, 2), 1, 1, 66), (0x01020304, payload_of(4095, 3), 2, 0, 200),
         (0xFFFFFFFF, payload_of(CAPACITY, 4), 255, 255, 65535), (3, bytes(CAPACITY), 1, 0, 1),
         (7, None, 2, 1, 99), (0, None, 0, 0, 0)]


class RunSaveTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        with ThreadPoolExecutor(2) as pool:
            plain = pool.submit(cls.build, 'plain', ['-O2'])
            checked = pool.submit(cls.build, 'sanitized', ['-O1'] + SANITIZE)
            cls.plain, plain_log = plain.result()
            cls.sanitized, cls.sanitize_log = checked.result()
        if cls.plain is None:
            raise RuntimeError(plain_log)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    @classmethod
    def build(cls, name, flags):
        exe = Path(cls.tmp.name) / name
        cmd = [CXX, '-std=c++17', *WARNINGS, *flags, f'-I{SRC}', str(ROOT / 'tests/run_save_harness.cpp'),
               str(SRC / 'core/run_save.cpp'), str(SRC / 'core/save_data.cpp'), '-o', str(exe)]
        result = subprocess.run(cmd, capture_output=True, text=True)
        return (exe, '') if result.returncode == 0 else (None, result.stderr[-6000:])

    def run_lines(self, exe, *lines):
        result = subprocess.run([str(exe)], input='\n'.join(lines) + '\n', capture_output=True, text=True, timeout=300)
        self.assertEqual(result.returncode, 0, result.stderr[-6000:])
        self.assertEqual(result.stderr, '')
        return result.stdout.splitlines()

    def check(self, *lines, sanitized=True):
        """Runs harness checks; every command must end with "ok". Returns the other lines (the counts)."""
        if sanitized and self.sanitized is None:
            self.skipTest('no sanitizer runtime: ' + self.sanitize_log[-300:])
        out = self.run_lines(self.sanitized if sanitized else self.plain, *lines)
        bad = [line for line in out if line.startswith(('FAIL', 'failed'))]
        self.assertEqual(bad, [], '\n'.join(bad))
        self.assertEqual(out.count('ok'), len(lines), out)
        return [line for line in out if line != 'ok']

    def test_the_sanitized_build_exists(self):
        if self.sanitized is None and 'cannot find' in self.sanitize_log:
            self.skipTest('no sanitizer runtime')
        self.assertIsNotNone(self.sanitized, self.sanitize_log)

    # --- the format ------------------------------------------------------------------------------------------------

    def test_encode_matches_the_independent_encoder_and_decodes_back(self):
        for exe in filter(None, (self.plain, self.sanitized)):
            lines = [f'encode {seq} {s} {c} {f} {"-" if p is None else p.hex()}' for seq, p, s, c, f in CASES]
            blobs = self.run_lines(exe, *lines)
            for (seq, p, s, c, f), got in zip(CASES, blobs):
                want = py_encode(seq, p, s, c, f)
                self.assertEqual(len(want), FILE_SIZE)
                self.assertEqual(got, want.hex(), (seq, None if p is None else len(p)))
            answers = self.run_lines(exe, *(f'decode {b}' for b in blobs))
            for (seq, p, s, c, f), got in zip(CASES, answers):
                if p is None:
                    self.assertEqual(got, f'no run|{seq}|0|0|0|0|')
                else:
                    self.assertEqual(got, f'a run|{seq}|{s}|{c}|{f}|{len(p)}|{p.hex()}')

    def test_payload_sizes_outside_the_file_are_refused(self):
        out = self.run_lines(self.sanitized or self.plain, 'encode 1 0 0 0 ' + bytes(CAPACITY + 1).hex())
        self.assertEqual(out, ['refused'])

    # --- damaged bytes ---------------------------------------------------------------------------------------------

    def samples(self):
        return [py_encode(5, payload_of(CAPACITY, 9), 1, 1, 66), py_encode(6, payload_of(1, 10), 2, 0, 3),
                py_encode(7)]

    def test_every_byte_flipped_is_damaged(self):
        full, _, mark = self.samples()
        out = self.check(f'corrupt {full.hex()}', sanitized=False)
        out += self.check(f'corrupt {mark.hex()}', sanitized=False)
        self.assertEqual(out, [f'flips={5 * FILE_SIZE}'] * 2)

    def test_every_byte_flipped_under_the_sanitizers(self):
        self.assertEqual(self.check(f'corrupt {self.samples()[1].hex()}'), [f'flips={5 * FILE_SIZE}'])

    def test_every_length_cut_is_damaged_and_longer_files_are_read(self):
        full, one, mark = self.samples()
        self.assertEqual(self.check(f'truncate {full.hex()}'), [f'cuts={FILE_SIZE}'])
        self.assertEqual(self.check(f'truncate {one.hex()}', f'truncate {mark.hex()}', sanitized=False),
                         [f'cuts={FILE_SIZE}'] * 2)

    def test_random_bytes_and_random_sealed_headers(self):
        out = self.check('fuzz 1 3000')
        print('\n  run_save fuzz:', out[-1], end=' ', file=sys.stderr)

    def test_another_version_with_a_right_crc(self):
        self.assertEqual(self.check('version'), ['others=20'])

    # --- the two slots ---------------------------------------------------------------------------------------------

    def test_slots_in_turn_drop_and_unreadable_files(self):
        self.assertEqual(self.check('slots'), ['slots'])

    def test_power_cut_at_every_write(self):
        self.check('torn 0')

    def test_power_cut_at_every_length(self):
        out = self.check('torn 1', sanitized=False)
        self.assertGreater(int(out[0].split('=')[1]), 3 * FILE_SIZE)

    def test_a_write_reported_as_failed(self):
        out = self.check('reported')
        self.assertGreater(int(out[0].split('=')[1]), 500)

    def test_random_sequences_against_a_model(self):
        out = self.check(*(f'random {seed} 1500' for seed in (1, 2, 3, 4)))
        out += self.check(*(f'random {seed} 2500' for seed in (5, 6, 7, 8)), sanitized=False)
        self.assertEqual(len(out), 8)

    # --- the game's side -------------------------------------------------------------------------------------------

    def test_run_save_state_and_its_sink(self):
        self.assertEqual(self.check('memory'), ['state'])

    def test_the_saves_of_1_0_0_and_1_1_0_are_left_alone(self):
        for a, b, newest, seq in ((settings_file.sample(deaths=5), settings_file.sample(deaths=6), 1, 8),
                                  (settings_file.sample(classicBalance=0), settings_file.DEFAULTS, 0, 7)):
            seq_a, seq_b = (seq - 1, seq) if newest == 1 else (seq, seq - 1)
            file_a, file_b = settings_file.py_encode(a, seq_a), settings_file.py_encode(b, seq_b)
            self.assertEqual(len(file_a), 137)
            (line,) = self.check(f'oldsaves {file_a.hex()} {file_b.hex()}')
            _, slot, got_seq, blob = line.split()
            self.assertEqual((int(slot), int(got_seq)), (newest, seq))
            self.assertEqual(blob, (file_b if newest == 1 else file_a).hex())

    def test_the_file_names_differ(self):
        platform = (SRC / 'platform/save_data.cpp').read_text()
        self.assertIn('"savedata0:/save_a.bin", "savedata0:/save_b.bin"', platform)
        header = (SRC / 'core/save_data.h').read_text()
        self.assertIn('kVersion = 1;', header)
        self.assertNotIn('run_a', header)
        for path in ('core/run_save.h', 'core/run_save.cpp'):
            self.assertNotIn('<psp2', (SRC / path).read_text())
            self.assertNotIn('save_a.bin"', (SRC / path).read_text())


if __name__ == '__main__':
    unittest.main()
