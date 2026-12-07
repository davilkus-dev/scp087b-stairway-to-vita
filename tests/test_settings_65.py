"""M6 step 6.5 (D-152): the intro skip, the volume groups, the pause menu and the settings, as far as a host can prove them.

Compiled for the host (src/game and src/engine/audio headers are plain C++, D-110): the intro skip's state machine
(src/game/intro_skip.h) against scripted ticks worked out by hand from plan 15.5, the REAL `IntroStep` template
(src/game/intro_loop.h) with a recording host to prove that the player's skip, which sets `pc = 99`, ends the intro exactly
as the original's own last statement does (no host call, no random number: the Host has no `Rand`), and the sound groups
(src/engine/audio/sound_group.h) against every sound path of src/game/sounds.cpp. The rest is text checks that keep the
wiring of the Vita-only code (app flow, pause block, screens) in step with D-152; they cannot run the Vita side.
"""
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')


def read(rel):
    return (ROOT / rel).read_text(encoding='utf-8')


def compile_and_run(source, args=(), extra_sources=()):
    with tempfile.TemporaryDirectory(prefix='settings65_') as tmp:
        cpp = Path(tmp) / 'harness.cpp'
        cpp.write_text(source)
        exe = Path(tmp) / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', f'-I{SRC}', str(cpp),
               *[str(SRC / s) for s in extra_sources], '-o', str(exe)]
        built = subprocess.run(cmd, capture_output=True, text=True)
        if built.returncode != 0:
            raise AssertionError('the harness does not compile:\n' + built.stderr[-3000:])
        done = subprocess.run([str(exe), *args], capture_output=True, text=True)
        if done.returncode != 0:
            raise AssertionError('the harness failed:\n' + done.stdout[-1500:] + done.stderr[-1500:])
        return done.stdout.splitlines()


SKIP_HARNESS = r'''
#include "game/intro_skip.h"
#include <cstdio>
int main(int, char **argv) {
    game::IntroSkip skip;
    skip.Reset();
    for (const char *p = argv[1]; *p != '\0'; ++p) {
        const bool fired = skip.Tick(*p == '1');
        std::printf("%d %d %d %d\n", fired ? 1 : 0, skip.PromptShown() ? 1 : 0, skip.PressesLeft(), skip.HoldTicks());
        if (fired) {
            skip.Reset(); // what Run::SkipIntro does
        }
    }
    return 0;
}
'''


def run_skip(script):
    """`script` is one character per 60 Hz tick: 1 = the enter button is down, 0 = up. Returns (fired, shown, left, hold) per tick."""
    out = compile_and_run(SKIP_HARNESS, [script])
    return [tuple(int(v) for v in line.split()) for line in out]


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class IntroSkipMachine(unittest.TestCase):
    """Plan 15.5 (owner, 2026-12-04): hold 1 s with a filling bar, OR press three times with a countdown."""

    def fired_at(self, script):
        return [i for i, row in enumerate(run_skip(script)) if row[0]]

    def test_holding_for_one_second_skips_on_the_sixtieth_tick_of_the_hold(self):
        rows = run_skip('0' + '1' * 60)
        self.assertEqual([i for i, r in enumerate(rows) if r[0]], [60])
        # the bar fills one tick at a time and the prompt is up from the first tick of the hold
        for n in range(1, 60):
            self.assertEqual(rows[n][1:], (1, 2, n), f'tick {n}')
        self.assertEqual(rows[60][0], 1)

    def test_a_hold_that_is_let_go_early_is_one_press_and_the_count_goes_on(self):
        rows = run_skip('0' + '1' * 59 + '0' + '1' * 59)
        self.assertEqual([i for i, r in enumerate(rows) if r[0]], [])
        self.assertEqual(rows[60][1:], (1, 2, 0))   # released: the prompt stays, the bar is empty
        self.assertEqual(rows[61][1:], (1, 1, 1))   # the second press: one more to go

    def test_three_presses_skip_and_the_prompt_counts_the_presses_that_remain(self):
        rows = run_skip('0' + '10' + '10' + '10')
        self.assertEqual([i for i, r in enumerate(rows) if r[0]], [5])
        self.assertEqual(rows[0][1], 0)             # nothing before the first press
        self.assertEqual(rows[1][1:3], (1, 2))      # after the first press: 2 more
        self.assertEqual(rows[3][1:3], (1, 1))      # after the second: 1 more

    def test_the_count_starts_again_after_two_seconds_with_the_button_up(self):
        # press, 119 ticks up, press: the second press still counts (two presses so far)
        rows = run_skip('0' + '1' + '0' * 119 + '1' + '0' + '1')
        self.assertEqual([i for i, r in enumerate(rows) if r[0]], [len(rows) - 1])
        # press, 120 ticks up: the count was reset, the prompt is gone, the next press is a first one
        rows = run_skip('0' + '1' + '0' * 120 + '1' + '0' + '1')
        self.assertEqual([i for i, r in enumerate(rows) if r[0]], [])
        self.assertEqual(rows[1 + 120][1], 0)       # the prompt went away at the timeout
        self.assertEqual(rows[-1][1:3], (1, 1))     # and the last two presses are only the second of a new count

    def test_a_held_button_does_not_run_the_timeout(self):
        # press and keep holding for 59 ticks, let go, press again: still the same count (no timeout while held)
        rows = run_skip('0' + '1' * 59 + '0' + '1')
        self.assertEqual(rows[-1][2], 1)

    def test_the_button_must_be_let_go_once_before_anything_counts(self):
        # the press that dismissed the done screen is still down when the intro starts: it is no first press
        rows = run_skip('1' * 200)
        self.assertEqual([i for i, r in enumerate(rows) if r[0]], [])
        self.assertTrue(all(r[1] == 0 for r in rows))
        # let go once, then a hold works
        self.assertEqual(self.fired_at('1' * 10 + '0' + '1' * 60), [70])

    def test_nothing_fires_without_a_press(self):
        self.assertEqual(self.fired_at('0' * 500), [])

    def test_the_machine_starts_clean_after_a_skip(self):
        rows = run_skip('0' + '1' * 60 + '0' + '1')
        self.assertEqual(rows[-1][1:3], (1, 2))     # after the skip and Reset the next press is a first one again


INTRO_HARNESS = r'''
#include "game/intro_loop.h"
#include <cstdio>

using namespace game;

// A recording Host. There is NO Rand: if IntroStep drew a random number this file would not compile.
struct Host {
    int calls = 0, delays = 0, plays = 0, pollsLeft = 2;
    void Cls() { ++calls; }
    void Flip() { ++calls; }
    void Delay(int) { ++calls; ++delays; }
    void DrawDone(int, int) { ++calls; }
    void DrawIntroImage(int, int, int) { ++calls; }
    int DoneWidth() const { return 640; }
    int DoneHeight() const { return 480; }
    int IntroWidth(int) const { return 960; }
    int IntroHeight(int) const { return 540; }
    int GraphicsWidth() const { return 960; }
    int GraphicsHeight() const { return 544; }
    bool KeyHit57() { return true; }
    audio::ChannelId PlaySound(audio::SoundId) { ++calls; ++plays; return 7; }
    bool ChannelPlaying(audio::ChannelId) { return pollsLeft-- > 0; }
};

int main() {
    static GameState state;
    static Sounds snd;
    // The natural run: how many passes IntroStep needs and what it ends with.
    int total = 0;
    {
        Host h;
        IntroState st;
        st.playIntro = true;
        while (!IntroStep(st, state, h, snd)) {
            ++total;
        }
        std::printf("NATURAL passes=%d done=%d pc=%d plays=%d\n", total, st.done ? 1 : 0, st.pc, h.plays);
    }
    // The skip: after `k` passes, set pc = 99 as Run::SkipIntro does (only once the intro proper runs, pc >= 4) and call again.
    for (int k = 0; k <= total; ++k) {
        Host h;
        IntroState st;
        st.playIntro = true;
        bool over = false;
        for (int i = 0; i < k && !over; ++i) {
            over = IntroStep(st, state, h, snd);
        }
        if (over || st.pc < 4) {
            std::printf("K %d not-skippable pc=%d\n", k, st.pc);
            continue;
        }
        const int before = h.calls;
        st.pc = 99;
        const bool ended = IntroStep(st, state, h, snd);
        std::printf("K %d from-pc-before-skip ended=%d done=%d pc=%d host-calls=%d\n", k, ended ? 1 : 0, st.done ? 1 : 0,
                    st.pc, h.calls - before);
    }
    return 0;
}
'''


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class IntroSkipAgainstTheIntroLoop(unittest.TestCase):
    """The player's skip ends the sequence the way the original's last statement does (game.bb:799 `EndIf`), from every place
    the intro proper can be skipped from, without a single call to the host and without a random number."""

    @classmethod
    def setUpClass(cls):
        cls.lines = compile_and_run(INTRO_HARNESS, extra_sources=['core/blitz_primitives.cpp'])

    def test_every_skippable_place_ends_at_once_with_the_state_of_the_natural_end(self):
        natural = [l for l in self.lines if l.startswith('NATURAL')][0]
        self.assertIn('done=1 pc=99', natural)
        skipped = [l for l in self.lines if 'from-pc-before-skip' in l]
        self.assertGreaterEqual(len(skipped), 8)   # the intro proper is more than eight passes
        for line in skipped:
            self.assertIn('ended=1 done=1 pc=99 host-calls=0', line)

    def test_the_done_screen_is_not_a_place_to_skip_from(self):
        early = [l for l in self.lines if 'not-skippable' in l]
        self.assertTrue(early)                      # the first passes are the done screen (pc < 4)

    def test_the_intro_draws_no_random_number_and_run_skips_the_same_way(self):
        header = read('src/game/intro_loop.h')
        self.assertNotRegex(re.sub(r'//.*', '', header), r'\bRand\b|\bRnd\b')
        run = read('src/game/run.cpp')
        body = re.search(r'void Run::Impl::SkipIntro\(\) \{(.*?)\n\}', run, re.S).group(1)
        self.assertIn('intro.pc = 99;', body)
        self.assertIn('audio.StopChannel(state.SoundChannel);', body)   # the voice stops; a natural end has none playing
        self.assertIn('introClock.Start();', body)                      # the ending pass runs on the next tick
        self.assertNotRegex(body, r'\brng\b|\bRand\b')
        # the debug skip of step 5.4 ends the same state
        self.assertIn('d.intro.pc = 99;', run)

    def test_the_skip_is_offered_whenever_the_intro_proper_runs(self):
        # Owner, 2026-12-07 (D-154 changes D-152): always skippable, also on the very first play: no introSeen condition any more
        run = read('src/game/run.cpp')
        cond = re.search(r'if \((intro\.playIntro [^{]*?)\) \{\n\s+if \(introSkip\.Tick', run)
        self.assertIsNotNone(cond)
        self.assertIn('intro.pc >= 4', cond.group(1))
        self.assertIn('intro.pc < 99', cond.group(1))
        self.assertNotIn('introSeen', cond.group(1))
        self.assertIn('core::Save().MarkIntroSeen();', run)                 # still recorded


@unittest.skipIf(CXX is None, 'no host C++ compiler')
class SoundGroups(unittest.TestCase):
    def classify(self, names):
        src = r'''
#include "engine/audio/sound_group.h"
#include <cstdio>
int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        std::printf("%d\n", audio::GroupOfSoundName(argv[i]) == audio::SoundGroup::Music ? 1 : 0);
    }
    return 0;
}
'''
        return [int(x) for x in compile_and_run(src, names)]

    def test_music_is_the_music_folder_and_nothing_else(self):
        names = ['sfx/music/the_beginning.ogg.2d', 'sfx/music/escape.ogg.2d', 'music/menu.ogg.2d', 'sfx/button.ogg.2d',
                 'sfx/radio/radiomusic.ogg.3d', 'sfx/monsters/dontlook.ogg.3d', 'sfx/events/chase.ogg.2d',
                 'sfx/stepsounds/step1.ogg.2d', 'musicbox/x.ogg.2d']
        self.assertEqual(self.classify(names), [1, 1, 1, 0, 0, 0, 0, 0, 0])

    def test_the_games_own_sound_paths_split_as_the_plan_says(self):
        text = read('src/game/sounds.cpp')
        paths = [p.replace('\\\\', '\\') for p in re.findall(r'Load[23]d\("([^"]+)"', text)]   # the C++ escapes
        self.assertGreater(len(paths), 40)          # the rest (steps, runs, ambients) load in loops with built names

        def normalise(p):   # engine/audio/path.h: lower case, `/`, `_` for a space
            return p.replace('\\', '/').replace(' ', '_').lower() + '.2d'
        names = [normalise(p) for p in paths]
        groups = self.classify(names)
        music = sorted({p for p, g in zip(paths, groups) if g})
        self.assertTrue(all(p.lower().startswith('sfx\\music\\') for p in music))
        self.assertEqual(sum(groups), len([p for p in paths if p.lower().startswith('sfx\\music\\')]))
        self.assertGreaterEqual(len(music), 6)      # the five section tracks, the elevator and the ending tracks

    def test_the_engine_applies_the_group_to_every_channel_and_to_new_ones(self):
        audio = read('src/engine/audio/audio.cpp')
        self.assertIn('channel.group = info->group;', audio)
        self.assertEqual(audio.count('channel.volume * GroupGain(channel.group)'), 2)   # Play and ApplyGains
        self.assertIn('groupChanged', audio)        # a change reaches the voices that play now, with no tick published
        flow = read('src/app/app_flow.cpp')
        self.assertIn('SetGroupVolume(audio::SoundGroup::Music', flow)
        self.assertIn('SetGroupVolume(audio::SoundGroup::Effects', flow)
        self.assertIn('SetMasterVolume(', flow)


class SettingsRows(unittest.TestCase):
    """plan 15.3: every row, with the ranges of the table, inside the ranges the save data sanitizes to (D-149)."""

    def setUp(self):
        self.screen = read('src/app/screens/settings_screen.cpp')

    def slider(self, key):
        m = re.search(r'AddSlider\(\s*"%s",\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f' % re.escape(key), self.screen)
        self.assertIsNotNone(m, key)
        return tuple(float(x) for x in m.groups())

    def test_the_ranges_are_the_plans(self):
        self.assertEqual(self.slider('ui.settings.brightness'), (10.0, 150.0, 5.0))      # game.bb:46
        self.assertEqual(self.slider('ui.settings.gamma'), (0.8, 1.6, 0.05))             # plan 15.3, D-148 item 6
        self.assertEqual(self.slider('ui.settings.sensitivity'), (0.1, 10.0, 0.05))      # game.bb:949
        vol = re.findall(r'label, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f', self.screen)
        self.assertEqual(vol, [('0.0', '100.0', '5.0')])

    def test_every_row_of_the_table_is_there_and_nothing_else_stores_a_copy(self):
        for key in ('brightness', 'gamma', 'mode', 'sensitivity', 'invert', 'volume.master', 'volume.music',
                    'volume.effects', 'skipintro', 'unlock', 'language'):
            self.assertIn(f'"ui.settings.{key}"', self.screen, key)
        self.assertNotIn('static ', re.sub(r'static_cast', '', self.screen))   # no value kept by the screen
        # the ranges are inside what Sanitize keeps (core/save_data.cpp), so a slider can reach its whole length
        save = read('src/core/save_data.cpp')
        self.assertRegex(save, r'brightness < 10 \? 10 : \(s\.brightness > 150 \? 150')
        self.assertRegex(save, r'gammaX100 < 80 \? 80 : \(s\.gammaX100 > 160 \? 160')

    def test_the_language_row_is_disabled_in_the_pause_menu_with_its_hint(self):
        self.assertIn('services_.InGame()', self.screen)
        self.assertRegex(self.screen, r'language\.hint = inGame_ \? "ui\.settings\.language\.locked"')
        self.assertRegex(self.screen, r'if \(inGame_\) \{\s*language\.enabled = false;')

    def test_the_debug_menu_line_is_a_dim_label_below_back_in_both_languages(self):
        # the owner's addition: how to open the debug menu (D-153: L + D-pad Down + Triangle + Square, off with Select + Start)
        self.assertTrue(re.search(r'AddButton\("ui\.back".*?AddLabel\("ui\.settings\.debug"\)', self.screen, re.S))
        for lang in ('en', 'ru'):
            line = [l for l in read(f'assets/strings/{lang}.txt').splitlines() if l.startswith('ui.settings.debug = ')]
            self.assertEqual(len(line), 1, lang)
            for symbol in ('{l}', '{dpad}', '{triangle}', '{square}', '{select}', '{start}'):
                self.assertIn(symbol, line[0], (lang, symbol))

    def test_leaving_commits(self):
        self.assertEqual(self.screen.count('core::Save().Commit();'), 1)    # in Leave(), reached by Back and by cancel
        self.assertIn('void OnCancel(ui::Context &) override { Leave(); }', self.screen)


class PauseWiring(unittest.TestCase):
    def test_the_pause_menu_has_the_four_items_and_the_quit_asks_first(self):
        menu = read('src/app/screens/pause_menu_screen.cpp')
        for key in ('resume', 'settings', 'controls', 'quit'):
            self.assertIn(f'"ui.pause.{key}"', menu)
        self.assertIn('PushConfirm', menu)
        self.assertIn('services_.QuitToMenu()', menu)
        self.assertIn('events.start', menu)                       # Start closes it
        self.assertIn('bool Opaque() const override { return false; }', menu)

    def test_the_run_reads_the_menus_requests_where_the_original_reads_its_keys(self):
        run = read('src/game/run.cpp')
        step = re.search(r'void Run::Impl::PauseStep\(.*?\n\}\n', run, re.S).group(0)
        self.assertNotIn('sensitivityDown', step)                 # the D-pad change is the Settings row now
        self.assertNotIn('sensitivityUp', step)
        self.assertNotIn('quitHeld', step)                        # the enter button is the menu's confirm
        self.assertIn('if (KeyHitStart())', step)                 # Resume = the Esc of game.bb:952
        self.assertIn('if (pauseQuitFromMenu)', step)             # Quit = the Space of game.bb:957
        self.assertIn('QUIT = false', step)

    def test_resume_from_suspend_uses_the_same_rule_as_the_esc_key(self):
        run = read('src/game/run.cpp')
        esc = re.search(r'const bool timerRunning =\s*(.*?);\s*if \(timerRunning && s\.GameStarted\)', run, re.S)
        resume = re.search(r'bool Run::OpenPauseIfAllowed\(\) \{(.*?)\n\}', run, re.S).group(1)
        self.assertIn(re.sub(r'\s+', ' ', esc.group(1)), re.sub(r'\s+', ' ', resume))
        self.assertIn('timerRunning && s.GameStarted', resume)
        self.assertIn('s.KillTimer != 0', resume)                  # as `If KillTimer = 0` of game.bb:964-965
        self.assertNotIn('PauseTimer = 150', resume)               # no "Can't pause" text: no key was pressed
        flow = read('src/app/app_flow.cpp')
        self.assertTrue(re.search(r'void AppFlow::OnResume\(\) \{.*OpenPauseIfAllowed\(\)', flow, re.S))

    def test_the_overlay_keeps_the_original_title_and_drops_the_original_prompts(self):
        overlay = read('src/game/run_overlay.cpp')
        self.assertIn('"PAUSED"', overlay)
        pause = re.search(r'if \(h\.paused\) \{(.*?)\} else if \(h\.deathScreen\)', overlay, re.S).group(1)
        for gone in ('prompt.resume', 'prompt.quit', 'prompt.sensitivity', 'pause.sensitivity'):
            self.assertNotIn(gone, pause)
        self.assertIn('h.pauseTitle', pause)

    def test_the_app_applies_every_setting_each_tick_and_the_mode_asks_again_until_it_holds(self):
        flow = read('src/app/app_flow.cpp')
        self.assertIn('d.ApplySettings(false);', flow)
        apply_fn = re.search(r'void ApplySettings\(bool force\) \{(.*?)\n    \}\n', flow, re.S).group(1)
        for call in ('SetDisplayGamma(', 'SetMasterVolume(', 'SetGroupVolume(', 'SetPlayerSettings(', 'RequestProfile('):
            self.assertIn(call, apply_fn)
        # the profile request is outside every `if (changed)` so that a refused one is made again next tick
        self.assertRegex(apply_fn, r'applied = s;\s*appliedValid = true;\s*host\.RequestProfile\(')


if __name__ == '__main__':
    unittest.main()
