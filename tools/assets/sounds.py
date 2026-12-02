"""How the original game loads every shipped .ogg: ``LoadSound`` (2D) or ``Load3DSound`` (3D).

Derived from the call sites in ``game.bb`` through ``asset_inventory`` (dynamic names such as
``"SFX\\Player\\step"+(i+1)+".ogg"`` arrive as globs and are expanded there). Nothing is guessed:
a shipped sound that the code reaches in any other way stops the build.

    LoadSound   -> ``bbLoadSound``   -> ``gxAudio::loadSound(f, false)`` -> FSOUND_NORMAL | FSOUND_2D
    Load3DSound -> ``bbLoad3DSound`` -> ``gxAudio::loadSound(f, true)``  -> FSOUND_NORMAL | FSOUND_FORCEMONO
    (reference/blitz3d/bbruntime/bbaudio.cpp:13-25,106-108; gxruntime/gxaudio.cpp:215-226)

The mode is a property of how a sound is *loaded*. A 2D-loaded sound that the game later plays with
``EmitSound`` is still a 2D sample (see docs/ASSETS.md); the converter follows the load command.
"""
import re
import sys
from collections import namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from asset_inventory import STRING, strip_comment  # noqa: E402

SOUND_LOADERS = {'LoadSound': '2d', 'Load3DSound': '3d'}

SoundUse = namedtuple('SoundUse', 'mode file where')
# mode: '2d' or '3d'; file: original on-disk spelling ('SFX/Player/step1.ogg');
# where: human readable call site ('game.bb:528 Load3DSound')


# The expression glued between two string literals in a dynamic file name: a loop counter, with an
# optional constant, e.g. ``(i+1)`` or ``i``. Anything else is not understood and stops the build.
_COUNTER = re.compile(r'^\(?\s*[A-Za-z_]\w*\s*(\+\s*\d+\s*)?\)?$')


def _numeric_wildcards(ref, game_dir, files):
    """The files a dynamic reference really loads: ``"SFX\\Radio\\radio"+(i+1)+".ogg"`` reaches
    ``radio1.ogg`` ... ``radio5.ogg`` but the inventory's glob ``radio*.ogg`` also matches
    ``radioEnding.ogg`` and ``radioMusic.ogg``. The glued expression is a loop counter, so the
    wildcard stands for digits only; this is checked on the source line."""
    line = strip_comment(game_dir.joinpath('source', ref['source']).read_bytes().decode(
        'cp1252').splitlines()[ref['line'] - 1])
    lits = list(STRING.finditer(line))
    gaps = [line[a.end():b.start()].strip() for a, b in zip(lits, lits[1:])]
    glued = [g.strip('+ ').strip() for g in gaps if g.startswith('+') and g.endswith('+')]
    if not glued or not all(_COUNTER.match(g) for g in glued):
        raise ValueError(f"{ref['source']}:{ref['line']}: cannot tell what {ref['path']} expands "
                         f'to (glued expressions: {glued})')
    regex = re.compile('^' + r'\d+'.join(re.escape(part) for part in
                                         ref['path'].lower().split('*')) + '$')
    return [f for f in files if regex.match(f.lower())]


def collect(inventory):
    """Return {file: [SoundUse]} for every .ogg file the original loads as a sound.

    ``inventory`` is the result of ``asset_inventory.analyse``. Only ``game.bb`` counts
    (``server.bb`` is the multiplayer server, D-104). A sound reference made through any other
    command raises ValueError (no default, D-015). Dynamic names are expanded to the numbered files
    they can reach (``_numeric_wildcards``).
    """
    game_dir = Path(inventory['game_dir'])
    found = {}
    for ref in inventory['references']:
        files = [f for f in ref['matches'] if f.lower().endswith('.ogg')]
        if not files:
            continue
        where = f"{ref['source']}:{ref['line']}"
        if ref['loader'] not in SOUND_LOADERS:
            raise ValueError(f"{where}: {ref['path']} is reached by {ref['loader']}, which is not "
                             'LoadSound or Load3DSound; the audio converter cannot classify it')
        if ref['source'] != 'game.bb':
            continue
        if '*' in ref['path']:
            files = _numeric_wildcards(ref, game_dir, files)
        for f in files:
            use = SoundUse(SOUND_LOADERS[ref['loader']], f, f"{where} {ref['loader']}")
            if use not in found.setdefault(f, []):
                found[f].append(use)
    return found
