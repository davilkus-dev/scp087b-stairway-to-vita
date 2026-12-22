"""D-176 (TODO post-port D2): the measurement of vitaGL's circular pool.

The module (src/engine/render/circular_pool.*) reads vitaGL's own exported variables on the render thread before every swap; it is C++ for the
Vita only (no PC build, D-110), so its rules are pinned by text checks, and the names it relies on are checked against the pinned vitaGL source.
Nothing here ran on a Vita.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
VGL = ROOT / 'third_party/vitaGL/source'


def text(path):
    return (SRC / path).read_text()


class TestPoolModule(unittest.TestCase):
    def test_every_swap_is_preceded_by_the_frame_end_call(self):
        swaps = 0
        for path in sorted(SRC.rglob('*.cpp')):
            lines = path.read_text().splitlines()
            for i, line in enumerate(lines):
                if re.match(r'\s*vglSwapBuffers\(GL_(TRUE|FALSE)\);', line):
                    swaps += 1
                    self.assertIn('circular_pool::FrameEnd();', lines[i - 1], f'{path.relative_to(ROOT)}:{i + 1}')
        self.assertEqual(swaps, 8)   # a ninth swap site must make the same call

    def test_only_the_renderer_and_the_app_phase_use_it(self):
        users = {p.relative_to(SRC).as_posix() for p in SRC.rglob('*.cpp') if 'circular_pool::' in p.read_text()}
        self.assertEqual(users, {'app/app_flow.cpp', 'engine/render/boot_renderer.cpp', 'engine/render/boot_screens.cpp',
                                 'engine/render/loading_screen.cpp', 'engine/render/memory_monitor.cpp',
                                 'engine/render/scene_renderer.cpp'})

    def test_vitagl_variables_it_reads_exist_in_the_pinned_source(self):
        if not (VGL / 'vgl.c').exists():
            self.skipTest('the vitaGL submodule is not checked out')
        cpp = text('engine/render/circular_pool.cpp')
        declared = re.findall(r'^extern (?:uint8_t \*|int |uint32_t |uint8_t )(\w+)', cpp, re.M)
        self.assertEqual(sorted(declared), sorted(['circular_data_pool', 'circular_data_pool_ptr', 'circular_data_pool_limit',
                                                   'vgl_circular_idx', 'circular_data_pool_size', 'gxm_display_buffer_count']))
        sources = {p.name: p.read_text() for p in VGL.glob('*.c')}
        everything = '\n'.join(sources.values())
        for name in declared:
            # defined once, not static (a static would not link; the build would stop anyway)
            self.assertTrue(re.search(rf'(?m)^(?!static )\S[^\n(]*\b{name}(\[[^\]]*\])?\s*(=[^;]*)?;', everything), f'{name} not defined')
            # (the CIRCULAR_POOL_SPEEDHACK branch of vgl.c has static pointers of the same names; our build does not define it, and the
            # built libvitaGL.a was checked with nm: these six are global symbols)
        # the rule of the pool the log describes: one part per display buffer, a full part falls back to an ordinary block
        vgl = sources['vgl.c']
        self.assertIn('circular_data_pool_size / gxm_display_buffer_count', vgl)
        reserve = vgl[vgl.index('uint8_t *vgl_reserve_data_pool'):]
        reserve = reserve[:reserve.index('return res;')]
        self.assertIn('gpu_alloc_mapped_for_cpu(size)', reserve)
        self.assertIn('mark_as_dirty(res)', reserve)

    def test_pool_size_is_set_explicitly_and_not_changed(self):
        cpp = text('engine/render/boot_renderer.cpp')
        self.assertIn('constexpr unsigned kCircularPoolBytes = 32u * 1024 * 1024;', cpp)   # D-176: NOT changed this round
        self.assertLess(cpp.index('vglSetCircularPoolSize(kCircularPoolBytes)'), cpp.index('vglInitWithCustomSizes('))

    def test_the_log_lines_the_owner_sends_back(self):
        cpp = text('engine/render/circular_pool.cpp')
        self.assertIn('MEM: vitaGL circular pool peak %lu KiB of %lu KiB (frame %llu)', cpp)   # one per minute and the final one
        self.assertIn('MEM: vitaGL circular pool session:', cpp)
        self.assertIn('MEM: vitaGL circular pool FINAL (%s): phase %s', cpp)
        self.assertIn('peak x %u parts', cpp)
        mon = text('engine/render/memory_monitor.cpp')
        for needle in ('circular_pool::Init(log)', 'circular_pool::Service()', 'circular_pool::Summary(why)'):
            self.assertIn(needle, mon)
        self.assertIn('circular_pool::SetPhase(StateName(to))', text('app/app_flow.cpp'))

    def test_our_vitagl_build_keeps_the_per_frame_pool(self):
        cmake = (ROOT / 'cmake/VitaGL.cmake').read_text()
        for flag in ('CIRCULAR_POOL_SPEEDHACK', 'NO_CIRCULAR_POOL', 'DISABLE_CIRCULAR_POOL'):
            self.assertNotIn(flag, cmake)   # the variables the module reads exist only in that build (vgl.c)

    def test_module_is_in_the_build(self):
        self.assertIn('src/engine/render/circular_pool.cpp', (ROOT / 'CMakeLists.txt').read_text())

    def test_frame_end_reads_the_pointer_before_the_swap_and_counts_overruns(self):
        cpp = text('engine/render/circular_pool.cpp')
        body = cpp[cpp.index('void FrameEnd()'):cpp.index('void Service()')]
        self.assertIn('circular_data_pool_ptr[idx] - circular_data_pool[idx]', body)
        self.assertIn('used > part', body)
        self.assertIn('vgl_circular_idx', body)


if __name__ == '__main__':
    unittest.main()
