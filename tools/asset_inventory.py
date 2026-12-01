#!/usr/bin/env python3
"""Cross-check asset paths referenced by the original Blitz3D source against the shipped files.

Read-only. Reports which GFX/SFX files the code loads, which are missing (or only match
case-insensitively, which works on Windows but must be normalised for the port), and which
shipped files are never referenced by code.

    python3 tools/asset_inventory.py                    # human-readable summary
    python3 tools/asset_inventory.py --json out.json    # machine-readable result
    python3 tools/asset_inventory.py --list referenced  # one path per line

Dynamic paths such as "SFX\\Player\\step"+(i+1)+".ogg" are reported as glob patterns
(SFX/Player/step*.ogg) and matched with fnmatch.
"""
import argparse
import fnmatch
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_GAME = ROOT / 'reference/original/scp087b-ee-v4.1'
ASSET_DIRS = ('GFX', 'SFX')
STRING = re.compile(r'"([^"\r\n]*)"')
# Blitz load commands; anything else (e.g. a filename used for display) is reported as "other".
LOADERS = re.compile(
    r'\b(LoadSound|Load3DSound|LoadTexture|LoadAnimTexture|LoadImage|LoadAnimImage|LoadMesh|'
    r'LoadAnimMesh|LoadFont|LoadBrush|LoadSprite|PlayMusic|ReadFile|OpenFile)\b', re.I)


def strip_comment(line):
    """Remove a ';' comment that is not inside a string literal."""
    inside = False
    for i, ch in enumerate(line):
        if ch == '"':
            inside = not inside
        elif ch == ';' and not inside:
            return line[:i]
    return line


def references(source_dir):
    """Yield (file, line_no, path_pattern, loader) for every GFX/SFX literal in *.bb."""
    for bb in sorted(source_dir.glob('*.bb')):
        text = bb.read_bytes().decode('cp1252')
        for no, raw in enumerate(text.splitlines(), 1):
            line = strip_comment(raw)
            literals = list(STRING.finditer(line))
            i = 0
            while i < len(literals):
                parts = [literals[i].group(1)]
                j = i
                # Join "a"+expr+"b" into a*b when the gap is a concatenated expression.
                while j + 1 < len(literals):
                    gap = line[literals[j].end():literals[j + 1].start()].strip()
                    if gap.startswith('+') and gap.endswith('+') and ',' not in gap:
                        parts.append(literals[j + 1].group(1)); j += 1
                    else:
                        break
                joined = '*'.join(parts).replace('\\', '/')
                head = joined.split('/', 1)[0].upper()
                if head in ASSET_DIRS:
                    before = line[:literals[i].start()]
                    calls = LOADERS.findall(before)
                    yield bb.name, no, joined, (calls[-1] if calls else 'other')
                i = j + 1


IMAGE_NAME = re.compile(rb'([A-Za-z0-9_ .:\\/()\-]{1,200}?\.(?:jpg|jpeg|png|bmp|tga|dds))', re.I)


def model_textures(model):
    """Texture basenames embedded in a .x (text), .b3d or .3ds model.

    Blitz3D drops any directory in the stored name and looks for the file next to the model.
    """
    names = []
    for m in IMAGE_NAME.finditer(model.read_bytes()):
        name = m.group(1).decode('ascii').replace('\\', '/').rsplit('/', 1)[-1].strip('"; ')
        if name and name not in names:
            names.append(name)
    return names


def shipped(game_dir):
    return sorted(p.relative_to(game_dir).as_posix() for d in ASSET_DIRS
                  for p in (game_dir / d).rglob('*') if p.is_file())


def analyse(game_dir):
    files = shipped(game_dir)
    lower = {f.lower(): f for f in files}
    refs, used = [], set()
    for src, no, pattern, loader in references(game_dir / 'source'):
        if '*' in pattern:
            hits = [f for f in files if fnmatch.fnmatch(f.lower(), pattern.lower())]
            status = 'ok' if hits else 'missing'
        elif pattern in files:
            hits, status = [pattern], 'ok'
        elif pattern.lower() in lower:
            hits, status = [lower[pattern.lower()]], 'case-mismatch'
        else:
            hits, status = [], 'missing'
        used.update(hits)
        refs.append({'source': src, 'line': no, 'path': pattern, 'loader': loader,
                     'status': status, 'matches': hits})
    # Second pass: textures pulled in by the models the code loads.
    model_refs = []
    for model in sorted(f for f in used if f.lower().endswith(('.x', '.b3d', '.3ds'))):
        folder = model.rsplit('/', 1)[0]
        for name in model_textures(game_dir / model):
            want = f'{folder}/{name}'
            hit = want if want in files else lower.get(want.lower())
            status = 'ok' if hit == want else 'case-mismatch' if hit else 'missing'
            if hit:
                used.add(hit)
            model_refs.append({'model': model, 'texture': name, 'status': status, 'match': hit})
    return {
        'game_dir': str(game_dir),
        'shipped_count': len(files),
        'references': refs,
        'model_textures': model_refs,
        'unreferenced': [f for f in files if f not in used],
        'names_with_spaces': [f for f in files if ' ' in f],
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--game', type=Path, default=DEFAULT_GAME, help='original game directory (contains source/, GFX/, SFX/)')
    ap.add_argument('--json', type=Path, help='write full result as JSON')
    ap.add_argument('--list', choices=('referenced', 'missing', 'unreferenced'), help='print one path per line')
    args = ap.parse_args()
    if not (args.game / 'source').is_dir():
        print(f'[ERROR] {args.game}/source not found', file=sys.stderr); return 1
    result = analyse(args.game)
    if args.json:
        args.json.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    refs = result['references']
    if args.list == 'referenced':
        print('\n'.join(sorted({m for r in refs for m in r['matches']}))); return 0
    if args.list == 'missing':
        print('\n'.join(sorted({r['path'] for r in refs if r['status'] == 'missing'}))); return 0
    if args.list == 'unreferenced':
        print('\n'.join(result['unreferenced'])); return 0
    by_ext = {}
    for f in shipped(args.game):
        ext = f.rsplit('.', 1)[-1].lower() if '.' in f else '(none)'
        by_ext[ext] = by_ext.get(ext, 0) + 1
    print(f"Shipped GFX/SFX files: {result['shipped_count']}  " +
          ', '.join(f'{k}={v}' for k, v in sorted(by_ext.items())))
    print(f"Source references: {len(refs)} ({len({r['path'] for r in refs})} distinct)")
    for status in ('missing', 'case-mismatch'):
        rows = [r for r in refs if r['status'] == status]
        print(f'\n{status}: {len(rows)}')
        for r in rows:
            print(f"  {r['source']}:{r['line']}  {r['loader']:<13} {r['path']}" +
                  (f"  -> {r['matches'][0]}" if r['matches'] else ''))
    mt = result['model_textures']
    print(f"\nTextures referenced by loaded models: {len(mt)}")
    for r in mt:
        if r['status'] != 'ok':
            print(f"  {r['status']:<13} {r['model']} -> {r['texture']}" + (f"  (file: {r['match']})" if r['match'] else ''))
    print(f"\nShipped but referenced neither by code nor by a loaded model: {len(result['unreferenced'])}")
    for f in result['unreferenced']:
        print('  ' + f)
    print(f"\nShipped names containing spaces: {len(result['names_with_spaces'])}")
    for f in result['names_with_spaces']:
        print('  ' + f)
    return 0


if __name__ == '__main__':
    sys.exit(main())
