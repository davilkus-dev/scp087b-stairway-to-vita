"""M7 (D-159): the main menu's background picture, its flashlight flicker and the streamed menu music.

The picture: a port image of the menu set (tools/assets/port_images.py), converted from the render in tools/art_sources/menu/ to an
opaque 960x544 DXT1 2D image; the committed picture is what tools/render_wall_relief.py makes of the flat render and the game's
wall values (D-188), about as bright as the flat one. The flicker: src/app/menu_flicker.cpp built for the host and sampled for 10 minutes at 60 and at 30
frames per second: never below the minimum, steady most of the time, events every few seconds, the same picture at both rates.
"""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
sys.path.insert(0, str(ROOT / 'tools'))

import render_wall_relief  # noqa: E402
from assets import dxt, plan, port_images, port_streams, textures  # noqa: E402
from PIL import Image, ImageChops, ImageStat  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "app/menu_flicker.h"
#include <cstdio>
#include <cstdlib>
int main(int, char **argv) {
    const unsigned long long step = std::strtoull(argv[1], nullptr, 10); // microseconds between frames
    app::MenuFlicker f;
    const unsigned long long t0 = 5000000ull;
    for (unsigned long long t = t0; t < t0 + 600000000ull; t += step) {
        std::printf("%llu %.4f\n", t - t0, static_cast<double>(f.Sample(t)));
    }
    // a pause of 10 s restarts the schedule: the first sample after it is steady
    std::printf("gap %.4f\n", static_cast<double>(f.Sample(t0 + 610000000ull)));
    return 0;
}
'''


class TestPicture(unittest.TestCase):
    def test_menu_set_entry(self):
        spec = port_images.PORT_IMAGES['gfx/menu_background.png']
        self.assertEqual(spec.size, (960, 544))
        self.assertEqual(plan.pack_type('gfx/menu_background.png'), 'texture')
        e = port_images.convert(port_images.ROOT / spec.source, 'gfx/menu_background.png')
        self.assertEqual((e['width'], e['height'], e['mips'], e['path'], e['kind']), (960, 544, 1, 'gfx/menu_background.png.img', 'image'))
        self.assertEqual((e['source_width'], e['source_height']), (1920, 1088))
        head, body = textures.parse_entry(e['data'])
        self.assertEqual(head['format'], dxt.FORMAT_DXT1)
        self.assertEqual(head['flags'], textures.IMAGE_FLAG)
        self.assertEqual(len(body), 960 * 544 // 2)          # 261,120 bytes of DXT1

    def test_drawn_in_the_main_menu_only(self):
        flow = (SRC / 'app/app_flow.cpp').read_text()
        i = flow.index('draw.DrawMenuBackground(')
        self.assertIn('shown->state == AppState::MainMenu', flow[i - 600:i])
        self.assertLess(i, flow.index('uiRenderer.Draw(shown->ui)'))   # under the menu text
        self.assertIn('InitMenuBackground(resources', flow)           # the menu set, loaded at boot


def stored(path):
    """The picture as the Vita draws it: converted to the pack's DXT1 and decoded again."""
    body = textures.parse_entry(port_images.convert(path, 'gfx/menu_background.png')['data'])[1]
    return Image.frombytes('RGBA', (960, 544), bytes(body), 'bcn', 1).convert('L')


class TestRelief(unittest.TestCase):
    MENU_TEXT = (280, 60, 680, 430)   # main_menu_screen.cpp: title at y 70, rows of 400 pixels from x 280, y 180

    def test_the_picture_is_the_scripts(self):
        # Fails after a change of brickwall.jpg's values or of the light: run tools/render_wall_relief.py again.
        picture = render_wall_relief.PICTURES['menu']
        committed = Image.open(picture.out).convert('RGB')
        made = render_wall_relief.render('menu')
        difference = ImageChops.difference(committed, made)
        self.assertLessEqual(max(high for _, high in difference.getextrema()), 1)
        flat = Image.open(picture.flat).convert('RGB')
        self.assertIsNotNone(ImageChops.difference(committed, flat).getbbox())                 # the relief is in it
        ceiling = (800, 0, 1120, 200)
        self.assertIsNone(ImageChops.difference(committed.crop(ceiling), flat.crop(ceiling)).getbbox())   # walls only

    def test_as_bright_as_the_flat_render(self):
        picture = render_wall_relief.PICTURES['menu']
        flat, new = stored(picture.flat), stored(picture.out)
        for box in (None, self.MENU_TEXT):
            before, after = (ImageStat.Stat(im.crop(box) if box else im).mean[0] for im in (flat, new))
            self.assertAlmostEqual(after / before, 1.0, delta=0.02, msg=box)


class TestMusic(unittest.TestCase):
    KEY = 'music/menu_endless_staircase.ogg.stream'

    def test_one_stream_entry(self):
        self.assertEqual(list(port_streams.PORT_STREAMS), [self.KEY])
        self.assertEqual(plan.pack_type(self.KEY), 'raw')   # never a pcm/ogg sound entry: never read into RAM
        items, _ = plan.build_plan()
        self.assertIn(('menu', self.KEY), {(i.pack, i.path) for i in items})

    def test_the_cut_track(self):
        data, rate, channels, frames = port_streams.build(self.KEY)
        self.assertEqual((rate, channels), (44100, 2))
        self.assertEqual(frames, 10257660)                     # 232.6 s: the maintainer's 270.6 s file from 38.0 s (README)
        self.assertEqual(port_streams.last_granule(data), frames)
        self.assertEqual(data, (port_streams.ROOT / port_streams.PORT_STREAMS[self.KEY].source).read_bytes())   # packed unchanged

    def test_wiring(self):
        main = (SRC / 'main.cpp').read_text()
        self.assertIn('LoadMenuMusic("app0:assets/menu.pak", 0, "music/menu_endless_staircase.ogg.stream", bootLog)', main)
        flow = (SRC / 'app/app_flow.cpp').read_text()
        self.assertIn('SetMusic(d.MusicWanted())', flow)
        self.assertIn('return state == AppState::Credits && CreditsCue().play ? audio::MusicMode::Credits : audio::MusicMode::Off;',
                      flow)                                                # D-178: the credits' music has a delay
        self.assertIn('DEVIATION(D-159)', flow)
        mixer = (SRC / 'engine/audio/mixer_soloud.cpp').read_text()
        self.assertIn('->loadFile(&sound->proto->file)', mixer)      # streamed from the pack, not loadMem
        self.assertIn('class PackStreamFile final : public SoLoud::File', mixer)
        engine = (SRC / 'engine/audio/audio.cpp').read_text()
        self.assertIn('/*loop*/ false', engine)                       # each pass once: the engine loops with a crossfade
        header = (SRC / 'engine/audio/audio.h').read_text()
        self.assertIn('kLoopOverlapUs = 1500000', header)
        self.assertIn('kLoopFadeInUs = 750000', header)
        loader = (SRC / 'engine/assets/pack_loader.h').read_text()
        self.assertIn('kSoundTypes = TypeBit(2) | TypeBit(3) | TypeBit(kTypeOggStream)', loader)   # raw (0) is never read into the sound bank


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class TestFlicker(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        root = Path(cls.tmp.name)
        (root / 'h.cpp').write_text(HARNESS)
        subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-I', str(SRC), '-o', str(root / 'h'), str(root / 'h.cpp'),
                        str(SRC / 'app/menu_flicker.cpp')], check=True)
        cls.runs = {}
        for fps, step in ((60, 16667), (30, 33333)):
            out = subprocess.run([str(root / 'h'), str(step)], check=True, capture_output=True, text=True).stdout.split('\n')
            cls.runs[fps] = ([tuple(map(float, l.split())) for l in out if l and not l.startswith('gap')],
                             float([l for l in out if l.startswith('gap')][0].split()[1]))

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_bounds_and_shape(self):
        for fps, (samples, gap) in self.runs.items():
            values = [v for _, v in samples]
            self.assertGreaterEqual(min(values), 0.70, fps)              # never dark
            self.assertLessEqual(max(values), 1.0, fps)
            steady = sum(1 for v in values if v == 1.0) / len(values)
            self.assertGreater(steady, 0.85, fps)                          # mostly steady
            self.assertLess(steady, 0.995, fps)                            # but it does flicker
            events, prev = 0, 1.0
            for _, v in samples:
                if prev == 1.0 and v < 1.0:
                    events += 1
                prev = v
            self.assertGreater(events, 600 / 6, fps)                       # a flicker every few seconds (10 minutes)
            self.assertLess(events, 600 / 0.8, fps)
            self.assertEqual(gap, 1.0, fps)

    def test_same_schedule_at_60_and_30(self):
        dims = {}
        for fps, (samples, _) in self.runs.items():
            dims[fps] = sum(1 for _, v in samples if v < 0.86) / len(samples)
        self.assertAlmostEqual(dims[60], dims[30], delta=0.01)


if __name__ == '__main__':
    unittest.main()
