"""Post-port batch 2 (D-172), TODO C6: anisotropic filtering of the world and model textures. The GXM calls cannot run on a host;
these tests keep the Vita-only wiring in step with the decision and keep the evidence honest:

  * the VitaSDK stub library does NOT export Sony's sceGxmTextureSetAnisoMode (if a future SDK does, the raw bit should go),
  * the bit and the filter value in src/platform/gxm_texture.cpp are the ones of the decision and of VitaSDK's own bit-field view,
  * a texture that sceGxmTextureValidate refuses is put back as it was,
  * only src/platform includes <psp2/gxm.h> (hard rule 8), vitaGL only in the renderer,
  * 3D textures with mips only, never the floor signs' shared texture, called once after the load, no per-frame call.
"""
import re
import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GXM_H = Path.home() / 'vitasdk' / 'arm-vita-eabi' / 'include' / 'psp2' / 'gxm.h'
STUB = Path.home() / 'vitasdk' / 'arm-vita-eabi' / 'lib' / 'libSceGxm_stub.a'


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


class Evidence(unittest.TestCase):
    @unittest.skipUnless(shutil.which('arm-vita-eabi-nm') or (Path.home() / 'vitasdk/bin/arm-vita-eabi-nm').exists() and STUB.exists(),
                         'no VitaSDK')
    def test_the_stub_library_has_no_aniso_setter_and_does_have_validate(self):
        nm = shutil.which('arm-vita-eabi-nm') or str(Path.home() / 'vitasdk/bin/arm-vita-eabi-nm')
        out = subprocess.run([nm, str(STUB)], capture_output=True, text=True).stdout
        self.assertIn('sceGxmTextureValidate', out)
        self.assertIn('sceGxmTextureSetMinFilter', out)
        # If this ever fails, the SDK exports Sony's function: call it instead of setting bit 14 by hand (D-172 item 1).
        self.assertNotIn('sceGxmTextureSetAnisoMode', out)

    @unittest.skipUnless(GXM_H.exists(), 'no VitaSDK headers')
    def test_vitasdks_bit_field_view_puts_bit_14_in_unk1_after_mag_filter(self):
        text = GXM_H.read_text(encoding='utf-8')
        block = text[text.index('typedef struct SceGxmTexture {'):]
        block = block[:block.index('} generic;')]
        widths = [(m.group(1), int(m.group(2))) for m in re.finditer(r'uint32_t (\w+)\s*:\s*(\d+);', block)]
        names = [n for n, _ in widths]
        self.assertEqual(names[:8], ['unk0', 'stride_ext', 'vaddr_mode', 'uaddr_mode', 'mip_filter', 'min_filter', 'mag_filter', 'unk1'])
        bit = 0
        for name, width in widths:
            if name == 'unk1':
                break
            bit += width
        self.assertEqual(bit, 14)                                   # unk1 starts at bit 14: SCE_GXM_TEXTURE_ANISO_ENABLED = 0x4000
        self.assertIn('SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR   = 0x00000002u', text)    # PSP2SDK's ANISO_LINEAR
        self.assertIn('SCE_GXM_TEXTURE_MIP_FILTER_ENABLED  = 0x00000200u', text)       # bit 9: the mip filter, kept

    def test_vitagl_accepts_only_an_anisotropy_of_one(self):
        src = (ROOT / 'third_party/vitaGL/source/textures.c').read_text(encoding='utf-8')
        self.assertIn('case GL_TEXTURE_MAX_ANISOTROPY_EXT: // Anisotropic Filter', src)
        self.assertRegex(src, r'GL_TEXTURE_MAX_ANISOTROPY_EXT: // Anisotropic Filter\s*\n#ifndef SKIP_ERROR_HANDLING\s*\n\s*if \(param != 1\)')
        info = (ROOT / 'third_party/vitaGL/source/get_info.c').read_text(encoding='utf-8')
        self.assertRegex(info, r'GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT:\s*\n\s*\*data = 1\.0f;')


class PlatformFile(unittest.TestCase):
    def test_bit_filter_validate_and_restore(self):
        cpp = read('src/platform/gxm_texture.cpp')
        self.assertIn('constexpr std::uint32_t kAnisoEnabled = 0x00004000u;', cpp)
        self.assertIn('kAnisoLinear = SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR', cpp)
        self.assertIn('static_assert(kAnisoLinear == 2', cpp)
        self.assertIn('sceGxmTextureSetMinFilter(texture, kAnisoLinear)', cpp)
        self.assertIn('word0 |= kAnisoEnabled;', cpp)
        self.assertIn('validateCode = sceGxmTextureValidate(texture);', cpp)
        # a refused texture is put back exactly as it was
        self.assertRegex(cpp, r'const SceGxmTexture before = \*texture;')
        self.assertRegex(cpp, r'if \(validateCode != 0\) \{\s*\*texture = before;')
        # the cases it must leave alone
        self.assertIn('SCE_GXM_TEXTURE_LINEAR_STRIDED', cpp)
        self.assertIn('sceGxmTextureGetMipmapCount(texture) < 2', cpp)

    def test_layering(self):
        for path in (ROOT / 'src').rglob('*'):
            if path.suffix not in ('.cpp', '.h'):
                continue
            rel = path.relative_to(ROOT).as_posix()
            text = path.read_text(encoding='utf-8', errors='ignore')
            if '#include <psp2/gxm.h>' in text:
                self.assertTrue(rel.startswith('src/platform/') or rel == 'src/main.cpp', f'{rel}: <psp2/gxm.h> outside platform/ (rule 8)')
        # the renderer reaches vitaGL's GXM texture only to hand it over
        tex = read('src/engine/render/texture.cpp')
        self.assertIn('platform::EnableTextureAnisotropy(vglGetGxmTexture(GL_TEXTURE_2D), validateCode)', tex)
        self.assertNotIn('<psp2/', tex)

    def test_library_cmake(self):
        self.assertIn('src/platform/gxm_texture.cpp', read('CMakeLists.txt'))


class Wiring(unittest.TestCase):
    def test_only_3d_textures_with_mips_and_not_the_sign(self):
        tex = read('src/engine/render/texture.cpp')
        body = tex[tex.index('AnisotropyStatus EnableTextureAnisotropy'):tex.index('void DestroyTexture')]
        self.assertIn('texture.Is2dImage() || texture.mipCount < 2', body)
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableAnisotropy'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('texture.name == except[i]', body)
        self.assertIn('anisotropy refused for %s: sceGxmTextureValidate returned', body)
        gs = read('src/app/game_set.cpp')
        self.assertIn('static const char *const kNoAnisotropy[] = {"gfx/sign.jpg.t9"};', gs)
        self.assertIn('deps_.resources->EnableAnisotropy(log, kNoAnisotropy, 1);', gs)

    def test_called_once_after_the_load_and_never_per_frame_or_per_profile(self):
        calls = []
        for path in (ROOT / 'src').rglob('*.cpp'):
            text = path.read_text(encoding='utf-8', errors='ignore')
            if 'EnableAnisotropy(' in text or 'EnableTextureAnisotropy(' in text:
                calls.append(path.relative_to(ROOT).as_posix())
        self.assertEqual(sorted(calls), ['src/app/game_set.cpp', 'src/engine/render/resource_set.cpp',
                                         'src/engine/render/texture.cpp', 'src/platform/gxm_texture.cpp'])
        gs = read('src/app/game_set.cpp')
        load = gs[gs.index('LoadGame('):gs.index('GAMESET: sounds')]
        self.assertIn('EnableAnisotropy(log, kNoAnisotropy, 1);', load)       # right after LoadGame, before the host's game part
        # the renderer's draw path has no aniso call: the descriptor is set at load only
        self.assertNotIn('Anisotropy', read('src/engine/render/scene_renderer.cpp'))
        self.assertNotIn('Anisotropy', read('src/engine/render/render_profile.h'))      # no per-profile switch: both D-108 profiles use it


if __name__ == '__main__':
    unittest.main()
