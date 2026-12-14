"""Post-port batch 2 (D-173), TODO C6: a small NEGATIVE texture LOD bias on the 3D world and model textures, instead of anisotropic
filtering (D-172: GXM cannot do it on the retail firmware). The GL / GXM calls cannot run on a host; these tests keep the Vita-only wiring
in step with the decision and keep the evidence honest:

  * the anisotropy experiments of 2026-12-12..14 are gone from the tree (no import stub, no platform GXM descriptor code, no min filter
    tricks); D-172 keeps their history,
  * vitaGL's GL_TEXTURE_LOD_BIAS is the one implementation: `glTexParameteri(..., GL_TEXTURE_LOD_BIAS, n)` stores n + 31 in the texture's
    own state and in the descriptor, and every later write of the descriptor uses that state, so the value sticks (read from the pinned
    sources); the unit is the field's, 1/8 mip level per step (Vita3K's reading of the field),
  * the value is LOCKED at -4 steps = -0.5 level (the owner's Vita A/B of 2026-12-14): one constant, no toggle, nothing debug-only is left,
  * the textures: 3D, mip chain, not the 11 left alone by name, the sign texture in, the glyph atlas never touched; ONE summary line,
  * only src/platform includes <psp2/...> (hard rule 8), vitaGL only in the renderer, one call at load, no per-frame work.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VGL = ROOT / 'third_party' / 'vitaGL' / 'source'


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


# Left alone by name (2026-12-14): the vignette sprite, the flat white texture, the five ending lightmaps and the four glimpse sprites.
# The floor signs' texture (sign.jpg.t9) is NOT in the list (it has a mip chain since batch 1, D-162; the owner's look decides).
EXCLUDED = ['gfx/fog.jpg.t9', 'gfx/white.jpg.t9'] + \
           [f'gfx/endingscene_lightmap{i}.jpg.t57' for i in range(5)] + [f'gfx/npc/glimpse{i}.png.t11' for i in range(1, 5)]


class Evidence(unittest.TestCase):
    def test_vitagl_sets_the_lod_bias_field_as_integer_steps_around_31(self):
        textures = (VGL / 'textures.c').read_text(encoding='utf-8')
        # glTexParameteri / glTexParameterf (the float is cast to an integer): the integer is the field's unit, 31 is the centre
        self.assertIn('tex->lod_bias = (uint32_t)(param + GL_MAX_TEXTURE_LOD_BIAS);', textures)
        self.assertIn('_glTexParameteri(tex, target, pname, (GLint)param);', textures)
        self.assertRegex(textures, r'case GL_TEXTURE_LOD_BIAS: // Distant LOD bias\n\t\t\ttex->lod_bias = \(uint32_t\)\(param \+ GL_MAX_TEXTURE_LOD_BIAS\);'
                                   r'\n\t\t\tif \(tex->status == TEX_VALID\) \{\n\t\t\t\tvglSetTexLodBias\(&tex->gxm_tex, tex->lod_bias\);')
        self.assertIn('#define GL_MAX_TEXTURE_LOD_BIAS               31', (VGL / 'vitaGL.h').read_text(encoding='utf-8'))
        self.assertIn('texture_slots[i].lod_bias = GL_MAX_TEXTURE_LOD_BIAS; // sceGxm range is 0 - (GL_MAX_TEXTURE_LOD_BIAS*2 + 1)', textures)
        utils = (VGL / 'utils' / 'gxm_utils.h').read_text(encoding='utf-8')
        self.assertIn('tex->control_words[0] = tex->control_words[0] & 0xF81FFFFF | (bias << 21);', utils)        # 6 bits, 21..26

    def test_every_rewrite_of_the_descriptor_uses_the_stored_bias(self):
        # upload paths and the custom-shader restore all write `tex->lod_bias`; the only other writer is a sampler object's `smp->lod_bias`
        # (the project uses no sampler object), so a stored bias is never lost by a filter change or a re-upload of the same texture
        sources = [p for p in VGL.rglob('*.[ch]') if p.name != 'gxm_utils.h']
        writes = []
        for p in sources:
            for line in p.read_text(encoding='utf-8').split('\n'):
                if 'vglSetTexLodBias(' in line:
                    writes.append((p.name, line.strip()))
        for name, line in writes:
            self.assertTrue('tex->lod_bias' in line or 'smp->lod_bias' in line, (name, line))
        self.assertGreaterEqual(len(writes), 8)
        for path in (ROOT / 'src').rglob('*.cpp'):
            self.assertNotIn('glBindSampler', path.read_text(encoding='utf-8', errors='ignore'), path.name)


class NothingOfTheAnisotropyExperimentsIsLeft(unittest.TestCase):
    def test_no_import_no_descriptor_code_no_min_filter_tricks(self):
        for rel in ('cmake/GxmAnisoImport.cmake', 'cmake/gxm_aniso_imports.yml', 'src/platform/gxm_texture.h',
                    'src/platform/gxm_texture.cpp', 'tests/test_anisotropy.py'):
            self.assertFalse((ROOT / rel).exists(), rel)
        top = read('CMakeLists.txt')
        for needle in ('gxm_texture', 'gxm_aniso', 'GxmAnisoImport'):
            self.assertNotIn(needle, top)
        for path in list((ROOT / 'src').rglob('*.cpp')) + list((ROOT / 'src').rglob('*.h')):
            rel = path.relative_to(ROOT).as_posix()
            text = re.sub(r'//[^\n]*', '', path.read_text(encoding='utf-8', errors='ignore'))      # the comments may name what failed
            for needle in ('SetAnisoMode', 'sceGxmTextureValidate', 'ANISO-DIAG', 'Anisotropy', 'Anisotropic', 'anisotropy', 'anisotropic',
                           'GL_TEXTURE_MAX_ANISOTROPY', 'vglGetGxmTexture', 'sceGxmTextureGetMipmapCount', 'ApplyAnisotropicMinFilter',
                           'kAnisoCombo', 'kJobAniso', 'kLodBiasCombo', 'kJobLodBias', 'LodBiasMode', 'SetLodBias', 'kLodBiasMode',
                           'lodBiasSteps_', 'ComboEvent::LodBias', 'LOD bias ->', 'LOD BIAS', 'noteUntilUs', 'DebugHud::note'):
                self.assertNotIn(needle, text, f'{rel}: {needle}')
        # no <psp2/gxm.h> anywhere outside the platform layer and main (rule 8), and nothing in the renderer touches a GXM descriptor
        for path in (ROOT / 'src').rglob('*'):
            if path.suffix in ('.cpp', '.h'):
                rel = path.relative_to(ROOT).as_posix()
                if '#include <psp2/gxm.h>' in path.read_text(encoding='utf-8', errors='ignore'):
                    self.assertTrue(rel.startswith('src/platform/') or rel == 'src/main.cpp', rel)


class Wiring(unittest.TestCase):
    def test_one_implementation_through_vitagl(self):
        tex = read('src/engine/render/texture.cpp')
        body = tex[tex.index('LodBiasStatus EnableTextureLodBias'):tex.index('void DestroyTexture')]
        self.assertIn('LodBiasStatus EnableTextureLodBias(Texture &texture) {', body)             # no value parameter: one value
        self.assertIn('texture.Is2dImage() || texture.mipCount < 2', body)
        self.assertIn('glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, kReleaseLodBiasSteps);', body)
        self.assertNotIn('glTexParameterf', re.sub(r'//[^\n]*', '', body))      # the float entry would only cast to an integer (the comment says so)
        self.assertIn('texture.lodBiased = true;', body)
        self.assertNotIn('<psp2/', tex)
        header = read('src/engine/render/texture.h')
        self.assertIn('constexpr int kLodBiasStepsPerLevel = 8;', header)
        self.assertIn('constexpr int kReleaseLodBiasSteps = -4;', header)             # -0.5 mip level: the locked, only value
        self.assertEqual(header.count('constexpr int kReleaseLodBiasSteps'), 1)
        self.assertEqual(-4 / 8, -0.5)
        self.assertIn('bool lodBiased = false;', header)

    def test_the_textures_and_the_one_summary_line(self):
        rs = read('src/engine/render/resource_set.cpp')
        body = rs[rs.index('void ResourceSet::EnableLodBias'):rs.index('void ResourceSet::SampleFreeMemory')]
        self.assertIn('texture.name == except[i]', body)
        self.assertIn('excluded && candidate', body)
        self.assertIn('for (NamedTexture &texture : textures_)', body)
        self.assertNotIn('fonts_', body)                                              # the glyph atlas is a font entry: never touched
        enable = body
        self.assertEqual(enable.count('log.Write('), 1)
        self.assertNotIn('SetLodBias', rs)                                           # no runtime change: the value is the constant
        self.assertIn('RESOURCES: texture LOD bias (D-173): %d/%d mip level (%.3f) on %u textures, %u left alone by name, %u not applicable', enable)
        gs = read('src/app/game_set.cpp')
        self.assertIn('deps_.resources->EnableLodBias(log, kNoLodBias, sizeof kNoLodBias / sizeof kNoLodBias[0]);', gs)
        names = re.findall(r'"(gfx/[^"]+\.t\d+)",', gs[gs.index('kNoLodBias[] = {'):gs.index('};', gs.index('kNoLodBias[] = {'))])
        self.assertEqual(sorted(names), sorted(EXCLUDED))
        block = gs[gs.index('kNoLodBias[] = {'):gs.index('};', gs.index('kNoLodBias[] = {'))]
        self.assertNotIn('sign.jpg', block)                                           # the sign texture is in (its look decides)
        self.assertIn('glyph atlas', gs)

    def test_it_survives_a_language_switch(self):
        rs = read('src/engine/render/resource_set.cpp')
        sw = rs[rs.index('bool ResourceSet::SwitchLanguage'):rs.index('bool ResourceSet::LoadMenu')]
        self.assertIn('const bool lodBiased = slot.value.lodBiased;', sw)
        self.assertLess(sw.index('slot.value = fresh;'), sw.index('EnableTextureLodBias(slot.value);'))
        # no re-apply in the draw path: vitaGL keeps the bias itself
        self.assertNotIn('LodBias', read('src/engine/render/scene_renderer.cpp'))

    def test_every_excluded_name_is_an_entry_of_the_plan(self):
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
            if 'EnableLodBias(' in text or 'EnableTextureLodBias(' in text:
                calls.append(path.relative_to(ROOT).as_posix())
        self.assertEqual(sorted(calls), ['src/app/game_set.cpp', 'src/engine/render/resource_set.cpp', 'src/engine/render/texture.cpp'])
        gs = read('src/app/game_set.cpp')
        load = gs[gs.index('LoadGame('):gs.index('GAMESET: sounds')]
        self.assertIn('EnableLodBias(log, kNoLodBias,', load)                          # right after LoadGame, before the host's game part
        self.assertNotIn('LodBias', read('src/engine/render/render_profile.h'))        # no per-profile switch: both D-108 profiles use it


class Record(unittest.TestCase):
    def test_the_decisions(self):
        text = read('docs/DECISIONS.md')
        # D-172: closed, the evidence chain
        d172 = text[text.index('### D-172 '):text.index('### D-173 ')]
        self.assertIn('Anisotropic filtering: not available through GXM on retail firmware', d172)
        for needle in ('vitaGL accepts only 1', '0x805b0003', 'ANISO-DIAG', 'PSP2SDK', '0xE719CBD4', 'firmware 3.65',
                       'Library function entry not found', 'MIPMAP_POINT', 'GL_NEAREST', 'Vita3K', 'OpenSK', 'galaxy-vita', 'SGX543',
                       'Rejected'):
            self.assertIn(needle, d172, needle)
        # D-173: accepted, the real step, the locked value, the owner's A/B, the toggle removed
        d173 = text[text.index('### D-173 '):text.index('### D-174 ')]
        self.assertIn('**Accepted**', d173)
        for needle in ('(lod_bias - 31) / 8', '1/8', 'kReleaseLodBiasSteps', '-0.5', 'locked', 'shimmering', 'debug toggle removed',
                       'Both D-108 profiles', '0 / -0.25 / -0.5 / -0.75'):
            self.assertIn(needle, d173, needle)
        # the debug toggle is history only: no live binding in the other docs, and D-153 has no third pair
        d153 = text[text.index('### D-153 '):text.index('### D-154 ')]
        self.assertNotIn('third pair', d153)
        for rel in ('docs/ARCHITECTURE.md', 'docs/IMPLEMENTATION_PLAN.md', 'docs/DEVELOPMENT.md', 'docs/STACK.md'):
            self.assertNotIn('Select + Square', read(rel), rel)
            self.assertNotIn('LOD BIAS', read(rel), rel)
        todo = read('docs/TODO.md')
        c6 = todo[todo.index('6. Anisotropic filtering (plan §21)'):todo.index('7. **DONE (D-161;')]
        self.assertNotIn('Select + Square', c6)
        self.assertIn('D-172', c6)
        self.assertIn('D-173', c6)
        self.assertIn('D-174', c6)
        self.assertIn('locked', c6)
        # D-174: a proposal only
        d174 = text[text.index('### D-174 '):text.index('\n## Open')]
        self.assertIn('Proposed', d174)
        for needle in ('world_ffp', 'derivatives', 'Shader Baker', 'not implemented'):
            self.assertIn(needle, d174, needle)
        # the index rows
        for d in ('D-172', 'D-173', 'D-174'):
            self.assertIn(f'| [{d}](#', text)


if __name__ == '__main__':
    unittest.main()
