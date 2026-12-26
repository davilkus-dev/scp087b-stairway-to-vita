"""M6 step 6.2: the byte layout, the CRC, the defaults and the A/B slot rules of src/core/save_data.cpp.

The C++ file is compiled for the host (tests/save_data_harness.py; src/core is plain C++) and checked against an
INDEPENDENT Python encoder and decoder written here from plan section 19 / D-148 item 1 with `struct` and `zlib.crc32`
(neither shares a line with the C++). The Vita side (the system save data API, the writer thread, the dialog) cannot be
run on a host: tests below only keep its text in step with the rules (layering, no options.ini, the string keys).
"""
import math
import re
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
import save_data_harness as harness  # noqa: E402

FIELDS = harness.FIELDS
SETTINGS_SIZE, PROGRESS_SIZE, HEADER_SIZE = 41, 64, 32
PAYLOAD_SIZE = SETTINGS_SIZE + PROGRESS_SIZE
FILE_SIZE = HEADER_SIZE + PAYLOAD_SIZE


def f32_bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


DEFAULTS = dict(language=0, powerMode=0, invertLookY=0, skipIntro=0, brightness=80, gammaX100=100,
                lookSensitivityBits=f32_bits(0.75), deadZoneUnused=0, volMaster=100, volMusic=100, volEffects=100,
                unlockAllSections=0, controlHintsShown=0, calibrationDone=0, classicBalance=0, reachedLowerSector=0,
                reachedSecondArea=0, lastSection=0, introSeen=0, endingsSeen=0, deaths=0, runsStarted=0,
                deepestFloor=0)


def settings_bytes(v):
    """Plan section 19 SaveSettings, packed by hand: offsets 0..40, reserved zero."""
    b = bytearray(SETTINGS_SIZE)
    b[0], b[1], b[2], b[3] = v['language'], v['powerMode'], v['invertLookY'], v['skipIntro']
    struct.pack_into('<h', b, 4, v['brightness'])
    struct.pack_into('<H', b, 6, v['gammaX100'])
    struct.pack_into('<I', b, 8, v['lookSensitivityBits'])
    b[12] = v['deadZoneUnused']
    b[13], b[14], b[15] = v['volMaster'], v['volMusic'], v['volEffects']
    b[16], b[17], b[18] = v['unlockAllSections'], v['controlHintsShown'], v['calibrationDone']
    b[19] = v['classicBalance']  # D-195: was a reserved byte, so an older file reads 0 (rebalanced)
    return bytes(b)


def progress_bytes(v):
    b = bytearray(PROGRESS_SIZE)
    b[0], b[1], b[2], b[3] = v['reachedLowerSector'], v['reachedSecondArea'], v['lastSection'], v['introSeen']
    struct.pack_into('<III', b, 4, v['endingsSeen'], v['deaths'], v['runsStarted'])
    struct.pack_into('<I', b, 16, v['deepestFloor'])
    return bytes(b)


def py_encode(v, seq):
    payload = settings_bytes(v) + progress_bytes(v)
    header = b'S087' + struct.pack('<HHIII', 1, HEADER_SIZE, PAYLOAD_SIZE, seq, zlib.crc32(payload)) + bytes(12)
    return header + payload


def numbers(v):
    return ' '.join(str(v[k]) for k in FIELDS)


def parse_fields(text):
    return dict(zip(FIELDS, (int(x) for x in text.split())))


def sample(**kw):
    v = dict(DEFAULTS, language=2, powerMode=1, invertLookY=1, skipIntro=1, brightness=-3 + 120, gammaX100=135,
             lookSensitivityBits=f32_bits(1.5), deadZoneUnused=0, volMaster=70, volMusic=55, volEffects=90,
             unlockAllSections=1, controlHintsShown=1, calibrationDone=1, classicBalance=1, reachedLowerSector=1,
             reachedSecondArea=1,
             lastSection=2, introSeen=1, endingsSeen=3, deaths=123456, runsStarted=0x01020304, deepestFloor=200)
    v.update(kw)
    return v


class SaveDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if harness.CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.exe = harness.build(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def run_lines(self, *lines):
        return harness.run(self.exe, list(lines))

    # --- the layout ------------------------------------------------------------------------------------------------

    def test_sizes_of_the_python_layout(self):
        self.assertEqual((len(settings_bytes(DEFAULTS)), len(progress_bytes(DEFAULTS)), len(py_encode(DEFAULTS, 1))),
                         (41, 64, 137))

    def test_encode_matches_the_independent_encoder(self):
        cases = [(DEFAULTS, 1), (sample(), 0x01020304), (sample(brightness=10, gammaX100=80), 0xFFFFFFFE),
                 (sample(lookSensitivityBits=f32_bits(0.1), endingsSeen=1), 7)]
        answers = self.run_lines(*(f'encode {seq} {numbers(v)}' for v, seq in cases))
        for (v, seq), got in zip(cases, answers):
            self.assertEqual(got, py_encode(v, seq).hex())

    def test_known_bytes_of_the_defaults(self):
        """Pins the file byte for byte: header, then the defaults of the shipped options.ini (brightness 80, sensitivity
        0.75) and of plan 15.3 (gamma 1.0, performance, volumes 100)."""
        got = bytes.fromhex(self.run_lines(f'encode 1 {numbers(DEFAULTS)}')[0])
        self.assertEqual(got[:4], b'S087')
        self.assertEqual(got[4:8], bytes([1, 0, 32, 0]))                  # version 1, headerSize 32
        self.assertEqual(got[8:12], bytes([105, 0, 0, 0]))                # payloadSize
        self.assertEqual(got[12:16], bytes([1, 0, 0, 0]))                 # sequence
        self.assertEqual(got[16:20], zlib.crc32(got[32:]).to_bytes(4, 'little'))
        self.assertEqual(got[20:32], bytes(12))
        s = got[32:73]
        self.assertEqual(s[0:4], bytes([0, 0, 0, 0]))                     # auto language, performance, no invert/skip
        self.assertEqual(s[4:6], (80).to_bytes(2, 'little'))              # brightness 80
        self.assertEqual(s[6:8], (100).to_bytes(2, 'little'))             # gamma 1.00
        self.assertEqual(s[8:12], bytes([0x00, 0x00, 0x40, 0x3F]))        # 0.75f
        self.assertEqual(s[12:16], bytes([0, 100, 100, 100]))             # dead zone byte, three volumes
        self.assertEqual(s[16:], bytes(25))                               # flags 0 (classic balance too), reserved zero
        self.assertEqual(got[73:], bytes(64))

    # --- the multiplayer settings (D-200): the last 31 bytes of the payload

    def mp_file(self, name=b'', address=0, port=0, seconds=0):
        """An independent encoder of the same bytes over the default file."""
        payload = bytearray(settings_bytes(DEFAULTS) + progress_bytes(DEFAULTS))
        payload[74:105] = bytes([seconds]) + name.ljust(24, b'\0') + struct.pack('<IH', address, port)
        header = b'S087' + struct.pack('<HHIII', 1, HEADER_SIZE, PAYLOAD_SIZE, 1, zlib.crc32(payload)) + bytes(12)
        return header + bytes(payload)

    def test_the_multiplayer_fields_take_the_last_bytes(self):
        name = 'Дима'.encode()
        got = self.run_lines(f'mp_encode {name.hex()} {0xC0A8010A} 8730 45')[0]
        self.assertEqual(got, self.mp_file(name, 0xC0A8010A, 8730, 45).hex())
        self.assertEqual(self.run_lines(f'mp_decode {got}')[0], f'ok [{name.hex()}] {0xC0A8010A} 8730 45')
        full = 'Константинов'.encode()                                        # 12 Cyrillic letters: every byte used
        self.assertEqual(len(full), 24)
        self.assertEqual(self.run_lines('mp_decode ' + self.mp_file(full).hex())[0], f'ok [{full.hex()}] 0 0 0')

    def test_a_file_from_before_multiplayer_still_loads(self):
        old = py_encode(sample(), 3)                                          # zeros where the new fields are
        self.assertEqual(self.run_lines(f'mp_decode {old.hex()}')[0], 'ok [] 0 0 0')
        self.assertEqual(self.run_lines('mp_state')[0], '0 1')                # setting the same values writes nothing

    def test_wild_multiplayer_values_are_sanitized(self):
        for name, kept in ((b'ab\ncd', b'ab'), (b'ok\xd0', b'ok'), (b'\xff\xfe', b''), (b'x\xe2\x82\xac', b'x'),
                           (b'a' * 23 + b'\xd0', b'a' * 23)):
            self.assertEqual(self.run_lines('mp_decode ' + self.mp_file(name).hex())[0], f'ok [{kept.hex()}] 0 0 0')
        for seconds, kept in ((1, 5), (255, 240), (30, 30)):
            self.assertEqual(self.run_lines('mp_decode ' + self.mp_file(seconds=seconds).hex())[0], f'ok [] 0 0 {kept}')

    def test_crc_matches_zlib(self):
        blobs = [b'123456789', bytes(range(256)), b'\xff' * 1000, py_encode(sample(), 9)]
        answers = self.run_lines(*(f'crc {b.hex()}' for b in blobs))
        self.assertEqual([int(a) for a in answers], [zlib.crc32(b) for b in blobs])
        self.assertEqual(zlib.crc32(b'123456789'), 0xCBF43926)           # the standard check value
        self.assertEqual(int(self.run_lines('crc ' + b'123456789'.hex())[0]), 0xCBF43926)

    def test_round_trip(self):
        v = sample()
        blob = py_encode(v, 41)
        (answer,) = self.run_lines('decode ' + blob.hex())
        head, _, rest = answer.partition(' seq=')
        self.assertEqual(head, 'status=ok')
        seq, _, fields = rest.partition(' ')
        self.assertEqual(int(seq), 41)
        self.assertEqual(parse_fields(fields), v)

    def test_defaults_command(self):
        self.assertEqual(parse_fields(self.run_lines('defaults')[0]), DEFAULTS)

    # --- damaged bytes ---------------------------------------------------------------------------------------------

    def decode_status(self, blob):
        return self.run_lines('decode ' + blob.hex())[0].split()[0]

    def test_every_damage_is_named(self):
        good = bytearray(py_encode(sample(), 3))
        self.assertEqual(self.decode_status(bytes(good)), 'status=ok')

        def with_(offset, value):
            b = bytearray(good)
            b[offset] = value
            return bytes(b)
        self.assertEqual(self.decode_status(bytes(good[:31])), 'status=too')              # too short (header)
        self.assertEqual(self.decode_status(bytes(good[:136])), 'status=too')                     # one byte short
        self.assertEqual(self.decode_status(with_(0, ord('X'))), 'status=bad')                    # magic
        self.assertIn('magic', self.run_lines('decode ' + with_(0, ord('X')).hex())[0])
        self.assertIn('version', self.run_lines('decode ' + with_(4, 2).hex())[0])
        self.assertIn('header size', self.run_lines('decode ' + with_(6, 36).hex())[0])
        self.assertIn('payload size', self.run_lines('decode ' + with_(8, 106).hex())[0])
        for offset in (32, 40, 50, 73, 90, 136):                                                   # any payload byte
            self.assertIn('CRC', self.run_lines('decode ' + with_(offset, good[offset] ^ 0x10).hex())[0])
        self.assertIn('CRC', self.run_lines('decode ' + with_(16, good[16] ^ 1).hex())[0])        # the stored CRC itself
        # the header's reserved bytes and bytes after the file are not checked
        self.assertEqual(self.decode_status(with_(25, 0x55)), 'status=ok')
        self.assertEqual(self.decode_status(bytes(good) + b'tail'), 'status=ok')

    def test_a_valid_crc_with_wild_values_is_sanitized(self):
        wild = sample(language=9, powerMode=7, invertLookY=200, skipIntro=2, brightness=-5, gammaX100=900,
                      lookSensitivityBits=0x7FC00000, volMaster=250, volMusic=101, volEffects=255,
                      unlockAllSections=3, controlHintsShown=4, calibrationDone=5, classicBalance=6, reachedLowerSector=9,
                      reachedSecondArea=2, lastSection=7, introSeen=8, endingsSeen=0xFFFFFFFF)
        blob = py_encode(wild, 1)
        fields = parse_fields(self.run_lines('decode ' + blob.hex())[0].split(' ', 2)[2])
        self.assertEqual((fields['language'], fields['powerMode'], fields['invertLookY'], fields['skipIntro']),
                         (0, 0, 1, 1))
        self.assertEqual((fields['brightness'], fields['gammaX100']), (10, 160))
        self.assertEqual(fields['lookSensitivityBits'], f32_bits(0.75))                           # NaN -> default
        self.assertEqual((fields['volMaster'], fields['volMusic'], fields['volEffects']), (100, 100, 100))
        self.assertEqual((fields['unlockAllSections'], fields['controlHintsShown'], fields['calibrationDone'],
                          fields['classicBalance']), (1, 1, 1, 1))
        self.assertEqual((fields['reachedLowerSector'], fields['reachedSecondArea'], fields['lastSection'],
                          fields['introSeen'], fields['endingsSeen']), (1, 1, 0, 1, 3))
        low = parse_fields(self.run_lines('sanitize ' + numbers(sample(brightness=1000, gammaX100=1,
                                                                       lookSensitivityBits=f32_bits(99.0))))[0])
        self.assertEqual((low['brightness'], low['gammaX100'], low['lookSensitivityBits']),
                         (150, 80, f32_bits(10.0)))
        tiny = parse_fields(self.run_lines('sanitize ' + numbers(sample(lookSensitivityBits=f32_bits(0.0))))[0])
        self.assertEqual(tiny['lookSensitivityBits'], f32_bits(0.1))
        self.assertTrue(math.isclose(struct.unpack('<f', struct.pack('<I', tiny['lookSensitivityBits']))[0], 0.1,
                                     rel_tol=1e-6))

    # --- the two slots ---------------------------------------------------------------------------------------------

    def blob(self, seq, **kw):
        return py_encode(sample(**kw), seq).hex()

    def load(self, a, b):
        line = self.run_lines(f'load {a} {b}')[0]
        parts = line.split(' ', 3)
        info = dict(p.split('=') for p in parts[:3])
        return info, parse_fields(parts[3])

    def test_first_launch(self):
        info, fields = self.load('-', '-')
        self.assertEqual((info['outcome'], info['slot']), ('first', '-1'))
        self.assertEqual(fields, DEFAULTS)

    def test_picks_the_higher_sequence(self):
        info, fields = self.load(self.blob(5, deaths=5), self.blob(6, deaths=6))
        self.assertEqual((info['outcome'], info['slot'], info['seq'], fields['deaths']), ('loaded', '1', '6', 6))
        info, fields = self.load(self.blob(9, deaths=9), self.blob(8, deaths=8))
        self.assertEqual((info['slot'], info['seq'], fields['deaths']), ('0', '9', 9))
        info, _ = self.load(self.blob(4), self.blob(4))
        self.assertEqual(info['slot'], '0')                                                       # a tie: slot A

    def test_a_damaged_slot_falls_back_to_the_other(self):
        bad = bytearray(bytes.fromhex(self.blob(10, deaths=10)))
        bad[60] ^= 1
        info, fields = self.load(bad.hex(), self.blob(9, deaths=9))                              # newer slot damaged
        self.assertEqual((info['outcome'], info['slot'], info['seq'], fields['deaths']), ('loaded', '1', '9', 9))
        info, fields = self.load(self.blob(3, deaths=3), 'ff' * 20)                              # other is garbage
        self.assertEqual((info['outcome'], info['slot'], fields['deaths']), ('loaded', '0', 3))
        info, fields = self.load('!', self.blob(2, deaths=2))                                     # unreadable file
        self.assertEqual((info['outcome'], info['slot'], fields['deaths']), ('loaded', '1', 2))
        info, fields = self.load(self.blob(2, deaths=2), '-')                                     # one file only
        self.assertEqual((info['outcome'], info['slot']), ('loaded', '0'))

    def test_both_damaged_or_one_damaged_one_missing_is_damaged(self):
        bad = bytearray(bytes.fromhex(self.blob(1)))
        bad[40] ^= 0xFF
        for a, b in ((bad.hex(), bad.hex()), (bad.hex(), '-'), ('-', 'ff' * 3), ('!', '!'), ('!', '-'),
                     (bad.hex()[:60], bad.hex())):
            info, fields = self.load(a, b)
            self.assertEqual((info['outcome'], info['slot']), ('damaged', '-1'), (a[:8], b[:8]))
            self.assertEqual(fields, DEFAULTS)

    def test_writes_alternate_and_survive_a_failed_write(self):
        out = self.run_lines(f'slots - - ok,ok,ok')
        self.assertTrue(out[0].startswith('outcome=first'))
        self.assertEqual(out[1:4], ['write 1 slot=0 ok=1 seq=1 current=0', 'write 2 slot=1 ok=1 seq=2 current=1',
                                    'write 3 slot=0 ok=1 seq=3 current=0'])
        a = bytes.fromhex(out[4][2:])
        b = bytes.fromhex(out[5][2:])
        self.assertEqual(a, py_encode(dict(DEFAULTS, deaths=3), 3))                              # byte for byte
        self.assertEqual(b, py_encode(dict(DEFAULTS, deaths=2), 2))
        # starting from a loaded save: the OLDER slot is written (here B holds seq 4, so A is replaced)
        out = self.run_lines(f'slots {self.blob(3)} {self.blob(4)} ok')
        self.assertEqual(out[1], 'write 1 slot=0 ok=1 seq=5 current=0')
        # a failed write changes nothing; the next one tries the same slot again with the same sequence
        out = self.run_lines(f'slots {self.blob(3)} {self.blob(4)} fail,ok,ok')
        self.assertEqual(out[1:4], ['write 1 slot=0 ok=0 seq=4 current=1', 'write 2 slot=0 ok=1 seq=5 current=0',
                                    'write 3 slot=1 ok=1 seq=6 current=1'])
        # after both damaged the first write goes to slot A with sequence 1
        out = self.run_lines('slots ' + 'ff' * 8 + ' ! ok')
        self.assertTrue(out[0].startswith('outcome=damaged'))
        self.assertEqual(out[1], 'write 1 slot=0 ok=1 seq=1 current=0')
        # and what was written is read back as the newest
        written = out[2][2:]
        info, fields = self.load(written, 'ff' * 8)
        self.assertEqual((info['outcome'], info['slot'], info['seq']), ('loaded', '0', '1'))

    # --- the API of the game ---------------------------------------------------------------------------------------

    def test_state_dirty_flag_and_commit(self):
        out = self.run_lines('state')
        self.assertEqual(out, [
            'fresh dirty=0 commit=0 submits=0',
            'commit-clean-no-sink dirty=0 commit=0 submits=0',
            'commit-clean dirty=0 commit=0 submits=0',
            'lower dirty=1 commit=0 submits=0',
            'commit dirty=0 commit=1 submits=1',
            'lower-again dirty=0 commit=0 submits=1',
            'endings dirty=1 commit=0 submits=1',
            'floors dirty=1 commit=0 submits=1',
            'commit2 dirty=0 commit=1 submits=2',
            'settings-same dirty=0 commit=0 submits=2',
            'settings-clamped dirty=1 commit=0 submits=2',
            'brightness=150 gamma=80 deepest=9 endings=3',
            'misc dirty=1 commit=0 submits=2',
            'runs=1 deaths=1 last=2 intro=1 second=1',
            'commit3 dirty=0 commit=1 submits=3',
            'submitted deaths=1 runs=1',
            'request dirty=1 commit=0 submits=3',
            'reset dirty=0 commit=0 submits=3',
        ])

    # --- the second area implies the lower sector (A20, D-186) ------------------------------------------------------

    def test_reaching_the_second_area_unlocks_the_lower_sector(self):
        self.assertEqual(self.run_lines('second'), ['lower=1 second=1 commit=1 again=0'])

    def test_an_old_save_is_repaired_on_load_and_written_back_once(self):
        broken = self.blob(5, reachedLowerSector=0, reachedSecondArea=1)
        older = self.blob(4, reachedLowerSector=0, reachedSecondArea=0)
        # first boot: repaired (slot A holds seq 5); the write goes to the other slot; second boot: nothing to repair
        self.assertEqual(self.run_lines(f'repair {broken} {older}'),
                         ['repaired=1 slot=0 lower=1 second=1 repaired=0 slot=1 lower=1 second=1'])

    def test_a_sound_save_is_not_written_back(self):
        for lower, second in ((0, 0), (1, 0), (1, 1)):
            blob = self.blob(5, reachedLowerSector=lower, reachedSecondArea=second)
            self.assertEqual(self.run_lines(f'repair {blob} -'),
                             [f'repaired=0 slot=0 lower={lower} second={second} '
                              f'repaired=0 slot=0 lower={lower} second={second}'])

    def test_a_broken_older_slot_is_not_a_reason_to_write(self):
        newest = self.blob(9, reachedLowerSector=1, reachedSecondArea=1)
        stale = self.blob(8, reachedLowerSector=0, reachedSecondArea=1)
        self.assertTrue(self.run_lines(f'repair {newest} {stale}')[0].startswith('repaired=0 slot=0 lower=1 second=1'))

    def test_the_platform_writes_a_repair_back(self):
        text = (ROOT / 'src/platform/save_data.cpp').read_text()
        self.assertIn('if ((result.outcome != core::LoadOutcome::Loaded || result.repaired) && d.running) {', text)
        self.assertIn('SAVE: repaired:', text)

    # --- the text of the Vita side --------------------------------------------------------------------------------

    def test_platform_text(self):
        header = (ROOT / 'src/core/save_data.h').read_text()
        self.assertNotIn('psp2', header)
        for path in ('src/core/save_data.cpp', 'src/core/save_data.h'):
            self.assertNotIn('<psp2', (ROOT / path).read_text())
        # the layout constants of the header agree with this test
        self.assertIn('kHeaderSize = 32', header)
        self.assertIn('kSettingsSize = 41', header)
        self.assertIn('kProgressSize = 64', header)
        # the M1 test file is retired (D-148 item 1)
        clock = (ROOT / 'src/platform/clock_profile.cpp').read_text()
        self.assertNotIn('options.ini', clock)
        main = (ROOT / 'src/main.cpp').read_text()
        self.assertNotIn('options.ini', main)

    def test_strings_have_the_save_keys_in_both_languages(self):
        keys = {}
        for lang in ('en', 'ru'):
            text = (ROOT / f'assets/strings/{lang}.txt').read_text(encoding='utf-8')
            keys[lang] = set(re.findall(r'^([a-z0-9_.]+) =', text, re.M))
            self.assertIn('# M6 step 6.2', text)
        self.assertEqual(keys['en'], keys['ru'])
        self.assertIn('save.damaged', keys['en'])


if __name__ == '__main__':
    unittest.main()
