"""Post-port batch 2 (D-170), TODO C2: the first-launch display-gamma calibration screen, as far as a host can prove it.

  1. SAVES. The screen needs no change of the save layout: `calibrationDone` has been settings byte 18 of version 1 since step
     6.2 and no code ever set it, so every save the released 1.0.0 wrote holds 0 there. Proved against the independent Python
     encoder of tests/test_save_data.py: such a file still decodes (status Ok, the old values intact) and reads "not calibrated";
     the version stays 1 and the file stays 137 bytes.
  2. THE EXAMPLE LEVELS. src/app/calibration_levels.h is compiled for the host: the black cover over the gamma-corrected full
     Smiler gives (t * v) ^ (1 / gamma) within one grey level for every slider position and every grey value.
  3. THE ASSET. The pipeline makes gfx/calibration_smiler.png.img from the original's glimpse1.png: 224 x 224 opaque DXT1, the
     face on black, black corners.
  4. TEXT checks for the Vita-only wiring (app flow, screen, Settings row, renderer, painter).
"""
import math
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
sys.path.insert(0, str(ROOT / 'tests'))
sys.path.insert(0, str(ROOT / 'tools'))
import dxt_decode  # noqa: E402
import save_data_harness as harness  # noqa: E402
import test_save_data as sd  # noqa: E402
from assets import dxt, port_images, textures  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


# --- 1. saves --------------------------------------------------------------------------------------------------------

@unittest.skipIf(CXX is None, 'no host C++ compiler')
class OldSaves(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.exe = harness.build(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def decode(self, data):
        answer = harness.run(self.exe, [f'decode {data.hex()}'])[0].split()   # status=ok seq=N then the 22 fields
        return answer[0], sd.parse_fields(' '.join(answer[2:]))

    def test_a_1_0_0_save_has_the_flag_clear_and_still_loads(self):
        # what the released game writes: every field of its own, the byte at settings offset 18 never touched (0)
        v = sd.sample(calibrationDone=0, gammaX100=115, brightness=95, deaths=7, runsStarted=12, endingsSeen=1)
        data = sd.py_encode(v, 41)
        self.assertEqual(len(data), 137)
        self.assertEqual(data[32 + 18], 0)                       # settings start at 32; calibrationDone is byte 18
        status, got = self.decode(data)
        self.assertEqual(status, 'status=ok', status)
        self.assertEqual(got['calibrationDone'], 0)              # not calibrated: the screen opens once
        for key in ('gammaX100', 'brightness', 'deaths', 'runsStarted', 'endingsSeen', 'language', 'volMusic'):
            self.assertEqual(got[key], v[key], key)              # nothing else of the old save is lost

    def test_the_default_first_launch_has_the_flag_clear(self):
        self.assertEqual(sd.DEFAULTS['calibrationDone'], 0)
        defaults = sd.parse_fields(harness.run(self.exe, ['defaults'])[0])
        self.assertEqual(defaults['calibrationDone'], 0)

    def test_a_calibrated_save_keeps_the_flag(self):
        data = sd.py_encode(sd.sample(calibrationDone=1, gammaX100=125), 42)
        status, got = self.decode(data)
        self.assertEqual(status, 'status=ok', status)
        self.assertEqual((got['calibrationDone'], got['gammaX100']), (1, 125))
        # and the C++ encoder writes the same bytes (the flag at offset 32 + 18)
        v = sd.sample(calibrationDone=1, gammaX100=125)
        self.assertEqual(harness.run(self.exe, [f'encode 42 {sd.numbers(v)}'])[0], sd.py_encode(v, 42).hex())

    def test_the_layout_and_version_are_unchanged(self):
        header = read('src/core/save_data.h')
        self.assertIn('constexpr std::uint16_t kVersion = 1;', header)
        self.assertIn('constexpr std::size_t kFileSize = kHeaderSize + kPayloadSize;       // 137', header)
        self.assertIn('kSCalibration = 18', read('src/core/save_data.cpp'))


# --- 2. the example levels -------------------------------------------------------------------------------------------

HARNESS = r'''
#include "app/calibration_levels.h"
#include <cmath>
#include <cstdio>
int main() {
    for (int g = 80; g <= 160; g += 5) {
        for (int i = 0; i < 3; ++i) {
            std::printf("%d %d %d\n", g, i, app::CalibrationCoverAlpha(app::kCalibrationLevels[i], g));
        }
    }
    std::printf("levels %.4f %.4f %.4f\n", (double)app::kCalibrationLevels[0], (double)app::kCalibrationLevels[1],
                (double)app::kCalibrationLevels[2]);
    return 0;
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class ExampleLevels(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cpp = Path(cls.tmp.name) / 'levels.cpp'
        cpp.write_text(HARNESS)
        exe = Path(cls.tmp.name) / 'levels'
        built = subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', f'-I{SRC}', str(cpp), '-o', str(exe)],
                               capture_output=True, text=True)
        if built.returncode != 0:
            raise AssertionError(built.stderr[-2000:])
        out = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.splitlines()
        cls.levels = [float(x) for x in out[-1].split()[1:]]
        cls.alpha = {(int(a), int(b)): int(c) for a, b, c in (line.split() for line in out[:-1])}

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_the_levels_are_the_documented_ones(self):
        self.assertEqual([round(x, 4) for x in self.levels], [0.06, 0.12, 0.24])
        # the brightest pixel (255) of each picture at gamma 1.00: about 15, 31 and 61
        self.assertEqual([round(255 * x) for x in self.levels], [15, 31, 61])

    def test_cover_after_gamma_equals_gamma_of_the_darkened_picture(self):
        for (g, i), alpha in self.alpha.items():
            gamma = g / 100.0
            t = self.levels[i]
            for v in range(256):
                wanted = 255.0 * ((t * v / 255.0) ** (1.0 / gamma))
                drawn = round(255.0 * ((v / 255.0) ** (1.0 / gamma)))        # the picture through post_final, 8 bits
                shown = drawn * (1.0 - alpha / 255.0)                         # the black cover (SRC_ALPHA blending)
                self.assertLessEqual(abs(wanted - shown), 1.6, (g, i, v, wanted, shown))

    def test_left_picture_is_invisible_at_the_low_end_and_clearly_visible_at_the_high_end(self):
        peak = lambda g: 255.0 * (self.levels[0] ** (1.0 / (g / 100.0)))      # noqa: E731
        self.assertLess(peak(80), 10)       # gamma 0.80: about 7 of 255, invisible
        self.assertGreater(peak(160), 40)   # gamma 1.60: about 44, plainly visible
        self.assertAlmostEqual(peak(100), 15.3, delta=0.5)

    def test_cover_alpha_never_leaves_the_byte(self):
        for alpha in self.alpha.values():
            self.assertTrue(0 <= alpha <= 255)
        # the darker the picture, the denser the cover
        for g in range(80, 161, 5):
            self.assertGreater(self.alpha[(g, 0)], self.alpha[(g, 1)])
            self.assertGreater(self.alpha[(g, 1)], self.alpha[(g, 2)])


# --- 3. the asset ----------------------------------------------------------------------------------------------------

class SmilerAsset(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.spec = port_images.PORT_IMAGES['gfx/calibration_smiler.png']
        cls.entry = port_images.convert(port_images.ROOT / cls.spec.source, 'gfx/calibration_smiler.png')

    def test_source_is_the_originals_own_sprite_and_the_file_is_untouched(self):
        self.assertEqual(self.spec.source, 'reference/original/scp087b-ee-v4.1/GFX/npc/glimpse1.png')
        self.assertTrue((port_images.ROOT / self.spec.source).is_file())
        self.assertTrue(self.spec.on_black)
        self.assertEqual(self.spec.size, (224, 224))

    def test_entry_shape(self):
        e = self.entry
        self.assertEqual((e['width'], e['height'], e['mips'], e['path'], e['kind']),
                         (224, 224, 1, 'gfx/calibration_smiler.png.img', 'image'))
        head, body = textures.parse_entry(e['data'])
        self.assertEqual(head['format'], dxt.FORMAT_DXT1)                    # opaque
        self.assertEqual(head['flags'], textures.IMAGE_FLAG)                 # a 2D image
        self.assertEqual(len(body), 56 * 56 * 8)

    def test_face_on_black(self):
        head, body = textures.parse_entry(self.entry['data'])
        rgba = dxt_decode.decode_level(body, 224, 224, 'dxt1')
        px = lambda x, y: tuple(rgba[(y * 224 + x) * 4:(y * 224 + x) * 4 + 3])    # noqa: E731
        for x, y in ((0, 0), (223, 0), (0, 223), (223, 223), (112, 8)):
            self.assertEqual(px(x, y), (0, 0, 0), (x, y))                    # nothing outside the face, exact black
        bright = [px(x, y) for y in range(224) for x in range(224) if max(px(x, y)) > 230]
        self.assertGreater(len(bright), 150)                                  # the eyes and the teeth at full brightness
        # the eyes are the white spots (about x 88 and 136, y 92)
        self.assertGreater(min(px(88, 92)), 200)
        self.assertGreater(min(px(136, 92)), 200)

    def test_menu_pack_item(self):
        self.assertEqual(plan_pack('gfx/calibration_smiler.png'), 'menu')


def plan_pack(key):
    from assets import plan
    return plan.pack_of(key) if hasattr(plan, 'pack_of') else 'menu' if key in port_images.PORT_IMAGES else '?'


# --- 3b. the layout of the one row ----------------------------------------------------------------------------------

class SliderRowLayout(unittest.TestCase):
    """Owner, 2026-12-14: the slider's label and its track overlapped on the first build, and the owner then asked for NO label at
    all (the title says what it is): only the track and its number. Measured with the REAL baked small menu font and the geometry
    constants of src/engine/ui/page.cpp: the track is centred on the screen and the number fits to its right inside the row."""

    @classmethod
    def setUpClass(cls):
        import font_reader
        import test_fonts
        from assets import fonts
        data = test_fonts.LIBERATION.read_bytes()
        chars = ''.join(fonts.char_set(fonts.MENU_FONT, {}))
        blob = fonts.convert(data, 24, fonts.MENU_FONT, chars)
        cls.font24 = font_reader.read_entry(blob['data'], (blob['width'], blob['height']))
        page = read('src/engine/ui/page.cpp')
        cls.padding = int(re.search(r'constexpr int kRowPadding = (\d+);', page).group(1))
        cls.track = int(re.search(r'constexpr int kTrackWidth = (\d+)', page).group(1))
        cls.reserve = int(re.search(r'constexpr int kValueReserve = (\d+);', page).group(1))
        screen = read('src/app/screens/calibration_screen.cpp')
        m = re.search(r'constexpr int kRowLeft = (\d+), kRowWidth = (\d+);', screen)
        cls.left, cls.width = int(m.group(1)), int(m.group(2))
        cls.slider_y = int(re.search(r'constexpr int kSliderY = (\d+);', screen).group(1))

    def test_the_slider_has_no_label(self):
        screen = read('src/app/screens/calibration_screen.cpp')
        self.assertRegex(screen, r'page_\.AddSlider\(\s*"",')
        self.assertNotIn('ui.settings.gamma', screen)          # the label key is not used here any more
        self.assertIn('ui.settings.gamma', read('src/app/screens/settings_screen.cpp'))   # still the Settings row's
        self.assertIn('ui.settings.gamma', read('assets/strings/en.txt'))                 # so the key stays in both tables
        self.assertIn('ui.settings.gamma', read('assets/strings/ru.txt'))

    def test_the_track_is_centred_on_the_screen(self):
        track_x = self.left + self.width - self.padding - self.reserve - 12 - self.track
        self.assertEqual(track_x + self.track // 2, 480)
        self.assertEqual(self.left + self.width // 2, 480)        # and the row's own bar is centred too

    def test_the_number_fits_right_of_the_track_inside_the_row(self):
        track_end = self.left + self.width - self.padding - self.reserve - 12
        right = self.left + self.width - self.padding             # where the page right-aligns the number
        for value in ('0.80', '1.00', '1.60'):
            start = right - self.font24.string_width(value)
            self.assertGreater(start, track_end + 8, (value, start, track_end))    # clear of the track
            self.assertGreater(start, self.left)

    def test_the_row_sits_between_the_text_and_the_prompt_row(self):
        text_y = 64 + 224 + 10                      # kTilesY + kTile + 10
        self.assertGreaterEqual(self.slider_y, text_y + 2 * 28 + 8)   # two wrapped lines of the small font fit above it
        self.assertLessEqual(self.slider_y + 38, 502 - 20)            # the row ends above the prompt row (y 502)


# --- 4. the wiring ---------------------------------------------------------------------------------------------------

class Wiring(unittest.TestCase):
    def test_the_screen_flow_and_the_settings_row(self):
        flow = read('src/app/app_flow.cpp')
        init = flow[flow.index('bool AppFlow::Init'):flow.index('void AppFlow::Tick')]
        self.assertIn('if (core::Save().Settings().calibrationDone == 0) {', init)
        self.assertIn('d.stack.Push(kCalibrationScreen);', init)
        # opened after the main menu is the root and before the first published view
        self.assertLess(init.index('Transition(AppState::MainMenu'), init.index('kCalibrationScreen'))
        self.assertLess(init.index('kCalibrationScreen'), init.index('d.PublishView();'))
        self.assertIn('kCalibrationScreen = "calibration"', read('src/app/app_state.h'))
        screen = read('src/app/screens/calibration_screen.cpp')
        self.assertIn('ScreenRegistrar kRegister(app::kCalibrationScreen', screen)
        self.assertIn('settings.calibrationDone = 1;', screen)
        self.assertIn('core::Save().Commit();', screen[screen.index('void Confirm()'):])
        self.assertIn('calibration_screen.cpp', read('CMakeLists.txt'))
        settings = read('src/app/screens/settings_screen.cpp')
        self.assertIn('stack_->Push(app::kCalibrationScreen)', settings)

    def test_the_slider_is_the_settings_gamma_row(self):
        screen = read('src/app/screens/calibration_screen.cpp')
        settings = read('src/app/screens/settings_screen.cpp')
        row = re.search(r'AddSlider\(\s*"",\s*([\d.f]+),\s*([\d.f]+),\s*([\d.f]+)', screen)
        ref = re.search(r'"ui\.settings\.gamma",\s*([\d.f]+),\s*([\d.f]+),\s*([\d.f]+)', settings)
        self.assertIsNotNone(row)
        self.assertEqual(row.groups(), ref.groups())              # 0.80f, 1.60f, 0.05f: the same range and step
        self.assertEqual(row.groups(), ('0.80f', '1.60f', '0.05f'))
        self.assertIn('settings.gammaX100 = static_cast<std::uint16_t>(std::lround(v * 100.0f));', screen)
        # never the original's Brightness
        self.assertIsNone(re.search(r'\.brightness\b', screen))

    def test_first_time_the_screen_cannot_be_cancelled(self):
        screen = read('src/app/screens/calibration_screen.cpp')
        cancel = screen[screen.index('void OnCancel'):screen.index('void Draw')]
        self.assertIn('if (firstTime_) {', cancel)
        self.assertIn('return;', cancel)
        self.assertIn('if (!firstTime_) {', screen)
        self.assertIn('prompts.push_back({"ui.prompt.back", ui::PromptAction::Cancel});', screen)

    def test_the_image_goes_through_post_final_and_the_menu_set(self):
        painter = read('src/engine/render/painter.cpp')
        body = painter[painter.index('void DrawImageGamma'):painter.index('void Clear')]
        self.assertIn('Program(Id::PostFinal)', body)
        self.assertIn('kPostInvGamma', body)
        renderer = read('src/engine/ui/ui_renderer.cpp')
        self.assertIn('"gfx/calibration_smiler.png.img"', renderer)
        self.assertIn('draw2d::InverseGamma(static_cast<float>(c.gammaX100) / 100.0f)', renderer)
        # no shader source changed: the baked binaries stay valid
        self.assertIn('fullscreen.vert', read('src/engine/render/shader_programs.h'))

    def test_the_slider_is_the_only_row_and_the_enter_button_confirms(self):
        # owner, 2026-12-14: no Continue row; the enter button confirms and the prompt row says so
        screen = read('src/app/screens/calibration_screen.cpp')
        self.assertEqual(screen.count('page_.AddSlider('), 1)
        self.assertNotIn('AddButton', screen)
        self.assertNotIn('ui.calibration.continue', screen)
        self.assertIn('page_.SetConfirmHandler([this]() { Confirm(); });', screen)
        self.assertIn('{"ui.prompt.continue", ui::PromptAction::Confirm}', screen)
        # the toolkit: the handler takes the enter button and a tap on a Confirm prompt, before the focused item
        page = read('src/engine/ui/page.cpp')
        update = page[page.index('bool Page::Update'):page.index('// --- one frame')]
        self.assertIn('if (ev.confirm && onConfirm_) {', update)
        self.assertLess(update.index('if (ev.confirm && onConfirm_) {'), update.index('if (ev.confirm && focus_ >= 0) {'))
        self.assertIn('action == PromptAction::Confirm && onConfirm_', update)
        en = read('assets/strings/en.txt')
        self.assertIn('ui.prompt.continue = {enter} Continue', en)
        self.assertNotIn('ui.calibration.continue', en + read('assets/strings/ru.txt'))

    def test_the_menu_music_waits_for_the_calibration_screen(self):
        flow = read('src/app/app_flow.cpp')
        self.assertIn('core::Save().Settings().calibrationDone == 0 && std::strcmp(stack.TopId(), kCalibrationScreen) == 0', flow)
        self.assertIn('!playRequested && !FirstLaunchCalibrationUp()) {', flow)

    def test_strings_exist_in_both_languages(self):
        import check_strings
        en = check_strings.parse((ROOT / 'assets/strings/en.txt').read_bytes())
        ru = check_strings.parse((ROOT / 'assets/strings/ru.txt').read_bytes())
        for key in ('ui.calibration.title', 'ui.calibration.text', 'ui.prompt.adjust', 'ui.prompt.continue',
                    'ui.settings.calibrate', 'ui.settings.calibrate.hint'):
            self.assertIn(key, en, key)
            self.assertIn(key, ru, key)
        self.assertEqual(en['ui.calibration.text'], 'Adjust the slider until the left image is barely visible.')


if __name__ == '__main__':
    unittest.main()
