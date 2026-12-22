"""Sounds of the original that the port replaces with its own file (D-190).

The pack entry keeps the original's name, use (2D / 3D) and type, so the game code does not know; only the bytes come from ``assets/``.
The original file is never read into a pack.
"""
from collections import namedtuple
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PortSound = namedtuple('PortSound', 'source what')

# normalised path of the original sound -> what ships in its place; ``source`` is relative to the repository root
PORT_SOUNDS = {
    # DEVIATION(D-190): the original's file is a commercial song under radio static and may not be shipped (docs/LICENCE_REPORT.md).
    'sfx/radio/radiomusic.ogg': PortSound(
        source='assets/sfx/radio_music.ogg',
        what='port: the broken-room radio (game.bb:588, 5175), Kevin MacLeod "Your Call" edited with a radio filter and generated '
             'static (tools/make_radio_song.py), CC BY 4.0 (D-190)'),
}
