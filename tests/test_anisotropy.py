"""Post-port batch 2 (D-172), TODO C6: anisotropic filtering is NOT AVAILABLE through the system API, so nothing is built for it.

The GXM calls cannot run on a host; these tests keep the decision honest:

  * the evidence that can be checked here (vitaGL accepts only an anisotropy of 1; VitaSDK's libSceGxm stub has no
    sceGxmTextureSetAnisoMode),
  * NONE of the code that tried is left: no project-local NID import (the retail firmware 3.65 does not export NID 0xE719CBD4, the
    owner's crash dump of 2026-12-14), no hand-set control word bits (sceGxmTextureValidate rejects min filter 2 and bit 14 on every
    descriptor), no texture is touched, no exclusion list,
  * the boot.log says so with ONE line,
  * D-172 records the reasons.
"""
import re
import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STUB = Path.home() / 'vitasdk' / 'arm-vita-eabi' / 'lib' / 'libSceGxm_stub.a'
LOG_LINE = 'log.Write("RESOURCES: anisotropic filtering: not available (D-172)\\n");'


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


class Evidence(unittest.TestCase):
    @unittest.skipUnless(shutil.which('arm-vita-eabi-nm') or (Path.home() / 'vitasdk/bin/arm-vita-eabi-nm').exists() and STUB.exists(),
                         'no VitaSDK')
    def test_the_vitasdk_stub_has_no_aniso_setter(self):
        nm = shutil.which('arm-vita-eabi-nm') or str(Path.home() / 'vitasdk/bin/arm-vita-eabi-nm')
        out = subprocess.run([nm, str(STUB)], capture_output=True, text=True).stdout
        self.assertIn('sceGxmTextureValidate', out)
        self.assertNotIn('sceGxmTextureSetAnisoMode', out)

    def test_vitagl_accepts_only_an_anisotropy_of_one(self):
        src = (ROOT / 'third_party/vitaGL/source/textures.c').read_text(encoding='utf-8')
        self.assertIn('case GL_TEXTURE_MAX_ANISOTROPY_EXT: // Anisotropic Filter', src)
        self.assertRegex(src, r'GL_TEXTURE_MAX_ANISOTROPY_EXT: // Anisotropic Filter\s*\n#ifndef SKIP_ERROR_HANDLING\s*\n\s*if \(param != 1\)')
        info = (ROOT / 'third_party/vitaGL/source/get_info.c').read_text(encoding='utf-8')
        self.assertRegex(info, r'GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT:\s*\n\s*\*data = 1\.0f;')


class NothingIsBuilt(unittest.TestCase):
    def test_the_import_and_the_platform_file_are_gone(self):
        for rel in ('cmake/GxmAnisoImport.cmake', 'cmake/gxm_aniso_imports.yml', 'src/platform/gxm_texture.h',
                    'src/platform/gxm_texture.cpp'):
            self.assertFalse((ROOT / rel).exists(), rel)
        top = read('CMakeLists.txt')
        for needle in ('gxm_texture', 'gxm_aniso', 'GxmAnisoImport'):
            self.assertNotIn(needle, top)

    def test_no_source_calls_or_declares_anything_anisotropic(self):
        for path in (ROOT / 'src').rglob('*'):
            if path.suffix not in ('.cpp', '.h'):
                continue
            rel = path.relative_to(ROOT).as_posix()
            text = path.read_text(encoding='utf-8', errors='ignore')
            for needle in ('SetAnisoMode', 'EnableAnisotropy', 'EnableTextureAnisotropy', 'DescribeAnisotropy', 'ANISO-DIAG',
                           'SceGxmTexture'):
                self.assertNotIn(needle, text, f'{rel}: {needle}')
            # nothing sets the max-anisotropy parameter either (vitaGL would only accept 1)
            self.assertNotIn('GL_TEXTURE_MAX_ANISOTROPY', text, rel)

    def test_the_renderer_does_not_touch_the_gxm_texture_descriptor(self):
        for rel in ('src/engine/render/texture.cpp', 'src/engine/render/texture.h', 'src/engine/render/resource_set.cpp',
                    'src/engine/render/resource_set.h'):
            self.assertNotIn('vglGetGxmTexture', read(rel), rel)

    def test_one_boot_log_line(self):
        gs = read('src/app/game_set.cpp')
        self.assertEqual(gs.count(LOG_LINE), 1)
        self.assertEqual(len(re.findall(r'anisotropic', gs.replace(LOG_LINE, ''), re.I)), 1)   # only the comment above the line
        # right after the graphics loaded, before the sounds: one place, at load, never per frame
        self.assertLess(gs.index('GAMESET: FAIL the graphics did not load'), gs.index(LOG_LINE))
        self.assertLess(gs.index(LOG_LINE), gs.index('GAMESET: sounds'))


class Record(unittest.TestCase):
    def test_d172_records_the_reasons(self):
        text = read('docs/DECISIONS.md')
        entry = text[text.index('### D-172 '):text.index('\n## Proposed')]
        for needle in ('not available through the system API', '0xE719CBD4', 'firmware 3.65', 'Library function entry not found',
                       'vitaGL accepts only 1', '0x805b0003', 'ANISO-DIAG', 'RPCS3', 'vita-header-internal', 'SGX543',
                       'anisotropic filtering: not available (D-172)'):
            self.assertIn(needle, entry, needle)
        self.assertIn('not available through the system API', text[text.index('| [D-172]'):text.index('\n', text.index('| [D-172]'))])


if __name__ == '__main__':
    unittest.main()
