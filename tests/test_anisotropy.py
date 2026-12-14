"""Post-port batch 2 (D-172), TODO C6: anisotropic filtering by the galaxy-vita method. The GXM calls cannot run on a host; these tests keep
the Vita-only wiring in step with the decision and keep the evidence honest:

  * what failed is not coming back: vitaGL accepts only an anisotropy of 1, sceGxmTextureValidate rejects min filter 2 and bit 14,
    sceGxmTextureSetAnisoMode is not in firmware 3.65 (the owner's crash dump), so there is NO NID import, NO bit 14, NO validate
    gate, NO unvalidated test path and NO diagnostic block in the tree,
  * what is built: the min filter field (control word 0, bits 10-11) of vitaGL's descriptor of a trilinear texture with a mip chain gets
    ONE constant (3), nothing else is touched,
  * vitaGL does not overwrite it later: the writers of the field are the upload and glTexParameteri paths (the fixed-function draw
    path is never used, the custom-shader draw path only rewrites a texture that a sampler object overrode, and none is used), and the
    two places that re-set the filter of a treated texture (the language switch, the base-level-only draw) apply it again,
  * the 19 textures: 3D, mip chain, not the 11 left alone by name, the sign texture IN, the glyph atlas never touched; ONE summary line,
  * only src/platform includes <psp2/gxm.h> (hard rule 8), vitaGL only in the renderer, one call at load, no per-frame work.
"""
import re
import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STUB = Path.home() / 'vitasdk' / 'arm-vita-eabi' / 'lib' / 'libSceGxm_stub.a'


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


# Left alone by name (2026-12-14): the vignette sprite, the flat white texture, the five ending lightmaps and the four glimpse sprites.
# The floor signs' texture (sign.jpg.t9) is NOT in the list (owner, 2026-12-14: batch 1 gave it a mip chain, D-162).
EXCLUDED = ['gfx/fog.jpg.t9', 'gfx/white.jpg.t9'] + \
           [f'gfx/endingscene_lightmap{i}.jpg.t57' for i in range(5)] + [f'gfx/npc/glimpse{i}.png.t11' for i in range(1, 5)]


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

    def test_vitagl_writes_the_min_filter_field_exactly_like_the_platform_file(self):
        utils = (ROOT / 'third_party/vitaGL/source/utils/gxm_utils.h').read_text(encoding='utf-8')
        self.assertIn('tex->control_words[0] = ((minFilter << 10) & 0xC00) | tex->control_words[0] & 0xFFFFF3FF;', utils)
        self.assertIn('tex->control_words[0] = mipFilter & 0x200 | tex->control_words[0] & 0xFFFFFDFF;', utils)

    def test_who_rewrites_the_min_filter_field_in_vitagl(self):
        # The pinned vitaGL: the writers outside gxm_utils.h are textures.c (glTexParameteri and the upload / mipmap paths, all at load),
        # ffp.c (the fixed-function draw path: never used, hard rule 7), framebuffers.c (the glBlitFramebuffer path, on the colour
        # attachment of a framebuffer: a render target, not a world texture) and custom_shaders.c, where the draw path writes
        # `tex->min_filter` ONLY in the branch `else if (tex->overridden)`, i.e. after a sampler object overrode the texture.
        root = ROOT / 'third_party/vitaGL/source'
        writers = sorted(p.name for p in root.rglob('*.[ch]') if p.name != 'gxm_utils.h' and 'vglSetTexMinFilter(' in p.read_text(encoding='utf-8'))
        self.assertEqual(writers, ['custom_shaders.c', 'ffp.c', 'framebuffers.c', 'textures.c'])
        lines = (root / 'custom_shaders.c').read_text(encoding='utf-8').split('\n')
        restores = [i for i, line in enumerate(lines) if 'vglSetTexMinFilter(&tex->gxm_tex, tex->min_filter);' in line]
        self.assertEqual(len(restores), 6)
        for i in restores:
            self.assertIn('} else if (tex->overridden) {', lines[i - 1])
        for path in (ROOT / 'src').rglob('*.cpp'):
            self.assertNotIn('glBindSampler', path.read_text(encoding='utf-8', errors='ignore'), path.name)


class NothingThatFailedIsLeft(unittest.TestCase):
    def test_no_import_no_bit_14_no_validate_no_diagnostic(self):
        for rel in ('cmake/GxmAnisoImport.cmake', 'cmake/gxm_aniso_imports.yml'):
            self.assertFalse((ROOT / rel).exists(), rel)
        top = read('CMakeLists.txt')
        for needle in ('gxm_aniso', 'GxmAnisoImport'):
            self.assertNotIn(needle, top)
        for path in list((ROOT / 'src').rglob('*.cpp')) + list((ROOT / 'src').rglob('*.h')):
            rel = path.relative_to(ROOT).as_posix()
            text = re.sub(r'//[^\n]*', '', path.read_text(encoding='utf-8', errors='ignore'))      # the comments may name what failed
            for needle in ('SetAnisoMode', 'sceGxmTextureValidate', 'ANISO-DIAG', 'DescribeAnisotropy', 'WITHOUT validate', '0x4000u',
                           'kAnisoEnabled', 'GL_TEXTURE_MAX_ANISOTROPY'):
                self.assertNotIn(needle, text, f'{rel}: {needle}')


class PlatformFile(unittest.TestCase):
    def test_one_constant_one_field_nothing_else(self):
        cpp = read('src/platform/gxm_texture.cpp')
        header = read('src/platform/gxm_texture.h')
        self.assertIn('constexpr unsigned kAnisotropicMinFilter = 3;', header)
        self.assertIn('static_assert(kAnisotropicMinFilter == SCE_GXM_TEXTURE_FILTER_MIPMAP_POINT', cpp)
        self.assertIn('constexpr std::uint32_t kMinFilterMask = 0x00000C00u;', cpp)
        self.assertIn('constexpr unsigned kMinFilterShift = 10;', cpp)
        self.assertIn('word0 = (word0 & ~kMinFilterMask) | ((value << kMinFilterShift) & kMinFilterMask);', cpp)
        # only control word 0 is read and written (four bytes), only that field changes
        self.assertEqual(cpp.count('std::memcpy(texture, &word0, sizeof word0);'), 1)
        self.assertEqual(cpp.count('memcpy('), 2)
        # applicable: not linear-strided, two or more mip levels, mip filter on, min filter LINEAR (or already ours)
        self.assertIn('sceGxmTextureGetType(texture) == SCE_GXM_TEXTURE_LINEAR_STRIDED', cpp)
        self.assertIn('sceGxmTextureGetMipmapCount(texture) < 2', cpp)
        self.assertIn('(word0 & kMipFilterBit) == 0', cpp)
        self.assertIn('minFilter < kPlainMinFilter || minFilter > 3', cpp)       # LINEAR, 2 or 3 (a POINT field is not trilinear)
        self.assertIn('value < kPlainMinFilter || value > 3', cpp)               # only 1 (none), 2 and 3 are written
        self.assertIn('constexpr unsigned kPlainMinFilter = 1;', header)
        # the header says what is known and what is not
        self.assertIn('galaxy-vita', header)
        self.assertIn('NOT measured or seen by this project', header)

    def test_layering(self):
        for path in (ROOT / 'src').rglob('*'):
            if path.suffix not in ('.cpp', '.h'):
                continue
            rel = path.relative_to(ROOT).as_posix()
            text = path.read_text(encoding='utf-8', errors='ignore')
            if '#include <psp2/gxm.h>' in text:
                self.assertTrue(rel.startswith('src/platform/') or rel == 'src/main.cpp', f'{rel}: <psp2/gxm.h> outside platform/ (rule 8)')
        tex = read('src/engine/render/texture.cpp')
        self.assertIn('platform::ApplyAnisotropicMinFilter(vglGetGxmTexture(GL_TEXTURE_2D), value)', tex)
        self.assertNotIn('<psp2/', tex)
        for path in (ROOT / 'src').rglob('*.cpp'):
            if 'vglGetGxmTexture' in path.read_text(encoding='utf-8', errors='ignore'):
                self.assertEqual(path.name, 'texture.cpp')

    def test_library_cmake(self):
        self.assertIn('src/platform/gxm_texture.cpp', read('CMakeLists.txt'))


class Wiring(unittest.TestCase):
    def test_only_3d_textures_with_mips_and_not_the_excluded_ones(self):
        tex = read('src/engine/render/texture.cpp')
        body = tex[tex.index('AnisotropyStatus EnableTextureAnisotropy'):tex.index('void DestroyTexture')]
        self.assertIn('texture.Is2dImage() || texture.mipCount < 2', body)
        self.assertIn('texture.anisotropyFilter = static_cast<std::uint8_t>(value);', body)
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableAnisotropy'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('texture.name == except[i]', body)
        self.assertIn('excluded && candidate', body)
        gs = read('src/app/game_set.cpp')
        self.assertIn('deps_.resources->EnableAnisotropy(log, kNoAnisotropy, sizeof kNoAnisotropy / sizeof kNoAnisotropy[0]);', gs)
        names = re.findall(r'"(gfx/[^"]+\.t\d+)",', gs[gs.index('kNoAnisotropy[] = {'):gs.index('};', gs.index('kNoAnisotropy[] = {'))])
        self.assertEqual(sorted(names), sorted(EXCLUDED))

    def test_one_summary_line_and_no_per_texture_lines(self):
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableAnisotropy'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertEqual(body.count('log.Write('), 1)
        self.assertIn('RESOURCES: anisotropic filtering (D-172, galaxy-vita method): min filter %u on %u textures, %u left alone by name, '
                      '%u not "\n              "applicable', body)

    def test_the_sign_texture_gets_it_and_the_glyph_atlas_does_not(self):
        gs = read('src/app/game_set.cpp')
        block = gs[gs.index('kNoAnisotropy[] = {'):gs.index('};', gs.index('kNoAnisotropy[] = {'))]
        self.assertNotIn('sign.jpg', block)                     # owner, 2026-12-14: the floor sign texture itself gets the mode
        self.assertIn('D-162', gs)                              # because batch 1 samples it with its mip chain
        self.assertIn('glyph atlas', gs)                        # the Pretext atlas (a font entry, bleed-free to level 3) is left alone
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableAnisotropy'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('for (NamedTexture &texture : textures_)', body)
        self.assertNotIn('fonts_', body)

    def test_it_is_applied_again_where_vitagl_rewrites_the_filter(self):
        rs = read('src/engine/render/resource_set.cpp')
        sw = rs[rs.index('bool ResourceSet::SwitchLanguage'):rs.index('void ResourceSet::EnableAnisotropy')]
        self.assertIn('const unsigned anisotropyFilter = slot.value.anisotropyFilter;', sw)
        self.assertLess(sw.index('slot.value = fresh;'), sw.index('EnableTextureAnisotropy(slot.value, anisotropyFilter);'))
        # the label texture is a language texture with a mip chain (en.pak / ru.pak): the only one that this path treats today
        sr = read('src/engine/render/scene_renderer.cpp')
        restore = sr[sr.index('GL_LINEAR_MIPMAP_LINEAR); // texture.cpp: the entry'):]
        restore = restore[:restore.index('return true;')]
        self.assertIn('if (tex0->gpu->anisotropyFilter != 0) {', restore)
        self.assertIn('ReapplyBoundTextureAnisotropy(tex0->gpu->anisotropyFilter);', restore)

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
            if 'EnableAnisotropy(' in text or 'EnableTextureAnisotropy(' in text or 'ApplyAnisotropicMinFilter(' in text:
                calls.append(path.relative_to(ROOT).as_posix())
        self.assertEqual(sorted(calls), ['src/app/game_set.cpp', 'src/engine/render/resource_set.cpp',
                                         'src/engine/render/texture.cpp', 'src/platform/gxm_texture.cpp'])
        gs = read('src/app/game_set.cpp')
        load = gs[gs.index('LoadGame('):gs.index('GAMESET: sounds')]
        self.assertIn('EnableAnisotropy(log, kNoAnisotropy,', load)          # right after LoadGame, before the host's game part
        self.assertNotIn('Anisotropy', read('src/engine/render/render_profile.h'))      # no per-profile switch: both D-108 profiles use it
        # the draw path has one use: the re-apply after the base-level-only draw (item 3 of D-172)
        self.assertEqual(read('src/engine/render/scene_renderer.cpp').count('Anisotropy'), 1)


class DebugToggle(unittest.TestCase):
    """Owner request 2026-12-14 (via the maintainer): a DEBUG-ONLY toggle none -> 2 -> 3 of the treated textures' min filter."""

    def test_the_combination_and_its_event(self):
        combo = read('src/debug/debug_combo.h')
        self.assertIn('constexpr std::uint32_t kAnisoCombo = kButtonSelect | kButtonSquare;', combo)
        self.assertIn('constexpr const char *kAnisoComboText = "Select + Square";', combo)
        self.assertIn('enum class ComboEvent : std::uint8_t { None, Enable, Disable, Anisotropy };', combo)
        self.assertIn('if (anisoEdge && debugOn) {', combo)             # read only while debug mode is on
        flow = read('src/app/app_flow.cpp')
        self.assertIn('if (event == debug::ComboEvent::Anisotropy && canOpen) {', flow)
        self.assertIn('api.tools.SetAnisotropyMode((api.tools.AnisotropyMode() + 1) % debug::kAnisotropyModeCount);', flow)
        # the Square press that completes the combination, and a Select press that waits for it, never reach the view that is up
        self.assertIn('(anisoPress && d.bit == debug::kButtonSquare)', flow)
        self.assertIn('d.bit == debug::kButtonSelect ? (anisoPress || disablePress)', flow)
        self.assertIn('{debug::kButtonSelect, 0}};', flow)

    def test_the_mode_is_one_index_plus_one_and_the_release_default_is_the_constant(self):
        state = read('src/debug/debug_state.h')
        self.assertIn('constexpr int kAnisotropyModeCount = 3;', state)
        self.assertIn('constexpr const char *kAnisotropyModeName[kAnisotropyModeCount] = {"none", "2", "3"};', state)
        self.assertIn('constexpr int kAnisotropyDefaultMode = 2;', state)
        self.assertIn('virtual int AnisotropyMode() const = 0;', state)
        self.assertIn('virtual void SetAnisotropyMode(int mode) = 0;', state)
        host = read('src/debug/render_test.cpp')
        self.assertIn('static_assert(platform::kAnisotropicMinFilter == static_cast<unsigned>(kAnisotropyDefaultMode) + 1', host)
        self.assertIn('static_assert(platform::kPlainMinFilter == 1', host)
        self.assertIn('anisoRequestFilter.store(static_cast<unsigned>(mode) + 1u', host)

    def test_the_render_thread_writes_the_descriptors_and_one_line_and_a_note_say_so(self):
        host = read('src/debug/render_test.cpp')
        self.assertIn('kJobScene, kJobWalk, kJobAnim, kJobSound, kJobPage, kJobFree, kJobAniso', host)
        job = host[host.index('case kJobAniso:'):]
        job = job[:job.index('break;')]
        self.assertIn('resources->SetAnisotropyMode(anisoRequestFilter.load', job)             # render thread: RunPendingJob
        body = host[host.index('void RenderTest::Impl::SetAnisotropyMode(int mode) {'):host.index('void RenderTest::Impl::DisableDebug() {')]
        self.assertIn('RunJob(kJobAniso)', body)
        self.assertIn('logQueue.Push("DEBUG: anisotropy mode -> %s (%u textures)", kAnisotropyModeName[mode], count);', body)
        self.assertIn('std::snprintf(noteText, sizeof noteText, "ANISOTROPY %s", kAnisotropyModeName[mode]);', body)
        self.assertIn('noteUntilUs = platform::MonotonicMicros() + 2000000u;', body)              # about 2 s
        fill = host[host.index('void RenderTest::Impl::FillDebugHud'):]
        fill = fill[:fill.index('\n}\n')]
        self.assertIn('platform::MonotonicMicros() < noteUntilUs', fill)
        self.assertIn('std::memcpy(out.note, noteText, sizeof out.note);', fill)
        overlay = read('src/debug/debug_overlay.cpp')
        self.assertIn("if (hud.note[0] != '\\0') {", overlay)
        self.assertIn('char note[48] = {};', read('src/debug/debug_overlay.h'))

    def test_not_saved_and_debug_off_puts_it_back(self):
        host = read('src/debug/render_test.cpp')
        off = host[host.index('void RenderTest::Impl::DisableDebug() {'):]
        off = off[:off.index('\n}\n')]
        self.assertIn('SetAnisotropyMode(kAnisotropyDefaultMode);', off)
        self.assertLess(off.index('dbg.enabled = false;'), off.index('SetAnisotropyMode(kAnisotropyDefaultMode);'))
        # nothing of it is in the save data or the settings
        for rel in ('src/core/save_data.h', 'src/core/save_data.cpp', 'src/app/screens/settings_screen.cpp'):
            self.assertNotIn('nisotrop', read(rel), rel)
        # the resource set keeps the release value until the toggle changes it, and a launch starts at it
        self.assertIn('unsigned anisotropyMode_ = platform::kAnisotropicMinFilter;', read('src/engine/render/resource_set.h'))

    def test_the_menu_entry(self):
        screen = read('src/app/screens/debug_views_screen.cpp')
        self.assertIn('"Anisotropy (min filter)", {"none (trilinear)", "2", "3 (release)"}', screen)
        self.assertIn('[&tools]() { return tools.AnisotropyMode(); }, [&tools](int i) { tools.SetAnisotropyMode(i); }', screen)
        self.assertIn('Select + Square cycles it in the world.', screen)

    def test_only_the_treated_textures_are_changed_and_it_is_a_render_thread_job(self):
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('unsigned ResourceSet::SetAnisotropyMode'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('if (texture.value.anisotropyFilter != 0 && EnableTextureAnisotropy(texture.value, minFilter)', body)
        self.assertIn('anisotropyMode_ = minFilter;', body)
        # the host calls it only from the render thread's job, never from the simulation thread directly
        host = read('src/debug/render_test.cpp')
        self.assertEqual(host.count('resources->SetAnisotropyMode('), 1)


class Record(unittest.TestCase):
    def test_d172_records_what_failed_what_works_and_the_choice(self):
        text = read('docs/DECISIONS.md')
        entry = text[text.index('### D-172 '):text.index('\n## Proposed')]
        for needle in ('galaxy-vita', 'vglSetAnisotropicFilter', 'GXV_ANISO', 'vitaGL accepts only 1', '0x805b0003', 'ANISO-DIAG',
                       '0xE719CBD4', 'firmware 3.65', 'Library function entry not found', 'RPCS3', 'vita-header-internal', 'SGX543',
                       'kAnisotropicMinFilter', 'owner\'s look', 'Select + Square', 'DEBUG: anisotropy mode -> none|2|3 (N textures)'):
            self.assertIn(needle, entry, needle)
        row = text[text.index('| [D-172]'):text.index('\n', text.index('| [D-172]'))]
        self.assertIn('galaxy-vita', row)


if __name__ == '__main__':
    unittest.main()
