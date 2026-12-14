"""Post-port bug A2 (D-175): the texture audit and the transfer wait.

The C++ is never run on a host in the repository (no PC build, D-110). These tests keep two things from being lost:
 - the audit's layout model (the closed form in `texture_audit.cpp`) equals vitaGL's own swizzle loop
   (`third_party/vitaGL/source/utils/texture_swizzler.cpp`, `SwizzleTexData1x1`, the scalar reference), checked here on every block grid
   a power-of-two DXT texture can have;
 - the wiring: the audit lives in the renderer only (vitaGL, hard rule 8), is in CMake, and is called from the places D-175 names.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
MASK = 0xFFFFFFFF


def text(name):
    return (SRC / name).read_text()


def part1by1(x):
    x &= 0xFFFF
    x = (x ^ (x << 8)) & 0x00FF00FF
    x = (x ^ (x << 4)) & 0x0F0F0F0F
    x = (x ^ (x << 2)) & 0x33333333
    x = (x ^ (x << 1)) & 0x55555555
    return x


def vitagl_scalar_swizzle(width, height, tile):
    """SwizzleTexData1x1 with x = y = 0: the element index of every (x, y) (in blocks here)."""
    xm = (0xAAAAAAAA | ~((tile * tile) - 1)) & MASK
    ym = (0x55555555 | ~((tile * tile) - 1)) & MASK
    out = {}
    yt = 0
    for y in range(height):
        xt = 0
        for x in range(width):
            out[(x, y)] = (xt + yt) & MASK
            xt = ((xt - xm) & MASK) & xm
        yt = ((yt - ym) & MASK) & ym
    return out


def closed_form(bx, by, tile):
    """The formula of texture_audit.cpp (Record)."""
    return ((part1by1(bx % tile) << 1) | part1by1(by % tile)) + (bx // tile + by // tile) * tile * tile


class TestLayoutModel(unittest.TestCase):
    def test_closed_form_equals_vitagl_scalar_loop(self):
        sides = (1, 2, 4, 8, 16, 32, 64, 128, 256)  # blocks per side of 1..1024 pixel DXT levels
        for bw in sides:
            for bh in sides:
                tile = min(bw, bh)
                reference = vitagl_scalar_swizzle(bw, bh, tile)
                for (x, y), index in reference.items():
                    self.assertEqual(index, closed_form(x, y, tile), (bw, bh, x, y))

    def test_cpp_uses_the_same_formula(self):
        source = text('engine/render/texture_audit.cpp')
        self.assertIn('((Part1By1(bx % tile) << 1) | Part1By1(by % tile)) + (bx / tile + by / tile) * tile * tile', source)
        self.assertIn('std::min(bw, bh)', source)  # tileSize: the smaller side in blocks

    def test_vitagl_pin_still_has_the_reference_loop(self):
        swizzler = (ROOT / 'third_party/vitaGL/source/utils/texture_swizzler.cpp').read_text()
        self.assertIn('xTwiddleMask = 0xAAAAAAAA | ~((tileSize * tileSize) - 1)', swizzler)
        self.assertIn('yTwiddleMask = 0x55555555 | ~((tileSize * tileSize) - 1)', swizzler)


class TestWiring(unittest.TestCase):
    def test_in_cmake_and_only_the_renderer_has_it(self):
        self.assertIn('src/engine/render/texture_audit.cpp', (ROOT / 'CMakeLists.txt').read_text())
        for path in SRC.rglob('texture_audit.*'):
            self.assertEqual('render', path.parent.name, path)

    def test_calls(self):
        self.assertRegex(text('main.cpp'), r'texture_audit::Init\(bootLog\)')
        resource_set = text('engine/render/resource_set.cpp')
        self.assertEqual(2, len(re.findall(r'texture_audit::Record\(', resource_set)))  # LoadGame's Consume and SwitchLanguage
        self.assertIn('texture_audit::Reset()', resource_set)
        self.assertIn('texture_audit::Check(', text('app/game_set.cpp'))
        self.assertIn('texture_audit::Service(', text('debug/render_test.cpp'))
        self.assertIn('texture_audit::Request(', text('app/app_flow.cpp'))
        self.assertIn('texture_audit::NoteTarget("scene target colour"', text('engine/render/scene_renderer.cpp'))
        self.assertIn('texture_audit::NoteTarget("blur history colour"', text('engine/render/scene_renderer.cpp'))

    def test_the_audit_never_writes_gpu_memory_or_gl_state_beyond_the_binding(self):
        code = re.sub(r'//[^\n]*', '', text('engine/render/texture_audit.cpp'))
        for call in re.findall(r'\bgl[A-Z]\w*|\bvgl[A-Z]\w*', code):
            self.assertIn(call, ('glActiveTexture', 'glBindTexture', 'vglGetTexDataPointer'), call)


class TestTransferWait(unittest.TestCase):
    """D-175 item 4: every uploaded level waits for the GPU's transfer queue, through platform/ (hard rule 8)."""

    def test_platform_wrapper_is_the_only_gxm_call(self):
        self.assertIn('src/platform/gpu_transfer.cpp', (ROOT / 'CMakeLists.txt').read_text())
        self.assertIn('sceGxmTransferFinish();', text('platform/gpu_transfer.cpp'))
        for path in SRC.rglob('*'):
            if path.suffix in ('.cpp', '.h') and path.name != 'gpu_transfer.cpp':
                self.assertNotIn('sceGxmTransferFinish', re.sub(r'//[^\n]*', '', path.read_text()), path)

    def test_every_compressed_level_is_followed_by_the_wait(self):
        source = text('engine/render/texture.cpp')
        loop = source[source.index('for (unsigned level = 0; level < info.mipCount; ++level) {'):]
        loop = loop[:loop.index('spill_check::CheckBoundTexture')]
        upload = loop.index('glCompressedTexImage2D(')
        wait = loop.index('platform::WaitForGpuTransfers();')
        self.assertLess(upload, wait)  # inside the same loop body, after the upload of the level
        self.assertEqual(1, loop.count('glCompressedTexImage2D('))


if __name__ == '__main__':
    unittest.main()
