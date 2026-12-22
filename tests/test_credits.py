"""D-192, D-193: every place that credits the port's sources names every source docs/LICENCE_REPORT.md identified, with its licence.

The places: the Credits screen's strings (both languages), the e-manual's sources (both), THIRD_PARTY_NOTICES.md and each language
part of README.md. The Russian team is checked against the original's INFO_RU.txt. Text only: nothing here shows how a page looks.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TITLES = ('Gathering Darkness', 'Ice Demon', 'Giant Wyrm', 'Satiate', 'Your Call')
SOURCES = ('Kevin MacLeod', 'incompetech.com', *TITLES, 'Regalis', 'Joonas Rikkonen', 'SCP-087-B (2012)', 'JackFastGame',
           'Containment Breach', 'github.com/Regalis11/scpcb', 'Zaeyde', 'scp-wiki.wikidot.com/scp-087', 'Glenn Leroi')
TEAM = ('Дмитрий Сазанов', 'Татьяна Низова', 'Олег Сиряк', 'Анатолий Кононов', 'Иван Бадиков', 'Вячеслав Калимулин')


def flat(text):
    """Without Markdown's emphasis, and every run of white space as one space."""
    return re.sub(r'\s+', ' ', text.replace('*', ''))


def places():
    out = {}
    for lang in ('en', 'ru'):
        lines = (ROOT / f'assets/strings/{lang}.txt').read_text(encoding='utf-8').splitlines()
        out[f'screen {lang}'] = flat(' '.join(l.partition(' = ')[2] for l in lines if l.startswith('ui.credits.')))
        out[f'manual {lang}'] = flat((ROOT / f'tools/manual/{lang}.txt').read_text(encoding='utf-8'))
    out['notices'] = flat((ROOT / 'THIRD_PARTY_NOTICES.md').read_text(encoding='utf-8'))
    english, _, russian = (ROOT / 'README.md').read_text(encoding='utf-8').partition('\n## Русский\n')
    out['README en'], out['README ru'] = flat(english), flat(russian)
    return out


class TestCredits(unittest.TestCase):
    def test_every_place_names_every_source(self):
        for name, text in places().items():
            for source in SOURCES + TEAM:
                self.assertIn(source, text, f'{name}: {source}')
            self.assertRegex(text, r'CC BY-SA 3\.0', name)
            self.assertRegex(text, r'(?:By Attribution|Attribution|CC BY) 4\.0', name)
            self.assertIsNone(re.search(r'(?:Attribution|CC BY) 3\.0', text), f'{name}: the old version of MacLeod\'s licence')

    def test_every_place_names_the_sign_font(self):
        # D-193: the port's own font, with its owner and licence; the font it replaced is nobody's credit in the game any more
        line = r'(?:Sign font|Шрифт табличек): Stairwell Type.{0,60}(?:\(c\)|©|Copyright) 2026 Davilkus Games, SIL Open Font License 1\.1'
        for name, text in places().items():
            self.assertRegex(text, line, name)
            if name != 'notices':
                self.assertNotIn('Pretext', text, name)
        self.assertIn('SIL OPEN FONT LICENSE Version 1.1', (ROOT / 'tools/font_sources/stairwell_type/OFL.txt').read_text(encoding='utf-8'))

    def test_the_team_is_spelled_as_the_original_spells_it(self):
        info = ROOT / 'reference/original/scp087b-ee-v4.1-ru-overlay/INFO_RU.txt'
        text = info.read_text(encoding='utf-8-sig')
        for person in TEAM:
            self.assertIn(person, text)

    def test_the_screen_shows_every_credits_string(self):
        screen = (ROOT / 'src/app/screens/credits_screen.cpp').read_text(encoding='utf-8')
        for line in (ROOT / 'assets/strings/en.txt').read_text(encoding='utf-8').splitlines():
            key = line.partition(' = ')[0]
            if key.startswith('ui.credits.') and key != 'ui.credits.title':
                self.assertIn(f'"{key}"', screen)

    def test_no_plus_in_the_game_or_the_manual(self):
        for name, text in places().items():
            if name.startswith(('screen', 'manual')):
                self.assertNotIn('Edition+', text, name)


if __name__ == '__main__':
    unittest.main()
