"""Post-port batch 2 (D-172), TODO C6: anisotropic filtering of the world and model textures. The GXM calls cannot run on a host;
these tests keep the Vita-only wiring in step with the decision and keep the evidence honest:

  * the VitaSDK stub library does NOT export Sony's sceGxmTextureSetAnisoMode, so the project imports it by NID with a local stub
    (cmake/gxm_aniso_imports.yml + cmake/GxmAnisoImport.cmake, nothing changes in the global VitaSDK),
  * the NIDs of that import file match vita-headers' database for module and library, the function NID is the maintainer's,
  * no control-word bit and no filter value is written by hand any more: Sony's own function sets the mode on a COPY (the modes
    0x4000 and 1), sceGxmTextureValidate judges the copy (as is, min filter 1, min filter 2) and the texture itself changes only after
    that, or, when nothing validates, with Sony's own result unvalidated (TEST BUILD ONLY, maintainer 2026-12-14; first run: validate
    refused any min filter 2 and any bit 14 with 0x805B0003),
  * the first candidate gets ONE logging-only ANISO-DIAG block, taken before the texture is touched,
  * only src/platform includes <psp2/gxm.h> (hard rule 8), vitaGL only in the renderer,
  * 3D textures with mips only, never the excluded ones, called once after the load, no per-frame call.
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


# Left alone by name (2026-12-14): the vignette sprite, the flat white texture, the five ending lightmaps and the four glimpse sprites.
# The floor signs' texture (sign.jpg.t9) is NOT in the list any more (owner, 2026-12-14: batch 1 gave it a mip chain, D-162).
EXCLUDED = ['gfx/fog.jpg.t9', 'gfx/white.jpg.t9'] + \
           [f'gfx/endingscene_lightmap{i}.jpg.t57' for i in range(5)] + [f'gfx/npc/glimpse{i}.png.t11' for i in range(1, 5)]


class Evidence(unittest.TestCase):
    @unittest.skipUnless(shutil.which('arm-vita-eabi-nm') or (Path.home() / 'vitasdk/bin/arm-vita-eabi-nm').exists() and STUB.exists(),
                         'no VitaSDK')
    def test_the_stub_library_has_no_aniso_setter_and_does_have_validate(self):
        nm = shutil.which('arm-vita-eabi-nm') or str(Path.home() / 'vitasdk/bin/arm-vita-eabi-nm')
        out = subprocess.run([nm, str(STUB)], capture_output=True, text=True).stdout
        self.assertIn('sceGxmTextureValidate', out)
        self.assertIn('sceGxmTextureSetMinFilter', out)
        # If this ever fails, the SDK exports Sony's function itself: drop cmake/GxmAnisoImport.cmake (D-172 item 6).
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

    def test_the_project_local_import_of_sceGxmTextureSetAnisoMode(self):
        yml = read('cmake/gxm_aniso_imports.yml')
        # exactly one function, with the NID the maintainer quoted (psdevwiki's export list of libSceGxm)
        funcs = [f for f in re.findall(r'^\s+(\w+): (0x[0-9A-Fa-f]{8})\s*$', yml, re.M) if f[0] != 'nid']
        self.assertEqual(funcs, [('sceGxmTextureSetAnisoMode', '0xE719CBD4')])
        self.assertIn('sceGxmTextureGetAnisoMode is NOT imported', yml)     # no NID for it was found with evidence
        # module and library NIDs are the ones of vita-headers' own database, so vita-elf-create merges it into the SceGxm imports
        db = Path.home() / 'vitasdk' / 'share' / 'vita-headers' / 'db' / '360' / 'SceGxm.yml'
        if db.exists():
            head = db.read_text(encoding='utf-8')[:400]
            self.assertIn('nid: 0x0D0AA0CB', head)
            self.assertIn('nid: 0xF76B66BD', head)
            self.assertNotIn('Aniso', db.read_text(encoding='utf-8'))      # the database really lacks it: that is why we import it
        self.assertIn('nid: 0x0D0AA0CB', yml)
        self.assertIn('nid: 0xF76B66BD', yml)
        self.assertIn('kernel: false', yml)
        cm = read('cmake/GxmAnisoImport.cmake')
        self.assertIn('${VITA_LIBS_GEN}', cm)                                # the pinned VitaSDK's own generator
        self.assertIn('libSceGxm_stub.a', cm)
        self.assertNotIn('_weak', cm)                                        # strong import: an unknown NID stops the app at start
        self.assertNotIn('VITASDK}/arm-vita-eabi/lib', cm)                   # nothing is installed into the global SDK
        self.assertNotIn('make install', cm)
        top = read('CMakeLists.txt')
        self.assertIn('include(cmake/GxmAnisoImport.cmake)', top)
        self.assertRegex(top, r'SceGxm_stub gxm_aniso_import\n')

    def test_vitagl_accepts_only_an_anisotropy_of_one(self):
        src = (ROOT / 'third_party/vitaGL/source/textures.c').read_text(encoding='utf-8')
        self.assertIn('case GL_TEXTURE_MAX_ANISOTROPY_EXT: // Anisotropic Filter', src)
        self.assertRegex(src, r'GL_TEXTURE_MAX_ANISOTROPY_EXT: // Anisotropic Filter\s*\n#ifndef SKIP_ERROR_HANDLING\s*\n\s*if \(param != 1\)')
        info = (ROOT / 'third_party/vitaGL/source/get_info.c').read_text(encoding='utf-8')
        self.assertRegex(info, r'GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT:\s*\n\s*\*data = 1\.0f;')


class PlatformFile(unittest.TestCase):
    def test_sony_function_modes_validate_on_copies_and_the_write_order(self):
        cpp = read('src/platform/gxm_texture.cpp')
        self.assertIn('extern "C" int sceGxmTextureSetAnisoMode(SceGxmTexture *texture, unsigned int mode);', cpp)
        self.assertIn('constexpr unsigned kModes[2] = {0x4000u, 1u};', cpp)
        self.assertIn('static_assert(kMinFilterTwo == SCE_GXM_TEXTURE_FILTER_MIPMAP_LINEAR', cpp)
        # nothing is set by hand any more: no control word bit constant, no |= on a control word outside the min filter field
        self.assertNotIn('kAnisoEnabled', cpp)
        self.assertNotIn('|= 0x', cpp)
        self.assertIn('words.w[0] = (words.w[0] & ~0x00000C00u) | ((filter << 10) & 0x00000C00u);', cpp)   # the min filter field of a COPY
        apply = cpp[cpp.index('AnisotropyResult EnableTextureAnisotropy'):cpp.index('void DescribeAnisotropyValidation')]
        self.assertNotIn('sceGxmTextureSetMinFilter', apply)
        # Sony's function is called on a copy (TrySonyMode), mode 0x4000 first, then 1
        self.assertIn('TrySonyMode(before, kModes[i])', apply)
        self.assertIn('SceGxmTexture copy;\n    Write(copy, base);', cpp)
        self.assertIn('attempt.code == 0 && attempt.changed', apply)
        # the validated candidates: as made, min filter 1, min filter 2
        self.assertIn('const Words variants[3] = {sony.words, WithMinFilter(sony.words, kMinFilterLinear), '
                      'WithMinFilter(sony.words, kMinFilterTwo)};', apply)
        self.assertLess(apply.index('if (Validate(candidate) == 0) {'), apply.index('Write(*texture, candidate);'))
        # nothing validated: Sony's descriptor as it is, WITHOUT validation, and the result says so
        self.assertLess(apply.index('Write(*texture, candidate);'), apply.index('Write(*texture, sony.words);'))
        self.assertIn('return AnisotropyResult::EnabledUnvalidated;', apply)
        self.assertIn('return AnisotropyResult::Enabled;', apply)
        # Sony's function failed or changed nothing for both modes: the texture is not touched
        self.assertRegex(apply, r'if \(!found\) \{\s*return AnisotropyResult::Rejected;\s*\}')
        self.assertLess(apply.index('return AnisotropyResult::Rejected;'), apply.index('Write(*texture'))
        # the cases it must leave alone
        self.assertIn('SCE_GXM_TEXTURE_LINEAR_STRIDED', apply)
        self.assertIn('sceGxmTextureGetMipmapCount(texture) < 2', apply)
        # the header says what the unvalidated branch is
        header = read('src/platform/gxm_texture.h')
        self.assertIn('TEST BUILD ONLY', header)
        self.assertIn('PSP2SDK is a community (reverse-engineered) SDK', header)

    def test_diagnostic_block_is_logging_only_and_complete(self):
        cpp = read('src/platform/gxm_texture.cpp')
        diag = cpp[cpp.index('void DescribeAnisotropyValidation'):]
        # control words, vitaGL's descriptor validated as is / min 1 / min 2, then Sony's function per mode with its words before / after
        for needle in ('word0=0x%08x word1=0x%08x word2=0x%08x word3=0x%08x', "vitaGL's descriptor: ",
                       'validate as-is=0x%08x min1=0x%08x min2=0x%08x',
                       'sceGxmTextureSetAnisoMode(copy, 0x%x) returned 0x%08x, changed=%d: word0 0x%08x -> 0x%08x word1 0x%08x -> 0x%08x',
                       'word2 0x%08x -> 0x%08x word3 0x%08x -> 0x%08x', 'for (const unsigned mode : kModes) {'):
            self.assertIn(needle, diag)
        # nothing in it writes to the real texture: every change is on a Words copy or a local SceGxmTexture
        self.assertNotIn('Write(*texture', diag)
        self.assertIsNone(re.search(r'(?<!SceGxmTexture )\*texture = ', diag))     # no assignment through the texture pointer
        # only ONE block, for the first candidate, taken BEFORE the texture is changed
        rs = read('src/engine/render/resource_set.cpp')
        self.assertEqual(rs.count('DescribeTextureAnisotropy('), 1)
        self.assertIn('if (candidate && !diagnosed) {', rs)
        self.assertLess(rs.index('DescribeTextureAnisotropy('), rs.index('EnableTextureAnisotropy(texture.value, report)'))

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
        self.assertIn('platform::EnableTextureAnisotropy(vglGetGxmTexture(GL_TEXTURE_2D), report)', tex)
        self.assertIn('platform::DescribeAnisotropyValidation(vglGetGxmTexture(GL_TEXTURE_2D), out, capacity);', tex)
        self.assertNotIn('<psp2/', tex)

    def test_library_cmake(self):
        self.assertIn('src/platform/gxm_texture.cpp', read('CMakeLists.txt'))


class Wiring(unittest.TestCase):
    def test_only_3d_textures_with_mips_and_not_the_excluded_ones(self):
        tex = read('src/engine/render/texture.cpp')
        body = tex[tex.index('AnisotropyStatus EnableTextureAnisotropy'):tex.index('void DescribeTextureAnisotropy')]
        self.assertIn('texture.Is2dImage() || texture.mipCount < 2', body)
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableAnisotropy'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('texture.name == except[i]', body)
        self.assertIn('anisotropy not set for %s: sceGxmTextureSetAnisoMode returned', body)
        # the unvalidated branch is announced per texture and in the summary line (TEST BUILD ONLY)
        self.assertIn('WITHOUT validate (TEST BUILD ONLY, D-172)', body)
        self.assertIn('enabled WITHOUT validate (test build only: nothing validated', body)
        gs = read('src/app/game_set.cpp')
        self.assertIn('deps_.resources->EnableAnisotropy(log, kNoAnisotropy, sizeof kNoAnisotropy / sizeof kNoAnisotropy[0]);', gs)
        names = re.findall(r'"(gfx/[^"]+\.t\d+)",', gs[gs.index('kNoAnisotropy[] = {'):gs.index('};', gs.index('kNoAnisotropy[] = {'))])
        self.assertEqual(sorted(names), sorted(EXCLUDED))

    def test_the_sign_texture_gets_it_and_the_glyph_atlas_does_not(self):
        gs = read('src/app/game_set.cpp')
        block = gs[gs.index('kNoAnisotropy[] = {'):gs.index('};', gs.index('kNoAnisotropy[] = {'))]
        self.assertNotIn('sign.jpg', block)                     # owner, 2026-12-14: the floor sign texture itself gets the mode
        self.assertIn('D-162', gs)                              # because batch 1 samples it with its mip chain
        self.assertIn('glyph atlas', gs)                        # the Pretext atlas (a font entry, bleed-free to level 3) is left alone
        # the atlas is a FONT entry: ResourceSet::EnableAnisotropy only walks the textures
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableAnisotropy'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('for (NamedTexture &texture : textures_)', body)
        self.assertNotIn('fonts_', body)

    def test_every_excluded_name_is_an_entry_of_the_plan(self):
        # entry name = plan path + ".t<flags>": the plan paths must exist (a renamed texture would silently get the mode)
        import sys
        sys.path.insert(0, str(ROOT / 'tools'))
        from assets import plan
        if not plan.GAME_DIR.is_dir():
            self.skipTest('reference/original not present')
        items, _ = plan.build_plan()
        paths = {i.path for i in items}
        for name in EXCLUDED:
            self.assertIn(re.sub(r'\.t\d+$', '', name), paths, name)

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
        self.assertIn('EnableAnisotropy(log, kNoAnisotropy,', load)          # right after LoadGame, before the host's game part
        # the renderer's draw path has no aniso call: the descriptor is set at load only
        self.assertNotIn('Anisotropy', read('src/engine/render/scene_renderer.cpp'))
        self.assertNotIn('Anisotropy', read('src/engine/render/render_profile.h'))      # no per-profile switch: both D-108 profiles use it


if __name__ == '__main__':
    unittest.main()
