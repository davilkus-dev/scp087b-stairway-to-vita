"""The C++ pack reader's rules, proven on host data through its Python port.

tests/pack_reader_port.py repeats src/engine/assets/pack.cpp rule for rule (the reader itself is
never run on a host: no PC build, D-110). Here the port opens the real packs the pipeline writes,
and damaged copies of a small pack, one broken rule at a time; other tests keep the port and the C++
text in step. (M3 step 3.2 removed the M2 boot check from src/main.cpp: the resource loaders and the
read comparison, tests/test_loader_port.py, read every texture, mesh and font entry now.)
"""
import json
import os
import random
import re
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, pack, plan  # noqa: E402
import pack_reader_port as port  # noqa: E402
from pack_reader_port import NOT_FOUND, Status  # noqa: E402

PACK_H = (ROOT / 'src/engine/assets/pack.h').read_text()
PACK_CPP = (ROOT / 'src/engine/assets/pack.cpp').read_text()

# Field offsets (docs/ASSETS.md, "Packs and manifest").
H_MAGIC, H_VERSION, H_SIZE, H_ID, H_COUNT, H_TOC, H_STRINGS, H_STRINGS_SIZE, H_DATA, H_FILE = (
    0, 4, 6, 8, 12, 16, 20, 24, 28, 32)
E_PATH_OFFSET, E_PATH_LEN, E_FLAGS, E_DATA_OFFSET, E_DATA_SIZE = 0, 4, 7, 8, 12


def opened(blob, expected=1, **kw):
    p = port.Pack()
    return p, p.open(port.File(blob, **kw), expected)


def put(blob, offset, value, size=4):
    blob[offset:offset + size] = value.to_bytes(size, 'little')


def get(blob, offset, size=4):
    return int.from_bytes(blob[offset:offset + size], 'little')


def make_blob(tmp, pack_name='game', count=150):
    """A pack with ``count`` + 4 entries (more than two TOC chunks of 64) of mixed sizes,
    including empty ones, and names that are prefixes of each other."""
    items = [('gfx/a', 3, b'x' * 10, 10), ('gfx/a.x', 3, b'y' * 4096, 4096),
             ('gfx/a/b', 4, b'', 0), ('sfx/z', 2, b'z' * 5000, 5000)]
    rng = random.Random(7)
    for i in range(count):
        n = rng.choice((0, 1, 4095, 4096, 4097, 9000))
        items.append((f'gfx/n{i:03d}', i % 6, bytes(rng.randrange(256) for _ in range(n)), n + 3))
    f = Path(tmp) / f'{pack_name}.pak'
    pack.write_pack(f, pack_name, items)
    return bytearray(f.read_bytes()), sorted(items, key=lambda it: it[0])


class TestCrc(unittest.TestCase):
    def test_matches_zlib(self):
        self.assertEqual(port.crc32(b'123456789'), 0xCBF43926)
        self.assertEqual(port.crc32(b''), 0)
        rng = random.Random(3)
        for n in (1, 2, 3, 255, 256, 1000, 4097):
            data = bytes(rng.randrange(256) for _ in range(n))
            self.assertEqual(port.crc32(data), zlib.crc32(data))
            cut = n // 3
            self.assertEqual(port.crc32(data[cut:], port.crc32(data[:cut])), zlib.crc32(data))

    def test_cpp_table_is_the_zlib_polynomial(self):
        self.assertIn('0xEDB88320u', PACK_CPP)
        self.assertIn('0xCBF43926u', PACK_CPP)   # compile-time check of the test vector


class TestRules(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.blob, cls.items = make_blob(cls.tmp.name)
        cls.count = len(cls.items)
        cls.strings_size = get(cls.blob, H_STRINGS_SIZE)
        cls.file_size = len(cls.blob)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def mutated(self, fn):
        b = bytearray(self.blob)
        fn(b)
        return b

    def expect(self, status, blob, expected=1):
        p, got = opened(blob, expected)
        self.assertEqual(got, status, f'{got.name} instead of {status.name}')
        if status != Status.Ok:
            self.assertFalse(p.is_open())
            self.assertIsNone(p.at(0))
            self.assertEqual(p.find(b'gfx/a'), NOT_FOUND)
            self.assertEqual(p.read(0, 1 << 20)[0], Status.NotOpen)
        return p

    def toc(self, i, field):
        return 64 + i * 32 + field

    def test_clean_pack(self):
        p = self.expect(Status.Ok, self.blob)
        self.assertEqual((p.entry_count, p.file_size), (self.count, self.file_size))
        self.assertGreater(self.count, 2 * port.TOC_CHUNK)
        for i, (path, typ, data, src) in enumerate(self.items):
            e = p.at(i)
            self.assertEqual((p.name(i), e['type'], e['data_size'], e['source_size']),
                             (path.encode(), typ, len(data), src))
            self.assertEqual(p.find(path.encode()), i)
            status, got = p.read(i, len(data))
            self.assertEqual((status, got), (Status.Ok, data))
            self.assertEqual(port.crc32(got), e['crc32'])
            if data:
                self.assertEqual(p.read(i, len(data) - 1)[0], Status.BufferTooSmall)
        self.assertIsNone(p.at(self.count))
        self.assertEqual(p.read(self.count, 1 << 20)[0], Status.BadIndex)
        # Absent names, including near misses on both sides of every real name.
        names = [path for path, *_ in self.items]
        for path in names:
            for miss in (path[:-1], path + 'x', path + '/', path.upper(), '/' + path):
                if miss not in names:
                    self.assertEqual(p.find(miss.encode()), NOT_FOUND, miss)
        for miss in ('', 'a', 'gfx', 'zzz', 'gfx/n', 'gfx/n150', '\0'):
            self.assertEqual(p.find(miss.encode()), NOT_FOUND, miss)
        # A path that is a prefix of the next one sorts first ('.' 0x2E, '/' 0x2F).
        self.assertLess(p.find(b'gfx/a'), p.find(b'gfx/a.x'))
        self.assertLess(p.find(b'gfx/a.x'), p.find(b'gfx/a/b'))
        p.close()
        self.assertEqual((p.is_open(), p.entry_count, p.file_size), (False, 0, 0))

    def test_empty_pack(self):
        f = Path(self.tmp.name) / 'empty.pak'
        pack.write_pack(f, 'menu', [])
        p = self.expect(Status.Ok, f.read_bytes(), expected=0)
        self.assertEqual((p.entry_count, p.at(0), p.find(b'a')), (0, None, NOT_FOUND))

    def test_header_rules(self):
        self.expect(Status.BadFileSize, b'')
        self.expect(Status.BadFileSize, self.blob[:10])
        self.expect(Status.BadFileSize, self.blob[:63])
        self.expect(Status.BadFileSize, self.blob + b'x')
        self.expect(Status.BadFileSize, self.blob[:-4096])
        self.expect(Status.BadMagic, self.mutated(lambda b: put(b, H_MAGIC, 0x4B415056 ^ 1)))
        self.expect(Status.BadMagic, bytes(len(self.blob)))
        self.expect(Status.BadVersion, self.mutated(lambda b: put(b, H_VERSION, 2, 2)))
        self.expect(Status.BadVersion, self.mutated(lambda b: put(b, H_VERSION, 0, 2)))
        self.expect(Status.BadHeaderSize, self.mutated(lambda b: put(b, H_SIZE, 65, 2)))
        self.expect(Status.BadHeaderPadding, self.mutated(lambda b: put(b, 63, 1, 1)))
        self.expect(Status.BadHeaderPadding, self.mutated(lambda b: put(b, 40, 1, 1)))
        self.expect(Status.BadPackId, self.blob, expected=2)
        self.expect(Status.BadPackId, self.mutated(lambda b: put(b, H_ID, 4)))
        self.expect(Status.BadFileSize, self.mutated(lambda b: put(b, H_FILE, self.file_size + 4096)))
        self.expect(Status.BadFileSize, self.mutated(lambda b: put(b, H_FILE, self.file_size - 1)))

    def test_alignment_and_layout_rules(self):
        short = self.blob[:self.file_size - 4096 + 100]       # a size that is not a multiple
        put(short, H_FILE, len(short))
        self.expect(Status.BadAlignment, short)
        self.expect(Status.BadAlignment, self.mutated(lambda b: put(b, H_DATA, get(b, H_DATA) + 1)))
        self.expect(Status.BadAlignment, self.mutated(lambda b: put(b, H_DATA, get(b, H_DATA) - 4096 + 1)))
        toc_end = 64 + 32 * self.count
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_TOC, 32)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_TOC, 65)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_STRINGS, toc_end - 1)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_COUNT, self.count + 1)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_COUNT, 0xFFFFFFFF)))
        self.expect(Status.BadTableLayout, self.mutated(
            lambda b: put(b, H_STRINGS_SIZE, get(b, H_DATA) - toc_end + 1)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_STRINGS_SIZE, 0xFFFFFFFF)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_DATA, self.file_size + 4096)))
        self.expect(Status.BadTableLayout, self.mutated(lambda b: put(b, H_STRINGS, 0xFFFFFFFF)))

    def test_entry_rules_at_chunk_boundaries(self):
        big = [i for i, it in enumerate(self.items) if len(it[2]) > 0]
        picks = sorted({0, 1, 63, 64, 65, 127, 128, 129, self.count - 1})
        picks = [i for i in picks if i in big]
        self.assertGreaterEqual(len(picks), 5)
        for i in picks:
            with self.subTest(entry=i):
                at = lambda f: self.toc(i, f)     # noqa: E731
                self.expect(Status.BadEntryPath, self.mutated(lambda b: put(b, at(E_PATH_LEN), 0, 2)))
                self.expect(Status.BadEntryPath, self.mutated(
                    lambda b: put(b, at(E_PATH_OFFSET), self.strings_size)))
                self.expect(Status.BadEntryPath, self.mutated(
                    lambda b: put(b, at(E_PATH_OFFSET), self.strings_size - 2)))
                self.expect(Status.BadEntryPath, self.mutated(lambda b: put(b, at(E_PATH_LEN), 0xFFFF, 2)))
                self.expect(Status.BadEntryFlags, self.mutated(lambda b: put(b, at(E_FLAGS), 1, 1)))
                self.expect(Status.BadEntryFlags, self.mutated(lambda b: put(b, at(E_FLAGS), 0x80, 1)))
                self.expect(Status.BadEntryAlignment, self.mutated(
                    lambda b: put(b, at(E_DATA_OFFSET), get(b, at(E_DATA_OFFSET)) + 1)))
                self.expect(Status.BadEntryRange, self.mutated(lambda b: put(b, at(E_DATA_OFFSET), 0)))
                self.expect(Status.BadEntryRange, self.mutated(
                    lambda b: put(b, at(E_DATA_OFFSET), get(b, H_DATA) - 4096)))
                self.expect(Status.BadEntryRange, self.mutated(
                    lambda b: put(b, at(E_DATA_OFFSET), self.file_size)))
                self.expect(Status.BadEntryRange, self.mutated(
                    lambda b: put(b, at(E_DATA_SIZE), self.file_size)))
                self.expect(Status.BadEntryRange, self.mutated(lambda b: put(b, at(E_DATA_SIZE), 0xFFFFFFFF)))

    def test_path_bytes(self):
        strings_at = get(self.blob, H_STRINGS)
        for bad in (b'N', b'\\', b' ', b'\0', b'\x80', b'\xff', b'?', b'~', b'\n'):
            with self.subTest(byte=bad):
                self.expect(Status.BadEntryPath, self.mutated(
                    lambda b: b.__setitem__(strings_at + 3, bad[0])))
        # Every allowed byte is accepted (the path 'gfx/a' becomes 'gfx/-' ... and so on; the order
        # is not touched because the last byte of 'gfx/a' stays below 'gfx/a.x').
        for ok in b'0123456789_.-/':
            with self.subTest(byte=chr(ok)):
                p, status = opened(self.mutated(lambda b: b.__setitem__(strings_at + 4, ok)))
                self.assertIn(status, (Status.Ok, Status.NotSorted))
                self.assertNotEqual(status, Status.BadEntryPath)

    def test_sort_rules(self):
        def swap(i, j):
            def f(b):
                a, c = self.toc(i, 0), self.toc(j, 0)
                b[a:a + 32], b[c:c + 32] = bytes(b[c:c + 32]), bytes(b[a:a + 32])
            return f
        for i in (0, 1, 62, 63, 64, 126, 127, 128, self.count - 2):
            with self.subTest(swap=i):
                self.expect(Status.NotSorted, self.mutated(swap(i, i + 1)))

        def duplicate(i):
            def f(b):
                a, c = self.toc(i, 0), self.toc(i + 1, 0)
                b[c:c + 32] = bytes(b[a:a + 32])
            return f
        for i in (0, 63, 64, self.count - 2):
            with self.subTest(duplicate=i):
                self.expect(Status.NotSorted, self.mutated(duplicate(i)))
        # 'gfx/a' before 'gfx/a.x' is sorted, the other way round is not.
        self.expect(Status.NotSorted, self.mutated(swap(0, 1)))

    def test_read_errors(self):
        # A pack of 154 entries is read with 1 header read, 1 string read and 3 TOC reads.
        for ok_reads in range(5):
            with self.subTest(reads=ok_reads):
                p, status = opened(self.blob, fail_after=ok_reads)
                self.assertEqual(status, Status.IoError)
                self.assertEqual(p.entry_count, self.count if ok_reads else 0)
                self.assertFalse(p.is_open())
        p, status = opened(self.blob, fail_after=5)
        self.assertEqual(status, Status.Ok)
        # A file that goes bad after open: Read reports it, nothing else changes.
        p.file.fail_after = 0
        index = next(i for i, it in enumerate(self.items) if it[2])
        self.assertEqual(p.read(index, 1 << 20)[0], Status.IoError)
        self.assertTrue(p.is_open())

    def test_diagnostics_after_failed_open(self):
        p, status = opened(self.blob, expected=3)
        self.assertEqual((status, p.entry_count, p.file_size), (Status.BadPackId, self.count, self.file_size))
        p, status = opened(self.blob[:10])
        self.assertEqual((status, p.entry_count, p.file_size), (Status.BadFileSize, 0, 0))
        p, status = opened(self.mutated(lambda b: put(b, H_MAGIC, 0)))
        self.assertEqual((status, p.entry_count, p.file_size), (Status.BadMagic, 0, self.file_size))


class TestPortMatchesCpp(unittest.TestCase):
    """The port and the C++ text are two copies of one rule set; fail when they drift apart."""

    def test_status_list_is_the_same(self):
        body = re.search(r'enum class Status[^{]*\{(.*?)\};', PACK_H, re.S).group(1)
        body = re.sub(r'//[^\n]*', '', body)
        names = [n.strip().split('=')[0].strip() for n in body.split(',') if n.strip()]
        self.assertEqual(names, [s.name for s in Status])

    def test_status_texts_are_the_same(self):
        found = dict(re.findall(r'case Status::(\w+):\s*return "([^"]*)";', PACK_CPP))
        self.assertEqual(found, {s.name: t for s, t in port.STATUS_TEXT.items()})

    def test_constants_are_the_same(self):
        for name, value in (('kHeaderSize', 64), ('kEntrySize', 32), ('kAlign', 4096), ('kVersion', 1),
                            ('kTocChunk', port.TOC_CHUNK)):
            m = re.search(rf'constexpr std::uint32_t {name} = (\d+);', PACK_CPP)
            self.assertEqual(int(m.group(1)), value, name)
        self.assertEqual(port.MAX_FILE_SIZE, 0x7FFFFFFF)
        self.assertIn('kMaxFileSize = 0x7FFFFFFFu', PACK_CPP)
        self.assertEqual(port.HEADER_SIZE, pack.HEADER_SIZE)
        self.assertEqual((port.ENTRY_SIZE, port.ALIGN, port.VERSION),
                         (pack.ENTRY_SIZE, pack.ALIGN, pack.VERSION))

    def test_allowed_path_bytes(self):
        m = re.search(r'bool PathByteOk\(char c\) \{\s*return (.*?);', PACK_CPP, re.S)
        self.assertEqual(sorted(re.findall(r"c == '(.)'", m.group(1))), sorted('_.-/'))
        self.assertIn("c >= 'a' && c <= 'z'", m.group(1))
        self.assertIn("c >= '0' && c <= '9'", m.group(1))

    def test_reader_layering(self):
        """Layering rule 8: the reader is plain C++17; its only file access is platform::FileReader
        (platform/file_reader.h, plain C++ too), so no psp2, vitaGL or SoLoud header and no <cstdio>."""
        allowed_local = ('pack.h', 'platform/file_reader.h')
        for text in (PACK_H, PACK_CPP):
            for inc in re.findall(r'#include\s+[<"]([^>"]+)[>"]', text):
                self.assertFalse(inc.startswith(('psp2', 'vita', 'soloud', 'GL', 'EGL')) or inc == 'cstdio', inc)
                self.assertFalse(inc.endswith('.h') and inc not in allowed_local, inc)

    def test_listed_in_game_sources_once(self):
        cmake = (ROOT / 'CMakeLists.txt').read_text()
        self.assertEqual(cmake.count('src/engine/assets/pack.cpp'), 1)


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestRealPacks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.out = Path(cls.tmp.name)
        cls.manifest = cli.build(plan.GAME_DIR, plan.OVERLAY_DIR, cls.out, jobs=os.cpu_count() or 1)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_every_real_pack_opens_and_matches_the_writer(self):
        for pack_id, name in enumerate(pack.PACK_NAMES):
            with self.subTest(pack=name):
                blob = (self.out / f'{name}.pak').read_bytes()
                p, status = opened(blob, pack_id)
                self.assertEqual(status, Status.Ok)
                _, truth = pack.read_pack(self.out / f'{name}.pak')
                want = [e for e in self.manifest['entries'] if e['pack'] == name]
                self.assertEqual((p.entry_count, p.file_size), (len(truth), len(blob)))
                self.assertEqual(len(want), len(truth))
                for i, (t, m) in enumerate(zip(truth, want)):
                    e = p.at(i)
                    self.assertEqual(p.name(i).decode(), t['path'])
                    self.assertEqual(t['path'], m['path'])
                    self.assertEqual((e['type'], e['data_offset'], e['data_size'], e['crc32'],
                                      e['source_size'], e['meta0'], e['meta1']),
                                     (t['type'], t['offset'], t['size'], t['crc32'],
                                      t['source_size'], t['meta0'], t['meta1']))
                    self.assertEqual(e['crc32'], m['crc32'])
                    self.assertEqual(p.find(t['path'].encode()), i)
                    status, data = p.read(i, t['size'])
                    self.assertEqual((status, data), (Status.Ok, t['data']))
                    self.assertEqual(zlib.crc32(data), e['crc32'])
                self.assertEqual(p.find(b'sfx/button.ogg'), NOT_FOUND)    # needs the suffix
                self.assertEqual(p.find(b'GFX/PRETEXT.TTF.F128'), NOT_FOUND)   # names are normalised
                other = (pack_id + 1) % 4
                self.assertEqual(opened(blob, other)[1], Status.BadPackId)


if __name__ == '__main__':
    unittest.main()
