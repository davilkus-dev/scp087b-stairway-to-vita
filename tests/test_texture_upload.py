"""Post-port bug A2 (D-175): how a texture's mip levels are uploaded (text checks and a host proof of the level rule).

The C++ is never run on a host in the repository (no PC build, D-110). These tests keep two rules from being lost:
 - `CreateTexture` waits for the GPU's transfer queue after every level it uploads (through platform/, hard rule 8);
 - the chain stops at the last level whose smaller side is 4 pixels (`UploadedMipCount`), because vitaGL's transfer for a smaller level has a
   width or height of 0 (the pinned source is checked here), and the Python twin of the rule is exhaustive over every power-of-two size.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'


def text(name):
    return (SRC / name).read_text()


def uploaded_mip_count(width, height, stored):
    """The Python twin of render::UploadedMipCount (gpu_sizes.h)."""
    count = 1
    for level in range(1, stored):
        if (width >> level) < 4 or (height >> level) < 4:
            break
        count += 1
    return count


class TestTransferWait(unittest.TestCase):
    def test_platform_wrapper_is_the_only_gxm_call(self):
        self.assertIn('src/platform/gpu_transfer.cpp', (ROOT / 'CMakeLists.txt').read_text())
        self.assertIn('sceGxmTransferFinish();', text('platform/gpu_transfer.cpp'))
        for path in SRC.rglob('*'):
            if path.suffix in ('.cpp', '.h') and path.name != 'gpu_transfer.cpp':
                self.assertNotIn('sceGxmTransferFinish', re.sub(r'//[^\n]*', '', path.read_text()), path)

    def test_every_compressed_level_is_followed_by_the_wait(self):
        source = text('engine/render/texture.cpp')
        loop = source[source.index('for (unsigned level = 0; level < mipCount; ++level) {'):]
        loop = loop[:loop.index('spill_check::CheckBoundTexture')]
        self.assertEqual(1, loop.count('glCompressedTexImage2D('))
        self.assertLess(loop.index('glCompressedTexImage2D('), loop.index('platform::WaitForGpuTransfers();'))

    def test_the_audit_is_gone(self):
        for path in SRC.rglob('*'):
            if path.suffix in ('.cpp', '.h'):
                self.assertNotIn('texture_audit', path.read_text(), path)
        self.assertNotIn('texture_audit', (ROOT / 'CMakeLists.txt').read_text())


class TestLevelRule(unittest.TestCase):
    def test_vitagl_pin_transfers_w_over_4_by_h_over_4(self):
        source = (ROOT / 'third_party/vitaGL/source/utils/gpu_utils.c').read_text()
        self.assertGreaterEqual(source.count('sceGxmTransferCopy(w / 4, h / 4, 0, 0, SCE_GXM_TRANSFER_COLORKEY_NONE'), 4)

    def test_cpp_uses_the_rule_for_sampler_loop_and_counts(self):
        source = text('engine/render/texture.cpp')
        self.assertIn('UploadedMipCount(info.width, info.height, info.mipCount)', source)
        self.assertNotIn('info.mipCount', re.sub(r'UploadedMipCount\(info.width, info.height, info.mipCount\)', '', source))
        body = text('engine/render/gpu_sizes.h')
        self.assertIn('if (w < 4 || h < 4) {', body)

    def test_exhaustive_over_power_of_two_sizes(self):
        sides = [1 << i for i in range(0, 13)]
        for w in sides:
            for h in sides:
                stored = 1
                a, b = w, h
                while a > 1 or b > 1:
                    a, b = max(1, a // 2), max(1, b // 2)
                    stored += 1
                n = uploaded_mip_count(w, h, stored)
                self.assertGreaterEqual(n, 1)
                self.assertLessEqual(n, stored)
                for level in range(1, n):  # every uploaded level above 0 is a transfer of at least one block each way
                    self.assertGreaterEqual(max(1, w >> level) // 4, 1, (w, h, level))
                    self.assertGreaterEqual(max(1, h >> level) // 4, 1, (w, h, level))
                for level in range(n, stored):  # every dropped level is one the transfer cannot write
                    self.assertTrue(max(1, w >> level) < 4 or max(1, h >> level) < 4, (w, h, level))

    def test_the_chains_of_the_game(self):
        self.assertEqual(9, uploaded_mip_count(1024, 1024, 11))  # 1024 ... 4
        self.assertEqual(8, uploaded_mip_count(512, 512, 10))    # the sign label, 512 ... 4
        self.assertEqual(7, uploaded_mip_count(256, 256, 9))
        self.assertEqual(6, uploaded_mip_count(128, 256, 9))     # 128x256 ... 4x8
        self.assertEqual(1, uploaded_mip_count(1, 1, 1))
        self.assertEqual(1, uploaded_mip_count(960, 540, 1))     # a picture: one level, untouched


if __name__ == '__main__':
    unittest.main()
