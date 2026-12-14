"""M6 step 6.3 (D-146, D-153): the debug menu's rules that the compiler cannot check.

* The two button combinations (src/debug/debug_combo.h) are one place, four buttons and two buttons, share no button with each
  other, avoid the buttons that the game's controls (D-105) and the menus own on their own, and the watcher
  (ComboWatcher, plain C++ compiled here for the host) fires once on the tick that completes a combination, never for a part of
  it, never for the game's own chords, and the "off" combination only while debug mode is on.
* The Select chords of M5 and the always-on debug text are gone from the sources and the documentation.
* The debug menu's pages are registered, every page that another one opens exists, every entry of the old chord table has an
  entry in the menu (the Tools interface), and the developer texts are ASCII (the menu font bakes them; no string-table key).
* Hidden by default: the per-second statistics line and the INPUT line of the log are written only with debug mode on.
"""
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
SRC = ROOT / 'src'
COMBO = (SRC / 'debug' / 'debug_combo.h').read_text(encoding='utf-8')
SCREENS = sorted((SRC / 'app' / 'screens').glob('debug_*'))

BUTTONS = {'kComboL': 'L', 'kComboR': 'R', 'kButtonCross': 'Cross', 'kButtonCircle': 'Circle', 'kButtonTriangle': 'Triangle',
           'kButtonSquare': 'Square', 'kButtonUp': 'Up', 'kButtonDown': 'Down', 'kButtonLeft': 'Left',
           'kButtonRight': 'Right', 'kButtonSelect': 'Select', 'kButtonStart': 'Start'}


def combo(name):
    """The set of button names of `constexpr std::uint32_t <name> = a | b | ...;`."""
    m = re.search(r'constexpr std::uint32_t ' + name + r' = ([^;]+);', COMBO)
    assert m, name
    return {BUTTONS[t.strip()] for t in m.group(1).split('|')}


class TestTheTwoCombinations(unittest.TestCase):
    def test_four_buttons_and_two_buttons(self):
        self.assertEqual(len(combo('kEnableCombo')), 4)
        self.assertEqual(len(combo('kDisableCombo')), 2)

    def test_they_share_no_button(self):
        self.assertEqual(combo('kEnableCombo') & combo('kDisableCombo'), set())

    def test_they_avoid_the_buttons_the_game_and_the_menus_use_alone(self):
        # D-105: R and Cross interact, Start pauses; the menus confirm and cancel with Cross / Circle. L (sprint) and the D-pad
        # (move) may be part of the four-button hold: it takes Triangle and Square, which nothing else uses, to complete it.
        enable, disable = combo('kEnableCombo'), combo('kDisableCombo')
        for name in ('R', 'Cross', 'Circle', 'Select', 'Start'):
            self.assertNotIn(name, enable, f'{name} is in the enable combination')
        self.assertTrue({'Triangle', 'Square'} <= enable, 'the enable combination needs the two buttons that nothing else uses')
        for name in ('L', 'R', 'Cross', 'Triangle', 'Square', 'Up', 'Down', 'Left', 'Right'):
            self.assertNotIn(name, disable, f'{name} is in the disable combination')

    def test_they_avoid_the_known_overlay_chords(self):
        # PSVShell Select + L (+ Up / Down), Vita JP Overlay L + R and Select + R, PSV VSH Menu L + R + Start / Select, reVita Start + Square
        enable, disable = combo('kEnableCombo'), combo('kDisableCombo')
        for known in ({'Select', 'L'}, {'L', 'R'}, {'Select', 'R'}, {'Start', 'Square'}):
            self.assertFalse(known <= enable, f'the enable combination contains {known}')
            self.assertFalse(known <= disable, f'the disable combination contains {known}')

    def test_the_names_in_the_log_match(self):
        self.assertIn('L + D-pad Down + Triangle + Square', COMBO)
        self.assertIn('Select + Start', COMBO)
        self.assertIn('Select + Square', COMBO)

    def test_the_lod_bias_pair_clashes_with_nothing(self):
        # D-173 item 4 (owner request 2026-12-14): Select + Square, a tool shortcut read only while debug mode is on
        lodpair, enable, disable = combo('kLodBiasCombo'), combo('kEnableCombo'), combo('kDisableCombo')
        self.assertEqual(lodpair, {'Select', 'Square'})
        # not a subset of either of the two, and neither is a subset of it
        self.assertFalse(lodpair <= enable or lodpair <= disable)
        self.assertFalse(enable <= lodpair or disable <= lodpair)
        # the game's and the menus' own buttons (D-105): none of them is in the pair
        for name in ('L', 'R', 'Cross', 'Circle', 'Start', 'Up', 'Down', 'Left', 'Right', 'Triangle'):
            self.assertNotIn(name, lodpair)
        # the overlays that the owner named or that were found
        for known in ({'Select', 'L'}, {'L', 'R'}, {'Select', 'R'}, {'Start', 'Square'}):
            self.assertFalse(known <= lodpair, f'the LOD bias pair contains {known}')
        # nothing outside the debug code reads Select or Square: the game never sees them
        for path in (SRC / 'game').rglob('*'):
            if path.suffix in ('.cpp', '.h'):
                text = path.read_text(encoding='utf-8', errors='ignore')
                self.assertNotIn('kButtonSelect', text, path.name)
                self.assertNotIn('kButtonSquare', text, path.name)


HARNESS = r'''
#include "debug/debug_combo.h"
#include <cstdio>
#include <initializer_list>
using namespace debug;
// held masks as the app builds them: HeldMask(TestInput)
static std::uint32_t M(std::initializer_list<std::uint32_t> l) { std::uint32_t m = 0; for (auto b : l) m |= b; return m; }
int main() {
    const std::uint32_t L = kComboL, R = kComboR;
    // 1. the four buttons in every order: exactly one Enable, on the tick the fourth goes down
    const std::uint32_t four[4] = {L, kButtonDown, kButtonTriangle, kButtonSquare};
    for (int a = 0; a < 4; ++a) for (int b = 0; b < 4; ++b) for (int c = 0; c < 4; ++c) for (int d = 0; d < 4; ++d) {
        if (a == b || a == c || a == d || b == c || b == d || c == d) continue;
        ComboWatcher w;
        const int order[4] = {a, b, c, d};
        std::uint32_t held = 0;
        int enables = 0, atTick = -1;
        for (int t = 0; t < 4; ++t) {
            held |= four[order[t]];
            if (w.Update(held, false) == ComboEvent::Enable) { ++enables; atTick = t; }
        }
        for (int t = 0; t < 30; ++t) if (w.Update(held, false) == ComboEvent::Enable) ++enables;   // holding on does not repeat
        std::printf("ORDER %d%d%d%d enables=%d at=%d\n", a, b, c, d, enables, atTick);
    }
    // 2. every strict subset of the four, and the game's own chords: never an event
    int bad = 0;
    for (std::uint32_t mask = 0; mask < (1u << 12); ++mask) {
        const std::uint32_t held = mask;
        const bool whole = (held & kEnableCombo) == kEnableCombo;
        const bool wholeOff = (held & kDisableCombo) == kDisableCombo;
        ComboWatcher w;
        const ComboEvent e = w.Update(held, true);
        if (e == ComboEvent::Enable && !whole) ++bad;
        if (e == ComboEvent::Disable && !wholeOff) ++bad;
        if (e == ComboEvent::None && (whole || wholeOff)) ++bad;
    }
    std::printf("SUBSETS bad=%d\n", bad);
    // 3. the game's chords: sprint + interact, sprint + back, the D-pad with Cross and so on, held for a long time
    {
        ComboWatcher w; int events = 0;
        const std::uint32_t game[] = {M({L, R}), M({L, R, kButtonCross}), M({L, kButtonDown, kButtonCross}), M({L, R, kButtonDown}),
                                       M({kButtonStart}), M({kButtonSelect}), M({L, kButtonDown, kButtonTriangle}), M({L, kButtonDown, kButtonSquare}),
                                       M({kButtonTriangle, kButtonSquare})};
        for (std::uint32_t h : game) for (int t = 0; t < 10; ++t) if (w.Update(h, true) != ComboEvent::None) ++events;
        std::printf("GAMECHORDS events=%d\n", events);
    }
    // 4. Disable: only while debug mode is on, once per press, Select and Start in either order
    {
        ComboWatcher w; int off = 0, offWhileOff = 0;
        std::uint32_t h = 0;
        h |= kButtonStart; if (w.Update(h, false) == ComboEvent::Disable) ++offWhileOff;
        h |= kButtonSelect; if (w.Update(h, false) == ComboEvent::Disable) ++offWhileOff;   // debug off: no event, even for the edge
        for (int t = 0; t < 5; ++t) if (w.Update(h, true) == ComboEvent::Disable) ++off;    // still held, debug on now: no new edge
        h = 0; w.Update(h, true);
        h |= kButtonSelect; if (w.Update(h, true) == ComboEvent::Disable) ++off;
        h |= kButtonStart;  if (w.Update(h, true) == ComboEvent::Disable) ++off;            // the edge: one event
        for (int t = 0; t < 5; ++t) if (w.Update(h, true) == ComboEvent::Disable) ++off;
        std::printf("DISABLE off=%d whileOff=%d\n", off, offWhileOff);
    }
    // 5. release one button and press it again: a second Enable
    {
        ComboWatcher w; int enables = 0;
        std::uint32_t h = kEnableCombo;
        if (w.Update(h, true) == ComboEvent::Enable) ++enables;
        h &= ~kButtonSquare; w.Update(h, true);
        h |= kButtonSquare; if (w.Update(h, true) == ComboEvent::Enable) ++enables;
        w.Reset(); // a resume: the held buttons are unknown, the same hold fires again
        if (w.Update(h, true) == ComboEvent::Enable) ++enables;
        std::printf("REPEAT enables=%d\n", enables);
    }
    // 5b. LOD bias (D-173 item 4): Select + Square, once per press, only while debug mode is on, in either order, not for a part of it
    {
        int events = 0, whileOff = 0, parts = 0, enableLeak = 0;
        for (int order = 0; order < 2; ++order) {
            ComboWatcher w;
            const std::uint32_t a = order == 0 ? kButtonSelect : kButtonSquare, b = order == 0 ? kButtonSquare : kButtonSelect;
            std::uint32_t h = a;
            if (w.Update(h, true) != ComboEvent::None) ++parts;
            h |= b;
            if (w.Update(h, true) == ComboEvent::LodBias) ++events;
            for (int t = 0; t < 20; ++t) if (w.Update(h, true) != ComboEvent::None) ++events;      // holding on: no repeat
            h &= ~b; w.Update(h, true);
            h |= b; if (w.Update(h, true) == ComboEvent::LodBias) ++events;                    // released and pressed again: one more
        }
        { ComboWatcher w; std::uint32_t h = kButtonSelect | kButtonSquare; if (w.Update(h, false) == ComboEvent::LodBias) ++whileOff; }
        // Select + Start is still the "off" event, the enable hold still the enable event, even with Select / Square down as well
        { ComboWatcher w; if (w.Update(kButtonSelect | kButtonStart, true) != ComboEvent::Disable) ++enableLeak; }
        { ComboWatcher w; if (w.Update(kEnableCombo | kButtonSelect, true) != ComboEvent::Enable) ++enableLeak; }
        std::printf("LODBIAS events=%d parts=%d whileOff=%d leaks=%d\n", events, parts, whileOff, enableLeak);
    }
    // 6. HeldMask adds the shoulders
    { TestInput in; in.lHeld = true; in.held = kButtonDown; in.rHeld = false;
      std::printf("MASK %d\n", HeldMask(in) == (kComboL | kButtonDown) ? 1 : 0); }
    return 0;
}
'''


class TestTheWatcher(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.tmp = tempfile.mkdtemp(prefix='combo_')
        src = Path(cls.tmp) / 'h.cpp'
        src.write_text(HARNESS)
        exe = Path(cls.tmp) / 'h'
        r = subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', f'-I{SRC}', str(src), '-o', str(exe)],
                           capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError(r.stderr)
        cls.out = subprocess.run([str(exe)], capture_output=True, text=True).stdout.splitlines()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_the_four_buttons_in_any_order_fire_once_on_the_fourth(self):
        orders = [l for l in self.out if l.startswith('ORDER')]
        self.assertEqual(len(orders), 24)
        for line in orders:
            self.assertIn('enables=1 at=3', line, line)

    def test_no_part_of_a_combination_fires(self):
        self.assertIn('SUBSETS bad=0', self.out)

    def test_the_games_own_chords_never_fire(self):
        self.assertIn('GAMECHORDS events=0', self.out)

    def test_disable_only_while_debug_is_on_and_once_per_press(self):
        self.assertIn('DISABLE off=1 whileOff=0', self.out)

    def test_enable_again_after_a_release_and_after_a_resume(self):
        self.assertIn('REPEAT enables=3', self.out)

    def test_the_shoulders_join_the_mask(self):
        self.assertIn('MASK 1', self.out)

    def test_the_lod_bias_pair_fires_once_per_press_and_only_with_debug_mode_on(self):
        # two orders x (the press, then the press again after a release) = 4 events; a part never fires; debug off: never
        self.assertIn('LODBIAS events=4 parts=0 whileOff=0 leaks=0', self.out)


class TestTheChordsAreGone(unittest.TestCase):
    def test_no_chord_code_in_the_host_or_the_run(self):
        host = (SRC / 'debug' / 'render_test.cpp').read_text(encoding='utf-8')
        self.assertNotIn('ApplyChordMask', host)
        self.assertNotIn('chordPadMask', host)
        self.assertNotIn('lTouched', host)
        # the only Select in the host is the name of the pad bit in the comments of this step, never a test of it
        self.assertNotIn('kButtonSelect', host)
        self.assertNotIn('(pressed & kButtonStart)', host)
        game_input = (SRC / 'game' / 'game_input.h').read_text(encoding='utf-8')
        self.assertNotIn('ApplyChordMask', game_input)

    def test_no_chord_text_in_the_run_overlay_or_the_test_views(self):
        for rel in ('game/run_overlay.cpp', 'debug/overlay_test.cpp', 'debug/sound_test.cpp', 'debug/anim_view.cpp',
                    'debug/render_test.cpp', 'debug/render_test.h'):
            text = (SRC / rel).read_text(encoding='utf-8')
            for stale in ('Select+', 'Select +', 'L+R+Triangle', 'L + R + Triangle', 'R+Select', 'L+Select', 'L + Select',
                          'L+Triangle', 'L + Triangle', 'R+Triangle', 'R + Triangle'):
                if rel == 'debug/render_test.h' and stale in ('Select +',):
                    continue    # the header names the combination "Select + Start" (the "off" hold) once
                self.assertNotIn(stale, text, f'{rel} still mentions the chord "{stale}"')

    def test_the_dev_guide_and_the_header_name_the_menu_not_the_chords(self):
        readme = (ROOT / 'docs' / 'DEVELOPMENT.md').read_text(encoding='utf-8')
        self.assertIn('debug menu', readme.lower())
        for stale in ('R + Select opens the sign view', 'L + Triangle the animation view'):
            self.assertNotIn(stale, readme)

    def test_the_run_has_no_debug_text_unless_the_overlay_is_on(self):
        hud = (SRC / 'game' / 'run_hud.h').read_text(encoding='utf-8')
        self.assertRegex(hud, r'bool debugShown = false;')
        run = (SRC / 'game' / 'run.cpp').read_text(encoding='utf-8')
        self.assertNotIn('bool debugHud = true', run)


class TestTheMenu(unittest.TestCase):
    def registered(self):
        ids = {}
        for path in SCREENS:
            if path.suffix == '.cpp':
                for ident in re.findall(r'ScreenRegistrar\s+\w+\s*\(\s*"([a-z_]+)"', path.read_text(encoding='utf-8')):
                    ids.setdefault(ident, []).append(path.name)
        return ids

    def test_the_pages_exist_once(self):
        ids = self.registered()
        for page in ('debug_menu', 'debug_overlays', 'debug_player', 'debug_run', 'debug_enemies', 'debug_events', 'debug_views'):
            self.assertEqual(len(ids.get(page, [])), 1, page)

    def test_every_page_that_another_opens_exists(self):
        ids = self.registered()
        for path in SCREENS:
            if path.suffix != '.cpp':
                continue
            for opened in re.findall(r'Push\("([a-z_]+)"\)', path.read_text(encoding='utf-8')):
                self.assertIn(opened, ids, f'{path.name} opens {opened!r}, which nobody registers')

    def test_the_root_opened_by_the_app_is_registered(self):
        flow = (SRC / 'app' / 'app_flow.cpp').read_text(encoding='utf-8')
        self.assertIn('debugStack.Push("debug_menu")', flow)
        self.assertIn('debug_menu', self.registered())

    def test_every_tool_of_the_old_chord_table_is_in_the_menu(self):
        # what each chord of M5 and the test scene did, as the Tools call that now does it, and a screen that calls it
        needs = {
            'floor jumps (Select + D-pad)': 'JumpToFloor',
            'restart, seed, section (Select + Cross / Circle / Square)': 'Restart',
            'HUD lines (Select + Triangle)': 'hudLines',
            'enemy preset and spawn (Select + L / R)': 'SpawnEnemy',
            'kill the player (Select + Start)': 'KillPlayer',
            'small event choose and force (Select + R + D-pad)': 'ForceEvent',
            'set piece next / force (Select + L + Cross / Circle)': 'ForceSetPiece',
            'endings (Select + L + Square / Triangle)': 'JumpToEnding',
            'next milestone (Select + R + Cross)': 'AdvanceEvent',
            'done screen and intro (Select + R + Circle)': 'PlayIntro',
            'language of the pictures (Select + R + Square)': 'SetPicturesRussian',
            'skip the loop or the intro (Select + R + Triangle)': 'SkipSequence',
            'render test scene (L + R + Triangle)': 'EnterTestMode',
            'sign view, WALK, animation view, 2D page, sound page': 'SetView',
            'D-108 profile = the Mode setting (Start of the old test scene)': 'powerMode',
            'noclip (D-146 item 3)': 'SetNoclip',
            'overlays: stats, counters, input, perf': 'overlays',
        }
        screens = '\n'.join(p.read_text(encoding='utf-8') for p in SCREENS if p.suffix == '.cpp')
        for what, call in needs.items():
            self.assertIn(call, screens, f'no screen of the debug menu offers: {what}')

    def test_the_refusal_texts_name_the_real_menu_entries(self):
        # Post-port fix A6 (D-160 item 2): the texts of the forced events' refusals named the old "Select + Square" chord.
        run_page = (SRC / 'app' / 'screens' / 'debug_run_screen.cpp').read_text(encoding='utf-8')
        self.assertIn('page_.SetTitle("RUN")', run_page)
        self.assertIn('"Start section"', run_page)
        self.assertIn('"Restart the run now"', run_page)
        files = [SRC / 'game' / 'debug_events.cpp', SRC / 'game' / 'events' / 'event_debug.cpp']
        for path in files:
            text = re.sub(r'"\s*\n\s*"', '', path.read_text(encoding='utf-8'))  # join the split string literals
            self.assertNotIn('Select + Square', text, path.name)
            self.assertIn('debug menu, RUN page: Start section, then Restart the run now', text, path.name)

    def test_the_developer_texts_are_ascii_and_use_no_string_key(self):
        for path in SCREENS:
            text = path.read_text(encoding='utf-8')
            self.assertTrue(text.isascii(), f'{path.name} has a character that is not ASCII')
            self.assertNotRegex(text, r'"ui\.[a-z0-9_.]+"', f'{path.name} names a string-table key; the developer menu is English literals')


class TestHiddenByDefault(unittest.TestCase):
    def test_the_per_second_lines_are_written_only_in_debug_mode(self):
        host = (SRC / 'debug' / 'render_test.cpp').read_text(encoding='utf-8')
        self.assertRegex(host, r'if \(d\.shownHud\.dbg\.enabled\) \{[^}]*d\.LogSecond\(now\);')
        self.assertRegex(host, r'if \(!dbg\.enabled\) \{\s*inputLogCountdown = 0;[^\n]*\n\s*return;')

    def test_debug_state_is_not_saved(self):
        for rel in ('debug/debug_state.h', 'debug/debug_combo.h', 'debug/debug_overlay.cpp', 'app/screens/debug_menu_screen.cpp'):
            text = (SRC / rel).read_text(encoding='utf-8')
            self.assertNotIn('core::Save()', text, rel)
            self.assertNotIn('save_data.h', text, rel)

    def test_layering(self):
        for path in list((SRC / 'debug').glob('debug_*')) + SCREENS:
            if path.suffix in ('.h', '.cpp'):
                text = path.read_text(encoding='utf-8')
                self.assertNotIn('<psp2', text, path.name)
                self.assertNotIn('vitaGL.h', text, path.name)


if __name__ == '__main__':
    unittest.main()
