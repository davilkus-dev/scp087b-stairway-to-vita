"""C10 (D-178): the music of the ending-2 credits.

* src/game/credits_music.h (the envelope by tick) is built for the host.
* Its two clock constants are checked against the REAL credits pass (events/ending_loop.h Ending2CreditsPass) run on the
  REAL sequence clock (game/sequence_clock.h), with a host that only counts Flips and Delays.
* The engine half (level, delayed start, the same voice into the menu) is the REAL audio.cpp over a fake mixer.
* The loudness numbers are measured again from the files when ffmpeg is there.

Nothing here ran on a Vita, and nothing here proves how it sounds.
"""
import math
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import audio_engine_host as host

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = host.CXX
SONG = ROOT / 'assets/music/menu_endless_staircase.ogg'
SPEECH_EN = ROOT / 'reference/original/scp087b-ee-v4.1/SFX/Radio/radioEnding.ogg'
SPEECH_RU = ROOT / 'reference/original/scp087b-ee-v4.1-ru-overlay/SFX/Radio/radioEnding.ogg'
HAVE_FFMPEG = shutil.which('ffmpeg') is not None and shutil.which('ffprobe') is not None


def header_constant(name):
    m = re.search(rf'\b{name} = (-?[0-9.]+)f?', (SRC / 'game/credits_music.h').read_text())
    assert m, name
    return float(m.group(1))


def compile_and_run(source_text):
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / 'h.cpp'
        source.write_text(source_text)
        exe = Path(tmp) / 'h'
        build = subprocess.run([CXX, '-std=c++17', '-O1', f'-I{SRC}', str(source), '-o', str(exe)], capture_output=True, text=True)
        if build.returncode != 0:
            raise AssertionError(build.stderr)
        return subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout


CLOCK = r'''
#include "game/events/ending_loop.h"
#include "game/sequence_clock.h"
#include <cstdio>
namespace {
struct Host {
    int flips = 0, delayMs = 0;
    unsigned sounds = 0;
    void PlaySound(audio::SoundId) { ++sounds; }
    int GraphicsWidth() { return 960; }
    int GraphicsHeight() { return 544; }
    int LogoWidth() { return 1; }
    int LogoHeight() { return 1; }
    void Cls() {}
    void DrawLogo(int, int) {}
    void Flip() { ++flips; }
    void UpdateBlur(float) {}
    float EntityHandle(scene::EntityId) { return 1.0f; }
    void UpdateWorld() {}
    void RenderWorld() {}
    void Color(int, int, int) {}
    void Text(int, int, const char *, bool) {}
    void Delay(int ms) { delayMs += ms; }
};
game::GameState state;
}
int main() {
    Host h;
    game::Sounds sounds;
    sounds.BellEndingSFX = 1;
    sounds.LightsOnSFX = 2;
    sounds.EndingSFX = 3;
    sounds.RadioEndingSFX = 4;
    const game::set_pieces::EventAssets assets{};
    const game::set_pieces::Ctx<Host> c{state, h, sounds, assets, 80};
    const int floor = 200;
    state.FloorTimer(floor) = 5500;
    game::SequenceClock clock;
    clock.Start();
    int tick = 0;
    for (bool done = false; !done; ++tick) {
        done = clock.Tick([&]() {
            const int ft = state.FloorTimer(floor);
            h.flips = h.delayMs = 0;
            game::PassCost cost;
            cost.over = game::set_pieces::Ending2CreditsPass(c, floor);
            cost.delayMs = h.delayMs;
            cost.flips = h.flips;
            if (ft == 5720 || ft == 8400 || ft == 9260) {
                std::printf("%d %d\n", ft, tick);
            }
            return cost;
        });
    }
    std::printf("end %d\n", tick);
}
'''

ENVELOPE = r'''
#include "game/credits_music.h"
#include <cstdio>
#include <initializer_list>
namespace cm = game::credits_music;
int main() {
    for (const bool ru : {false, true}) {
        std::printf("%d %d %d %d %d %.6f %.4f\n", cm::kStartTick, cm::kStartTick + cm::kFadeInTicks, cm::RiseTick(ru),
                    cm::kCardTick, cm::kRadioTick, cm::DuckGain(ru), cm::DuckDb(ru));
        for (int t = 0; t <= 4600; ++t) {
            const cm::Cue c = cm::CueAt(t, ru);
            std::printf("%d %d %.6f %d\n", t, c.play ? 1 : 0, c.level, static_cast<int>(cm::MarkAt(t, ru)));
        }
    }
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class TestClock(unittest.TestCase):
    def test_the_radio_and_the_card_are_where_the_header_says(self):
        out = compile_and_run(CLOCK).split()
        ticks = {out[i]: int(out[i + 1]) for i in range(0, len(out), 2)}
        self.assertEqual(ticks['5720'], int(header_constant('kRadioTick')))
        self.assertEqual(ticks['8400'], int(header_constant('kCardTick')))
        # so FloorTimer is not a tick count: 5500 -> 9260 takes 75.6 s, not 62.7
        self.assertAlmostEqual(ticks['end'] / 60.0, 75.65, delta=0.05)


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class TestEnvelope(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        lines = compile_and_run(ENVELOPE).split('\n')
        cls.runs = []
        for base in (0, 4602):
            head = lines[base].split()
            rows = [line.split() for line in lines[base + 1:base + 4602]]
            cls.runs.append({'start': int(head[0]), 'ducked': int(head[1]), 'rise': int(head[2]), 'card': int(head[3]),
                             'radio': int(head[4]), 'gain': float(head[5]), 'db': float(head[6]),
                             'play': [int(r[1]) for r in rows], 'level': [float(r[2]) for r in rows],
                             'mark': [int(r[3]) for r in rows]})

    def test_the_timeline(self):
        en, ru = self.runs
        self.assertEqual((en['start'], en['radio'], en['ducked'], en['rise'], en['card']), (441, 336, 681, 2644, 2913))
        self.assertEqual(ru['rise'], 2544)
        # the first sung words (41.2 s into the track) land on the card
        self.assertAlmostEqual((en['card'] - en['start']) / 60.0, 41.2, delta=0.02)

    def test_silent_then_fade_then_duck_then_rise_then_full(self):
        for r in self.runs:
            level = r['level']
            self.assertFalse(any(r['play'][:r['start']]))
            self.assertTrue(all(r['play'][r['start']:]))
            self.assertEqual(level[r['start']], 0.0)
            for t in range(r['start'], r['ducked']):
                self.assertLess(level[t], level[t + 1])
            for t in range(r['ducked'], r['rise']):
                self.assertAlmostEqual(level[t], r['gain'], places=5)
            self.assertAlmostEqual(level[r['rise']], r['gain'], places=5)      # no step where the rise begins
            for t in range(r['rise'], r['card']):
                self.assertLess(level[t], level[t + 1])
            self.assertEqual(set(level[r['card']:]), {1.0})
            # smooth: no step larger than the engine's slew (full scale in 1 s), so the engine does not reshape it
            self.assertLess(max(level[t + 1] - level[t] for t in range(len(level) - 1)), 1.0 / 60.0)

    def test_the_level_under_the_speech(self):
        en, ru = self.runs
        self.assertAlmostEqual(en['db'], -19.3, places=2)
        self.assertAlmostEqual(ru['db'], -24.8, places=2)
        self.assertAlmostEqual(20 * math.log10(en['gain']), en['db'], places=3)

    def test_one_log_mark_each(self):
        for r in self.runs:
            marks = [(t, m) for t, m in enumerate(r['mark']) if m]
            self.assertEqual(marks, [(r['start'], 1), (r['ducked'], 2), (r['rise'], 3), (r['card'], 4)])


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class TestEngine(unittest.TestCase):
    PRELUDE = r'''
#include <cmath>
static const fake::VoiceState &Music() { // the newest music voice
    const fake::VoiceState *m = nullptr;
    for (const auto &v : fake::voices) {
        if (v.second.source < 0) {
            m = &v.second;
        }
    }
    CHECK(m != nullptr);
    return *m;
}
static void Menu(audio::Engine &engine) {
    static platform::Log log("m");
    CHECK(engine.LoadMenuMusic("p", 1, "m", log));
}
'''

    def test_a_pass_from_silence_starts_at_the_level_given_and_the_settings_apply_live(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            Menu(engine);
            engine.SetGroupVolume(audio::SoundGroup::Music, 0.5f);
            engine.SetMusicLevel(0.0f);              // the credits before the start
            fake::step(5);
            CHECK(fake::plays == 0);
            engine.SetMusic(audio::MusicMode::Credits);
            for (int i = 0; i < 500; ++i) {          // 2 s: the engine's own fade is over, the level is 0
                fake::step();
                CHECK(Music().volume == 0.0f);
            }
            engine.SetMusicLevel(0.1f);
            fake::step(100);
            CHECK(std::fabs(Music().volume - 0.05f) < 1e-5f);        // level x Music volume
            engine.SetGroupVolume(audio::SoundGroup::Music, 1.0f);   // the player turns it up during the credits
            fake::step(2);
            CHECK(std::fabs(Music().volume - 0.1f) < 1e-5f);
        ''', self.PRELUDE)

    def test_credits_to_menu_keeps_the_voice_and_a_left_duck_rises_smoothly(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            Menu(engine);
            engine.SetMusicLevel(0.1f);
            engine.SetMusic(audio::MusicMode::Credits);
            fake::step(500);
            const audio::Engine::MusicPosition before = engine.MusicNow();
            CHECK(before.voice != 0 && before.seconds > 1.9);
            engine.SetMusicLevel(1.0f);              // left early: the menu wants full volume
            engine.SetMusic(audio::MusicMode::Menu);
            fake::step();
            float last = Music().volume;
            CHECK(last < 0.11f);                     // no jump
            for (int i = 0; i < 300; ++i) {
                fake::step();
                CHECK(Music().volume >= last && Music().volume - last < 0.005f);
                last = Music().volume;
            }
            CHECK(std::fabs(last - 1.0f) < 1e-4f);
            const audio::Engine::MusicPosition after = engine.MusicNow();
            CHECK(after.voice == before.voice && after.seconds > before.seconds + 1.0);
            CHECK(fake::plays == 1);                 // never restarted
        ''', self.PRELUDE)

    def test_left_before_the_music_started_the_menu_starts_it_at_full(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            Menu(engine);
            engine.SetMusicLevel(0.0f);
            fake::step(5);
            CHECK(engine.MusicNow().voice == 0);
            engine.SetMusicLevel(1.0f);
            engine.SetMusic(audio::MusicMode::Menu);
            fake::step(300);
            CHECK(std::fabs(Music().volume - 1.0f) < 1e-4f);
        ''', self.PRELUDE)

    def test_the_loop_still_overlaps(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            Menu(engine);
            engine.SetMusicLevel(1.0f);
            engine.SetMusic(audio::MusicMode::Menu);
            const int ticks = static_cast<int>(232.0 / 0.004);       // 232 s of a 232.6 s track: inside the 1.5 s overlap
            fake::step(ticks);
            CHECK(fake::plays == 2);
            CHECK(engine.MenuMusicLoops() == 1);
        ''', self.PRELUDE)


class TestWiring(unittest.TestCase):
    def test_the_app_drives_it_from_the_run_and_logs_the_return(self):
        app = (SRC / 'app/app_flow.cpp').read_text()
        self.assertIn('d.audioEngine->SetMusicLevel(d.MusicLevel());', app)
        self.assertIn('return state == AppState::Credits ? CreditsCue().level : 1.0f;', app)
        self.assertIn('APP: credits -> main_menu music: voice %u at %.2f s before', app)
        run = (SRC / 'game/run.cpp').read_text()
        self.assertIn('CreditsMusicTick();', run)
        for line in ('credits music: start at tick', 'credits music: under the speech', 'the rise starts at tick',
                     'normal level reached at tick'):
            self.assertIn(line, run)


@unittest.skipUnless(HAVE_FFMPEG, 'needs ffmpeg')
class TestMeasurements(unittest.TestCase):
    @staticmethod
    def loudness(path, seconds=None):
        cmd = ['ffmpeg', '-hide_banner', '-nostats'] + (['-t', str(seconds)] if seconds else []) + \
              ['-i', str(path), '-af', 'ebur128', '-f', 'null', '-']
        out = subprocess.run(cmd, capture_output=True, text=True, check=True).stderr
        return float(re.findall(r'I:\s+(-?[0-9.]+) LUFS', out)[-1])

    def test_loudness_and_length_match_the_header(self):
        if not SPEECH_EN.is_file():
            self.skipTest('reference/original not present')
        self.assertAlmostEqual(self.loudness(SPEECH_EN), header_constant('kSpeechLufsEn'), delta=0.3)
        self.assertAlmostEqual(self.loudness(SPEECH_RU), header_constant('kSpeechLufsRu'), delta=0.3)
        under = (int(header_constant('kRadioTick')) + header_constant('kSpeechSecondsEn') * 60 - 441) / 60.0
        self.assertAlmostEqual(self.loudness(SONG, round(under, 1)), header_constant('kSongLufs'), delta=0.3)
        length = float(subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0',
                                       str(SPEECH_EN)], capture_output=True, text=True, check=True).stdout)
        self.assertAlmostEqual(length, header_constant('kSpeechSecondsEn'), delta=0.02)


if __name__ == '__main__':
    unittest.main()
