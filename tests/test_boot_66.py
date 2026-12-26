"""M6 step 6.6 (D-154): the boot image, the credits card's emblem, the strings of the boot and the layering of the new code.

Host-side checks of what can be checked without the console: the files the boot needs exist and have the right shape, the emblem
converter's output is a valid opaque 128 x 128 DXT1 entry that is black at its rim, and the new sources keep the layering of AGENTS.md
rule 8 (Vita headers only in src/platform and main.cpp, vitaGL only in src/engine/render, SoLoud only in src/engine/audio).
"""
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))

from assets import dxt, plan, port_images, textures  # noqa: E402
import dxt_decode  # noqa: E402

SRC = ROOT / 'src'


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestBootImage(unittest.TestCase):
    def test_pic0_is_the_scaled_logo_on_black(self):
        from PIL import Image
        im = Image.open(ROOT / 'sce_sys/pic0.png')
        self.assertEqual((im.size, im.mode), ((960, 544), 'P'))          # the format of every other picture of sce_sys
        self.assertLess((ROOT / 'sce_sys/pic0.png').stat().st_size, 1024 * 1024)
        rgb = im.convert('RGB')
        for x in (0, 480, 959):                                          # two black lines above and below the 960 x 540 picture
            for y in (0, 1, 542, 543):
                self.assertEqual(rgb.getpixel((x, y)), (0, 0, 0))
        logo = Image.open(plan.GAME_DIR / 'GFX/scplogo.png').convert('RGB').resize((960, 540), Image.Resampling.BOX)
        # the palette (256 colours) is the only difference from the area-averaged logo: the mean error stays small
        a, b = rgb.crop((0, 2, 960, 542)), logo
        from PIL import ImageChops, ImageStat
        self.assertLess(sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3, 3.0)

    def test_the_checker_agrees(self):
        import make_boot_image
        self.assertTrue(make_boot_image.check())


class TestEmblem(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.entry = port_images.convert(port_images.ROOT / 'tools/art_sources/scp_foundation_emblem.svg', 'gfx/scp_emblem.png')

    def test_entry_shape(self):
        e = self.entry
        self.assertEqual((e['width'], e['height'], e['mips'], e['path'], e['kind']), (128, 128, 1, 'gfx/scp_emblem.png.img', 'image'))
        head, body = textures.parse_entry(e['data'])
        self.assertEqual(head['format'], dxt.FORMAT_DXT1)                # opaque
        self.assertEqual(head['flags'], textures.IMAGE_FLAG)             # a 2D image, like scplogo.png.img
        self.assertEqual(len(body), 32 * 32 * 8)

    def test_white_shapes_on_black(self):
        head, body = textures.parse_entry(self.entry['data'])
        rgba = dxt_decode.decode_level(body, 128, 128, 'dxt1') if hasattr(dxt_decode, 'decode_level') else None
        if rgba is None:
            self.skipTest('dxt_decode has no decode_level')
        px = lambda x, y: tuple(rgba[(y * 128 + x) * 4:(y * 128 + x) * 4 + 3])
        for x, y in ((0, 0), (127, 0), (0, 127), (127, 127)):
            self.assertLess(max(px(x, y)), 12, (x, y))                      # black corners
        whites = [px(x, y) for y in range(128) for x in range(128) if min(px(x, y)) > 230]
        self.assertGreater(len(whites), 600)                               # the emblem is WHITE ...
        colours = [px(x, y) for y in range(0, 128, 3) for x in range(0, 128, 3)]
        self.assertTrue(all(abs(r - g) < 14 and abs(g - b) < 14 for r, g, b in colours))   # ... and nothing but grey / white


class TestPlan(unittest.TestCase):
    def test_the_emblem_is_a_menu_pack_item(self):
        self.assertEqual(list(port_images.PORT_IMAGES), ['gfx/scp_emblem.png', 'gfx/menu_background.png', 'gfx/calibration_smiler.png',
                                                          'gfx/save_icon.png'])
        spec = port_images.PORT_IMAGES['gfx/scp_emblem.png']
        self.assertEqual(spec.source, 'tools/art_sources/scp_foundation_emblem.svg')
        self.assertTrue((port_images.ROOT / spec.source).is_file())
        self.assertEqual(spec.size, (128, 128))


class TestVideoContract(unittest.TestCase):
    def test_encode_script_states_the_contract(self):
        text = (ROOT / 'tools/video/encode_intro.sh').read_text()
        for needle in ('profile:v main', 'level:v 3.1', '960:544', '-ar 48000', '-ac 2', '-colorspace bt709', '+faststart'):
            self.assertIn(needle, text)
        self.assertTrue((ROOT / 'assets/video/davilkus_intro.mp4').is_file())
        main = (SRC / 'app/boot_sequence.cpp').read_text()
        self.assertIn('kVideoAudioRate = 48000, kVideoAudioChannels = 2', main)      # the code and the encode agree


class TestStrings(unittest.TestCase):
    def test_card_lines_in_both_languages(self):
        for lang in ('en', 'ru'):
            text = (ROOT / f'assets/strings/{lang}.txt').read_text(encoding='utf-8')
            for n in (1, 2, 3):
                self.assertRegex(text, rf'(?m)^ui\.boot\.credit\.{n} = \S')
        en = (ROOT / 'assets/strings/en.txt').read_text(encoding='utf-8')
        self.assertIn('ui.boot.credit.1 = SCP-087-B by Regalis', en)
        self.assertIn('ui.boot.credit.2 = Extended Edition by JackFastGame', en)
        self.assertIn('ui.boot.credit.3 = SCP Foundation, CC BY-SA 3.0', en)


class TestLayering(unittest.TestCase):
    NEW = ['app/boot_checks.cpp', 'app/boot_checks.h', 'app/boot_sequence.cpp', 'app/boot_sequence.h', 'app/language.h',
           'app/game_set.cpp', 'app/game_set.h', 'engine/render/boot_screens.cpp', 'engine/render/video_surface.cpp',
           'platform/video_player.cpp', 'platform/data_folder.cpp']

    def test_vita_headers_only_in_platform(self):
        for name in self.NEW:
            text = (SRC / name).read_text()
            if name.startswith('platform/'):
                continue
            self.assertNotIn('<psp2', text, name)

    def test_vitagl_only_in_the_renderer(self):
        for name in self.NEW:
            text = (SRC / name).read_text()
            if name.startswith('engine/render/'):
                continue
            self.assertNotIn('vitaGL.h', text, name)
            self.assertNotRegex(text, r'\bgl[A-Z]\w+\(', name)

    def test_no_software_decoder_or_second_audio_output(self):
        for path in SRC.rglob('*.cpp'):
            text = path.read_text()
            for banned in ('libav', 'ffmpeg', 'openh264', 'sceAudioOutOpenPort', 'sceAudioOutOutput'):
                self.assertNotIn(banned, text, path)

    def test_every_new_source_is_listed_in_cmake(self):
        cmake = (ROOT / 'CMakeLists.txt').read_text()
        for name in self.NEW:
            if name.endswith('.cpp'):
                self.assertIn(f'src/{name}', cmake, name)

    def test_no_shader_compiled_for_the_video(self):
        text = (SRC / 'engine/render/video_surface.cpp').read_text()
        self.assertNotIn('glCompileShader', text)
        self.assertIn('SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1', text)       # the texture unit converts: ui_2d samples it as RGB


class TestFirstVitaTestFixes(unittest.TestCase):
    def test_avplayer_handle_is_not_tested_for_sign(self):
        text = (SRC / 'platform/video_player.cpp').read_text()
        self.assertIn('HandleIsValid', text)
        self.assertNotRegex(text, r'handle_\s*[<>]=?\s*0')                # the handle is a pointer-valued int
        header = (SRC / 'platform/video_player.h').read_text()
        self.assertNotRegex(header, r'handle_\s*[<>]=?\s*0')

    def test_start_is_ignored_during_the_intro(self):
        text = (SRC / 'game/run.cpp').read_text()
        self.assertIn('DEVIATION(D-154', text)
        self.assertLess(text.index('startHit = false;\n        IntroTick(in);'), text.index('startHit = startHit || in.pauseHit;'))

    def test_menu_subtitle_is_gone(self):
        self.assertNotIn('ui.menu.subtitle', (SRC / 'app/screens/main_menu_screen.cpp').read_text())
        for lang in ('en', 'ru'):
            self.assertNotIn('ui.menu.subtitle', (ROOT / f'assets/strings/{lang}.txt').read_text(encoding='utf-8'))

    def test_sounds_load_beside_the_graphics(self):
        # M7 step 7.4 (D-156): one loader thread reads graphics and sounds; the sounds' set-up runs on it, not on core 0 or 2
        text = (SRC / 'app/game_set.cpp').read_text()
        self.assertIn('hooks.direct = deps_.audio != nullptr', text)
        self.assertIn('AddSound(', text)
        self.assertNotIn('soundThread_', text)
        self.assertNotIn('LoadSounds(', text)


class TestMenuSetAtBoot(unittest.TestCase):
    """Owner, 2026-12-07 (plan 14, "fast menu, full preload on Play"): the boot loads the menu set only; the game set loads at the first Play."""

    def test_boot_loads_only_menu_pak(self):
        main = (SRC / 'main.cpp').read_text()
        self.assertIn('menuResources.LoadMenu(', main)
        self.assertNotIn('LoadGame(', main)
        self.assertNotIn('LoadSounds(', main)
        self.assertNotIn('test.Init(', main)                      # the host's game part (scene, run, overlays) is built at Play
        self.assertIn('test.InitRenderer(', main)

    def test_game_set_loads_at_play(self):
        game_set = (SRC / 'app/game_set.cpp').read_text()
        for needle in ('LoadGame(', 'InitGame(', 'BeginSoundLoad(', 'EndSoundLoad(', 'SwitchLanguage(', 'ReloadLanguageSound('):
            self.assertIn(needle, game_set)
        flow = (SRC / 'app/app_flow.cpp').read_text()
        self.assertIn('gameSet->Request(Russian())', flow)
        self.assertIn('gameSet->Loaded()', flow)                  # the debug menu opens in the main menu only once the set is loaded

    def test_loading_screen_has_its_own_pictures(self):
        text = (SRC / 'app/app_draw.cpp').read_text()
        self.assertIn('LoadGameTexture', text)
        self.assertNotIn('resources.Find', text)


class TestFollowUp(unittest.TestCase):
    """The second Vita test (2026-12-07): the video ran 3-5 times too fast, the hints should last 12.5 s, the phycont pool stalled the card."""

    def test_hints_last_12_5_seconds(self):
        self.assertIn('constexpr int kHintTicks = 750;', (SRC / 'app/app_flow.cpp').read_text())

    def test_feeder_paces_the_player_and_never_drops(self):
        text = (SRC / 'app/boot_sequence.cpp').read_text()
        self.assertIn('VideoAudioQueued() >= kAudioTargetFrames', text)       # pull only while the ring is nearly empty
        self.assertIn('VideoAudioPush(block.samples + ', text)                # the rest of a block is offered again
        self.assertIn('real time', text)                                      # no audio output: the clip still runs at its own speed
        mixer = (SRC / 'engine/audio/mixer_soloud.cpp').read_text()
        self.assertIn('unsigned push(const std::int16_t *in, unsigned frames)', mixer)

    def test_phycont_pool_is_provided_behind_the_loading_screen(self):
        self.assertNotIn('ProvidePhycontMemory', (SRC / 'app/boot_sequence.cpp').read_text())
        game_set = (SRC / 'app/game_set.cpp').read_text()
        self.assertIn('ProvidePhycontMemory', game_set)
        self.assertLess(game_set.index('PresentLoading(); // the loading screen is up at once'), game_set.index('ProvidePhycontMemory'))

    def test_release_shows_black_first(self):
        text = (SRC / 'app/boot_sequence.cpp').read_text()
        a = text.index('void BootSequence::ReleaseVideo()')
        self.assertLess(text.index('boot_screens::PresentBlack();', a), text.index('boot_screens::VideoShutdown();', a))


class TestVideoPresenter(unittest.TestCase):
    """D-154 item 15: the 3-frames-per-step burst showed every third frame (5-10 fps); one frame per step, held until due."""

    def test_one_frame_per_step_held_until_due(self):
        text = (SRC / 'app/boot_sequence.cpp').read_text()
        self.assertNotIn('i < 3 && player_.PollVideo', text)
        self.assertIn('if (dueMs > clockMs)', text)
        self.assertIn('pendingValid_', text)

    def test_the_presenter_is_measured(self):
        text = (SRC / 'app/boot_sequence.cpp').read_text()
        for needle in ('distinct frames drawn', 'interval between new frames on screen', 'decoder timestamps', 'videoPresents_', 'CurrentTimeMs()'):
            self.assertIn(needle, text)


class TestBootFailureTexts(unittest.TestCase):
    def test_dialog_texts_fit_the_system_dialog(self):
        text = (SRC / 'app/boot_checks.cpp').read_text()
        self.assertIn('char text[511]', text)                             # the message dialog takes at most 511 bytes
        for lang_marker in ('Установите игру заново', 'Please install the game again'):
            self.assertIn(lang_marker, text)


if __name__ == '__main__':
    unittest.main()
