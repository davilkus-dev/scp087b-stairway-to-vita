"""The game's own music that the engine streams from the pack while it plays (D-176; TODO post-port D1).

Until D-176 every Ogg entry of ``game.pak`` was read into RAM at Play and decoded from there (D-141 item 2: 63 sounds, 20.66 MiB). The
long MUSIC tracks are now stored as ``ogg_stream`` entries (``pack.TYPE_OGG_STREAM``): the same original Ogg bytes, renamed only
(entry ``<path>.2d`` as before), but the loader does not read them; the engine opens each one on its own pack handle and reads it a
64 KiB block at a time from the SoLoud mixer thread while it plays (the D-159 path of the main menu's track).

Which sounds qualify is decided HERE, by name, and checked at build time (``check``): a streamed sound must be

* **2D** (loaded with ``LoadSound`` only: a 3D sound is mixed to mono and positioned each tick, and several voices of an ambient play
  at once; they stay in RAM),
* in **game.pak** (the language packs are swapped in place at a language change and hold the voice lines; the menu pack is read at boot),
* **44.1 kHz** (the mixer's rate: no resampling in the stream path, exactly as the RAM path plays it),
* **longer than 20 s** (a track, not an effect; the short ones are ``pcm`` or small Ogg that cost less than a read-ahead block),
* and **never sought or restarted by the game at an exact time**: every use in ``game.bb`` is ``PlaySound`` / ``LoopSound`` /
  ``ChannelVolume`` / ``StopChannel`` / ``ChannelPlaying``, which the engine implements on a streamed voice exactly as on a RAM voice.

``STREAMED_MUSIC`` maps the normalised path to (the original's name for it in ``game.bb``, where it is used).
"""
from . import paths

# normalised path -> (global in game.bb, how the game uses it). Line numbers: game.bb of v4.1.
STREAMED_MUSIC = {
    'sfx/music/the_beginning.ogg': ('MusicIntro', 'game.bb:579, played from 1026 while GameStarted = False, then replaced'),
    'sfx/music/deep_hell.ogg': ('MusicDeep', 'game.bb:580, LoopSound + PlaySound at 1016 (floors 1-139 once DeepMusicON)'),
    'sfx/music/ice_demon.ogg': ('MusicSecondArea', 'game.bb:581, LoopSound + PlaySound at 1012 and 4054 (floors above 139, the second area)'),
    'sfx/music/elevator.ogg': ('MusicElevator', 'game.bb:582, PlaySound at 2947 (the handle is dropped; plays to its end)'),
    'sfx/music/gathering_darkness.ogg': ('Music', 'game.bb:583, PlaySound at 1021 and 4836, ChannelVolume fades at 4841'),
    'sfx/music/escape.ogg': ('EscapeSFX', 'game.bb:602, PlaySound at 4206 (the ending scene)'),
    'sfx/music/last_seconds_of_life.ogg': ('LastSecondsOfLifeSFX', 'game.bb:603, PlaySound at 4222 (the ending scene)'),
    'sfx/music/ending.ogg': ('EndingSFX', 'game.bb:604, PlaySound at 4297 (the ending scene, when FloorTimer reaches 5650)'),
    'sfx/events/ambient_cave.ogg': ('AmbientCaveSFX', 'game.bb:612, LoopSound + PlaySound at 2983 as the MusicChannel of the cave'),
    'sfx/events/chase.ogg': ('ChaseSFX', 'game.bb:584, LoopSound at 4131 + PlaySound at 4064 / 4131 (two voices can overlap)'),
}

STREAM_PACK = 'game'
MIN_SECONDS = 20.0  # a track, not an effect


def is_streamed(path):
    return path in STREAMED_MUSIC


def check(item_path, pack_name, modes, decoded):
    """Raises audio.AudioError if the sound named ``item_path`` cannot be streamed as the module docstring requires.

    ``modes``: the set of load modes the game uses on the file; ``decoded``: the decoded file (rate, channels, frames)."""
    from . import audio   # audio.py imports this module: the import is made when it is needed
    what = f'{item_path}: streamed music'
    if pack_name != STREAM_PACK:
        raise audio.AudioError(f'{what} must be in {STREAM_PACK}.pak (it is in {pack_name}.pak)')
    if modes != {'2d'}:
        raise audio.AudioError(f'{what} must be loaded with LoadSound only (game.bb uses {sorted(modes)})')
    if decoded.rate != audio.OUT_RATE or decoded.channels not in (1, 2):
        raise audio.AudioError(f'{what} must be 44.1 kHz with 1 or 2 channels (found {decoded.rate} Hz, {decoded.channels} channels)')
    if decoded.frames < MIN_SECONDS * decoded.rate:
        raise audio.AudioError(f'{what} is shorter than {MIN_SECONDS:.0f} s ({decoded.frames / decoded.rate:.1f} s)')


def check_names():
    """Every key is a normalised path (a typo would silently stream nothing)."""
    for key in STREAMED_MUSIC:
        if paths.normalise(key) != key or not key.endswith('.ogg'):
            raise ValueError(f'STREAMED_MUSIC key {key!r} is not a normalised .ogg path')
