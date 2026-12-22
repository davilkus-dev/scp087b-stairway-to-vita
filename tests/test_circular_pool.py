"""D-176 item 14 (TODO post-port D2): the size of vitaGL's circular pool and of the RAM pool it is in.

The measurement module of D-176 (render/circular_pool.*) is gone; the measured peak (854 KiB of one frame) and the
owner's floor (never below 24 MiB) set the size. Pinned by text and arithmetic; nothing here ran on a Vita.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
VGL = ROOT / 'third_party/vitaGL/source'


def boot():
    return (SRC / 'engine/render/boot_renderer.cpp').read_text()


def mib(name):
    m = re.search(rf'\b{name} = (\d+)u? \* 1024 \* 1024;', boot())
    assert m, name
    return int(m.group(1))


class TestPoolSize(unittest.TestCase):
    def test_24_mib_never_less_set_before_vglinit(self):
        self.assertEqual(mib('kCircularPoolBytes'), 24)
        source = boot()
        self.assertLess(source.index('vglSetCircularPoolSize(kCircularPoolBytes)'), source.index('vglInitWithCustomSizes('))
        self.assertIn('BOOT: vitaGL circular pool: %u KiB', source)

    def test_the_ram_pool_shrinks_by_the_same_8_mib(self):
        # D-157: 56 MiB with a 32 MiB circular pool; the same margin with 24
        self.assertEqual(mib('kRamPoolBytes'), 56 - (32 - mib('kCircularPoolBytes')))
        lowest_free_kib_before, ram_before_kib = 19916, 56 * 1024          # D-157, measured
        used = ram_before_kib - lowest_free_kib_before - (32 - 24) * 1024  # estimated: only the circular pool changed
        self.assertEqual(mib('kRamPoolBytes') * 1024 - used, lowest_free_kib_before)

    def test_the_measured_peak_fits_a_part(self):
        peak_kib = 854                                                     # D-176 item 13, measured
        self.assertLess(peak_kib * 3 * 1.5 / 1024, mib('kCircularPoolBytes'))   # D-176 item 10's rule
        if (VGL / 'vgl.c').is_file():
            self.assertIn('circular_data_pool_size / gxm_display_buffer_count', (VGL / 'vgl.c').read_text())

    def test_the_measurement_is_gone(self):
        self.assertFalse((SRC / 'engine/render/circular_pool.cpp').exists())
        for path in list(SRC.rglob('*.cpp')) + list(SRC.rglob('*.h')) + [ROOT / 'CMakeLists.txt']:
            self.assertNotIn('circular_pool', path.read_text(), path)


if __name__ == '__main__':
    unittest.main()
