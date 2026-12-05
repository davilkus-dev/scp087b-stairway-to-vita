"""Tests of the screen registry's rules that the compiler cannot check (M6 step 6.1, D-150, docs/ARCHITECTURE.md "How to
add a screen"): every screen registers under a unique id, the root of the menu exists, every file is built, every
string-table key a screen names exists in both languages, and the layering of the new directories holds."""
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import check_strings  # noqa: E402

SCREEN_DIR = ROOT / 'src' / 'app' / 'screens'
REGISTRAR = re.compile(r'ScreenRegistrar\s+\w+\s*\(\s*([^,]+?)\s*,')
KEY = re.compile(r'"(ui\.[a-z0-9_.]+)"')
MAIN_MENU_ID = re.compile(r'constexpr const char \*kMainMenuScreen = "([^"]+)"')


def registered_ids():
    """{id: [file]} for every registration in src/app/screens (a literal id, or kMainMenuScreen)."""
    root_id = MAIN_MENU_ID.search((ROOT / 'src/app/screen_registry.h').read_text(encoding='utf-8')).group(1)
    found = {}
    for path in sorted(SCREEN_DIR.glob('*.cpp')):
        for raw in REGISTRAR.findall(path.read_text(encoding='utf-8')):
            ident = root_id if raw == 'app::kMainMenuScreen' or raw == 'kMainMenuScreen' else raw.strip('"')
            found.setdefault(ident, []).append(path.name)
    return found


class TestRegistry(unittest.TestCase):
    def test_ids_are_unique(self):
        for ident, files in registered_ids().items():
            self.assertEqual(len(files), 1, f'screen id {ident!r} is registered by {files}')

    def test_the_root_of_the_menu_and_the_screens_it_opens_exist(self):
        ids = registered_ids()
        self.assertIn('main_menu', ids)
        for ident in ('settings', 'credits', 'manual'):     # the placeholder main menu opens these by id
            self.assertIn(ident, ids)
        menu = (SCREEN_DIR / 'main_menu_screen.cpp').read_text(encoding='utf-8')
        for opened in re.findall(r'Push\("([a-z0-9_]+)"\)', menu):
            self.assertIn(opened, ids, f'the main menu opens {opened!r}, which nobody registers')

    def test_every_screen_file_is_listed_in_cmake(self):
        cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
        listed = set(re.findall(r'^\s+(src/[\w/]+\.cpp)\s*$', cmake, re.M))
        for path in sorted((ROOT / 'src').rglob('*.cpp')):
            rel = path.relative_to(ROOT).as_posix()
            if rel.startswith(('src/app/', 'src/engine/ui/')):
                self.assertIn(rel, listed, f'{rel} is not in GAME_SOURCES')

    def test_the_keys_the_screens_name_exist_in_both_languages(self):
        en = check_strings.parse((ROOT / 'assets/strings/en.txt').read_bytes())
        ru = check_strings.parse((ROOT / 'assets/strings/ru.txt').read_bytes())
        files = list(SCREEN_DIR.glob('*.[ch]*')) + [ROOT / 'src/engine/ui/page.cpp']
        for path in files:
            for key in set(KEY.findall(path.read_text(encoding='utf-8'))):
                self.assertIn(key, en, f'{path.name}: {key} is not in en.txt')
                self.assertIn(key, ru, f'{path.name}: {key} is not in ru.txt')

    def test_ui_text_is_drawn_with_the_menu_font_only_for_ui_keys(self):
        # keys that start with "ui." are the menu font's (check_strings.py); a screen must not use the HUD keys for its pages
        for path in SCREEN_DIR.glob('*.[ch]*'):
            text = path.read_text(encoding='utf-8')
            for key in re.findall(r'"((?:prompt|loading|pause)\.[a-z0-9_.]+)"', text):
                self.fail(f'{path.name} uses the HUD key {key}')


class TestMainMenuScreens(unittest.TestCase):
    """M6 step 6.4 (D-151): the main menu's rules and the texts of the credits screen."""

    def test_the_main_menu_has_the_five_items_and_no_quit(self):
        menu = (SCREEN_DIR / 'main_menu_screen.cpp').read_text(encoding='utf-8')
        order = re.findall(r'page_\.Add(?:Button|Toggle|Choice)\("(ui\.menu\.[a-z.]+)"', menu)
        self.assertEqual(order, ['ui.menu.play', 'ui.menu.multiplayer', 'ui.menu.settings', 'ui.menu.credits',
                                 'ui.menu.manual'])                                    # D-119: no Quit
        self.assertIn('Push("section_select")', menu)                                  # Play opens the selector
        self.assertIn('multiplayer.enabled = false', menu)                             # D-104: shown, disabled

    def test_the_selector_has_the_three_sections_and_the_lock_rule(self):
        text = (SCREEN_DIR / 'section_select_screen.cpp').read_text(encoding='utf-8')
        for key in ('ui.section.upper', 'ui.section.lower', 'ui.section.second', 'ui.section.locked'):
            self.assertIn(f'"{key}"', text)
        for field in ('unlockAllSections', 'reachedLowerSector', 'reachedSecondArea', 'lastSection'):
            self.assertIn(field, text)
        self.assertIn('RequestPlay(section)', text)

    def test_every_credits_key_in_the_screen_exists_and_fits_the_column(self):
        # every paragraph must wrap into at most WrappedText::kMaxLines (6) lines; 14 px per character is a safe upper
        # bound for the small menu font (Liberation Mono at cell 24 advances about 12.7 px) and the column is 800 px
        en = check_strings.parse((ROOT / 'assets/strings/en.txt').read_bytes())
        ru = check_strings.parse((ROOT / 'assets/strings/ru.txt').read_bytes())
        keys = re.findall(r'\{Kind::(?:Heading|Paragraph), "(ui\.credits\.[a-z0-9_.]+)"\}',
                          (SCREEN_DIR / 'credits_screen.cpp').read_text(encoding='utf-8'))
        self.assertGreaterEqual(len(keys), 20)
        import textwrap
        for key in keys:
            for table in (en, ru):
                self.assertIn(key, table)
                lines = textwrap.wrap(table[key], width=800 // 14, break_long_words=False)
                self.assertLessEqual(len(lines), 6, key)


class TestLayering(unittest.TestCase):
    """Hard rule 8: <psp2/...> only in src/main.cpp and src/platform/, vitaGL only in the engine renderer."""

    def test_no_vita_or_gl_header_in_the_toolkit_or_the_app(self):
        for base in ('src/engine/ui', 'src/app'):
            for path in sorted((ROOT / base).rglob('*.[ch]*')):
                text = path.read_text(encoding='utf-8')
                self.assertNotIn('<psp2', text, path.name)
                self.assertNotIn('vitaGL.h', text, path.name)
                self.assertNotIn('<soloud', text.lower(), path.name)

    def test_the_toolkit_core_is_plain_cpp(self):
        # everything of engine/ui except the renderer builds on a host without a Vita or GL header (the throwaway harness of
        # the step does): it includes no engine/render, no platform and no game header
        for path in sorted((ROOT / 'src/engine/ui').glob('*.[ch]*')):
            if path.name.startswith('ui_renderer'):
                continue
            for include in re.findall(r'#include "([^"]+)"', path.read_text(encoding='utf-8')):
                self.assertTrue(include.startswith(('engine/ui/', 'core/', 'engine/assets/font_entry.h')),
                                f'{path.name} includes {include}')

    def test_touch_is_read_only_by_the_menu_code(self):
        # D-113: no touch in gameplay: the only reader of platform/touch.h outside platform/ is the app flow
        users = [p.relative_to(ROOT).as_posix() for p in (ROOT / 'src').rglob('*.[ch]*')
                 if 'platform/touch.h' in p.read_text(encoding='utf-8') and not p.parts[-2] == 'platform']
        self.assertEqual(sorted(users), ['src/app/app_flow.cpp', 'src/main.cpp'])


if __name__ == '__main__':
    unittest.main()
