#!/usr/bin/env python3
"""Checks the two string tables of the game (``assets/strings/en.txt`` and ``ru.txt``) against each other.

Plan section 16: "a check fails the build if a key is missing in either language". M6 step 6.1 (D-149). The build runs
this before the game is compiled (CMakeLists.txt, target ``check_strings``); ``tools/ci/check.sh`` reaches it through
the tool tests and the build. Standard library only (plus ``tools/assets/fonts.py`` for the baked character sets,
which needs no Pillow for that).

What is checked, for every key:
  * both files parse with the rules of ``src/core/string_table.cpp`` (``tests/draw2d_port.py`` is its Python twin, and
    ``tests/test_strings_check.py`` makes sure this parser agrees with it): ``key = text`` lines, keys in [a-z0-9_.],
    UTF-8, no duplicate key, only the known placeholders;
  * the key exists in BOTH languages (the missing keys are listed per file);
  * the same placeholders appear in both languages (a Russian text without its {enter} is a bug), as a multiset;
  * no value is empty;
  * every character of the expanded text is in the atlas of the font that draws it: keys that start with ``ui.`` are
    drawn with the menu font (``gfx/menu.ttf``), all the others with the HUD font (``gfx/courier.ttf``). A character
    that is not baked would draw as a blank (D-131 item 6), so the build stops instead.

Usage: ``python3 tools/check_strings.py [--dir assets/strings] [--stamp FILE]``. Exit status 0 if all is well, 1 with one
line per problem otherwise. With ``--stamp`` an empty file is written on success (the build's up-to-date marker).
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

LANGUAGES = ('en', 'ru')
KEY_CHARS = set('abcdefghijklmnopqrstuvwxyz0123456789_.')
# The placeholders of src/core/string_table.cpp and the private use code points of the baked symbols
# (tools/assets/fonts.py ICON_*). {enter} stands for Cross or Circle, {back} for the other one; for the character check
# they count as the Cross (both are baked).
PLACEHOLDER_SYMBOLS = {'{enter}': '', '{back}': '', '{cross}': '', '{circle}': '',
                       '{start}': '', '{triangle}': '', '{square}': '', '{select}': '',
                       '{l}': '', '{r}': '', '{dpad}': '', '{stick}': ''}
MENU_PREFIX = 'ui.'


class StringsError(Exception):
    """A file that does not parse; ``line`` is 1-based."""

    def __init__(self, message, line):
        super().__init__(message)
        self.line = line


def parse(data):
    """{key: raw value} of one file; raises StringsError with the line number."""
    if data.startswith(b'\xef\xbb\xbf'):
        data = data[3:]
    entries, seen_at = {}, {}
    lines = data.split(b'\n')
    for number, raw in enumerate(lines, 1):
        if number == len(lines) and raw == b'':
            break
        text = raw.strip(b' \t\r')
        if not text or text.startswith(b'#'):
            continue
        if b'=' not in text:
            raise StringsError("line has no '='", number)
        key, _, value = text.partition(b'=')
        key = key.strip(b' \t\r').decode('ascii', 'replace')
        if not key or any(c not in KEY_CHARS for c in key):
            raise StringsError(f'bad key {key!r}: only [a-z0-9_.] and not empty', number)
        try:
            value = value.strip(b' \t\r').decode('utf-8')
        except UnicodeDecodeError:
            raise StringsError('not valid UTF-8', number) from None
        for found in re.finditer(r'\{[^}]*\}?', value):
            if found.group(0) not in PLACEHOLDER_SYMBOLS:
                raise StringsError(f'unknown placeholder {found.group(0)!r} (known: {" ".join(PLACEHOLDER_SYMBOLS)})',
                                   number)
        if key in entries:
            raise StringsError(f'duplicate key {key!r} (first at line {seen_at[key]})', number)
        entries[key] = value
        seen_at[key] = number
    return entries


def placeholders(value):
    return sorted(re.findall(r'\{[^}]*\}', value))


def expand(value):
    for name, symbol in PLACEHOLDER_SYMBOLS.items():
        value = value.replace(name, symbol)
    return value


def baked_sets():
    """{'menu': set of characters, 'hud': set of characters} from the font converter's rules."""
    from assets import fonts
    return {'menu': set(fonts.char_set(fonts.MENU_FONT, {})), 'hud': set(fonts.char_set('gfx/courier.ttf', {}))}


def check(tables, baked):
    """``tables``: {language: {key: raw value}}. Returns the list of problems (empty: all is well)."""
    problems = []
    keys = set().union(*(set(t) for t in tables.values()))
    for lang, table in tables.items():
        for key in sorted(keys - set(table)):
            problems.append(f'{lang}.txt: missing key {key!r} (it is in {", ".join(l + ".txt" for l in tables if key in tables[l])})')
    for key in sorted(keys):
        have = {lang: tables[lang][key] for lang in tables if key in tables[lang]}
        if len(have) == len(tables):
            marks = {lang: placeholders(v) for lang, v in have.items()}
            if len({tuple(m) for m in marks.values()}) > 1:
                problems.append(f'{key!r}: the placeholders differ between the languages: ' +
                                '; '.join(f'{lang}.txt has {m or "none"}' for lang, m in marks.items()))
        font = 'menu' if key.startswith(MENU_PREFIX) else 'hud'
        for lang, value in have.items():
            if not value:
                problems.append(f'{lang}.txt: {key!r} is empty')
                continue
            bad = sorted({c for c in expand(value) if ord(c) not in {ord(x) for x in baked[font]}})
            if bad:
                problems.append(f'{lang}.txt: {key!r} has characters that the {font} font does not bake: '
                                + ' '.join(f'{c!r} U+{ord(c):04X}' for c in bad))
    return problems


def load(directory):
    tables = {}
    for lang in LANGUAGES:
        path = Path(directory) / f'{lang}.txt'
        try:
            tables[lang] = parse(path.read_bytes())
        except OSError as exc:
            raise SystemExit(f'check_strings: cannot read {path}: {exc}')
        except StringsError as exc:
            raise SystemExit(f'check_strings: {path}:{exc.line}: {exc}')
    return tables


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--dir', default=str(ROOT / 'assets' / 'strings'))
    ap.add_argument('--stamp', help='write this empty file on success')
    args = ap.parse_args(argv)
    tables = load(args.dir)
    problems = check(tables, baked_sets())
    if problems:
        for p in problems:
            print(f'check_strings: {p}', file=sys.stderr)
        print(f'check_strings: FAILED, {len(problems)} problem(s)', file=sys.stderr)
        return 1
    print(f'check_strings: ok: {len(tables["en"])} keys in {" and ".join(l + ".txt" for l in LANGUAGES)}')
    if args.stamp:
        Path(args.stamp).write_text('', encoding='ascii')
    return 0


if __name__ == '__main__':
    sys.exit(main())
