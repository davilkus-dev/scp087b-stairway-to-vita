"""Decide what ships and in which pack (plan 12.4, 13, 14; D-106).

Authority for "used" is tools/asset_inventory.py: files the code loads (including dynamic
patterns) plus textures named by loaded models. Everything else is not shipped. A referenced
file that does not exist stays absent (plan 13): nothing is invented and the runtime lookup
fails silently.
"""
import sys
from pathlib import Path

from . import fonts, mesh, normal_maps, paths, port_images, port_sounds, port_streams, sounds, uses

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import asset_inventory  # noqa: E402

GAME_DIR = ROOT / 'reference/original/scp087b-ee-v4.1'
OVERLAY_DIR = ROOT / 'reference/original/scp087b-ee-v4.1-ru-overlay'

# Used by the original code but replaced in the port (plan 13, "Unused after our changes").
# Compared on normalised names.
NOT_SHIPPED = (
    'gfx/launcher.jpg', 'gfx/launcher_a1.png', 'gfx/launcher_a1_s1.png',
    'gfx/launcher_a1_s2.png', 'gfx/launcher_a2.png', 'gfx/launcher_s1.png',
    'gfx/launcher_s2.png',   # the Windows launcher is replaced by the main menu
    'gfx/npc/player.jpg',    # multiplayer avatar only (game.bb:1596, server.bb)
)

# The shared logo (M4 step 4.2, D-140, DEVIATION(D-123)): with the label lines of both pictures covered (textures.
# PROMPT_COVERS) GFX/scp.jpg (loading) and GFX/scpdone.jpg (done) are the same logo, and the tagline under it is English in
# the Russian overlay too, so ONE image ships: the English gfx/scp.jpg, in game.pak (used by both screens, in both
# languages). Why that one: it is the largest of the four files (45,097 bytes against 33,651, 27,295 and 30,736, so the
# least JPEG noise) and it is the picture the game shows first. The overlay's copy of it and both copies of
# GFX/scpdone.jpg are not shipped (they are reported as overlay_unused / excluded).
SHARED_LOGO = 'gfx/scp.jpg'
LOGO_REPLACED = ('gfx/scpdone.jpg',)

# Menu set (plan 14): what the original already loads before the game starts and that has no
# language variant. Menu background, logo, menu font and music are new assets (TODO.md).
MENU_SET = ('sfx/button.ogg',)   # game.bb:16 ButtonSFX


def pack_type(path):
    """Converter that handles a shipped file: 'ogg' (sound), 'texture' (JPG/PNG), 'mesh' (.x and
    .b3d, static or skinned), 'font' (TTF) or 'raw'."""
    if path.endswith('.ogg'):
        return 'ogg'
    if path.endswith(('.jpg', '.png')):
        return 'texture'
    if path.endswith(('.x', '.b3d')):
        return 'mesh'
    if path.endswith('.ttf'):
        return 'font'
    return 'raw'


class Item:
    """One shipped file: where it comes from and where it goes."""
    __slots__ = ('pack', 'path', 'source', 'original', 'overlay')

    def __init__(self, pack, path, source, original, overlay):
        self.pack, self.path, self.source = pack, path, source
        self.original, self.overlay = original, overlay   # original: 'GFX/npc/173.jpg' (disk spelling)


def build_plan(game_dir=GAME_DIR, overlay_dir=OVERLAY_DIR):
    """Return (items, report). Items are sorted by (pack, path)."""
    inv = asset_inventory.analyse(game_dir)
    unused = set(inv['unreferenced'])
    items, seen = [], {}
    overlay_files = {}
    if overlay_dir is not None and Path(overlay_dir).is_dir():
        for p in sorted(Path(overlay_dir).rglob('*')):
            rel = p.relative_to(overlay_dir).as_posix()
            if p.is_file() and rel.split('/', 1)[0].upper() in asset_inventory.ASSET_DIRS:
                overlay_files[paths.normalise(rel)] = (rel, p)
    excluded = []
    for rel in asset_inventory.shipped(game_dir):
        key = paths.normalise(rel)
        if rel in unused:
            # OB-002 (D-183): the original never loads its two normal maps (they stay in report['unused']); the port's
            # bump shader draws them, so they ship, in game.pak.
            if key in normal_maps.NORMAL_MAPS:
                items.append(Item('game', key, game_dir / rel, rel, False))
            continue
        if key in NOT_SHIPPED or key in LOGO_REPLACED:
            excluded.append(rel)
            continue
        if key in seen:
            raise ValueError(f'{rel} and {seen[key]} collide as {key}')
        seen[key] = rel
        src = game_dir / rel
        if key in port_sounds.PORT_SOUNDS:   # DEVIATION(D-190): the port's own file under the original's entry name
            src = port_sounds.ROOT / port_sounds.PORT_SOUNDS[key].source
        if key in fonts.PORT_REPLACED:       # DEVIATION(D-193): the port's own sign font under the original's entry name
            src = fonts.PORT_REPLACED[key][0]
        if key == SHARED_LOGO:
            # one picture for both languages: the overlay's file stays in overlay_files and is reported as not shipped
            items.append(Item('game', key, src, rel, False))
        elif key in overlay_files:
            orel, opath = overlay_files.pop(key)
            items.append(Item('en', key, src, rel, False))
            items.append(Item('ru', key, opath, rel, True))
        elif key in MENU_SET:
            items.append(Item('menu', key, src, rel, False))
        else:
            items.append(Item('game', key, src, rel, False))
    # Fonts the game loads (LoadFont) whose file does not exist are replaced by the registered
    # substitute (D-103: GFX\Courier.ttf -> Liberation Mono); no other font may be missing.
    font_uses = fonts.collect(inv)
    substituted = {}
    for key, found in sorted(font_uses.items()):
        if key in seen:
            continue
        if key not in fonts.SUBSTITUTES:
            raise ValueError(f'{found[0].where}: font {found[0].file} does not exist and has no '
                             'registered substitute')
        source, what = fonts.SUBSTITUTES[key]
        items.append(Item('game', key, source, found[0].file, False))
        substituted[paths.blitz_path(found[0].file)] = what
    # Fonts of the port itself (M6 step 6.1, D-148 item 2): the menu font is not one the original loads, so it is not a
    # substitute and has no original file; it belongs to the menu set (plan 14).
    port_font_uses = fonts.port_font_uses()
    for key, (source, _what) in sorted(fonts.PORT_FONTS.items()):
        items.append(Item('menu', key, source, key, False))
    # Pictures of the port itself (M6 step 6.6, D-154): the credits card's emblem, drawn from the owner's SVG in tools/art_sources/. They
    # belong to the menu set; `original` is the source file (a path in this repository).
    for key, spec in sorted(port_images.PORT_IMAGES.items()):
        items.append(Item('menu', key, port_images.ROOT / spec.source, spec.source, False))
    # M7 (D-159): streamed sounds of the port (the main menu's music): raw entries of the menu set, read by the engine while they play.
    for key, spec in sorted(port_streams.PORT_STREAMS.items()):
        items.append(Item('menu', key, port_streams.ROOT / spec.source, spec.source, False))
    # Overlay files whose English counterpart is not shipped are not shipped either.
    overlay_unused = sorted(r for r, _ in overlay_files.values())
    items.sort(key=lambda it: (paths.PACK_ORDER[it.pack], it.path))
    refs = {}   # normalised path -> distinct spellings the code uses
    for r in inv['references']:
        for m in r['matches']:
            if r['path'] != m and '*' not in r['path']:
                refs.setdefault(paths.normalise(m), set()).add(r['path'].replace('/', '\\'))
    missing = sorted({r['path'].replace('/', '\\') for r in inv['references']
                      if r['status'] == 'missing'} - set(substituted))
    ignored = sorted({f"{m['model']} -> {m['texture']}" for m in inv['model_textures']
                      if m['status'] == 'missing'})
    texture_uses, screen_images = uses.collect(game_dir, inv)
    sound_uses = sounds.collect(inv)
    mesh_uses = mesh.collect_uses(inv)
    report = {'unused': sorted(unused), 'excluded': sorted(excluded),
              'uses': texture_uses, 'screen_images': screen_images, 'sound_uses': sound_uses, 'mesh_uses': mesh_uses,
              'font_uses': font_uses, 'port_font_uses': port_font_uses, 'font_chars': fonts.derive(game_dir),
              'overlay_unused': overlay_unused, 'missing': missing, 'substituted': substituted,
              'missing_model_textures': ignored,
              'code_spellings': {k: sorted(v) for k, v in sorted(refs.items())}}
    return items, report
