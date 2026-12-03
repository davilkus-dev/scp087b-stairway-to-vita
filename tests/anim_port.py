"""Test-only Python twin of what the game reads back from the animator: ``AnimTime`` after ``SetAnimTime`` and the game's
``Animate2`` (M4 step 4.2, D-140). Every float operation is rounded to IEEE single after each step, as Blitz's 32-bit
code does; nothing here is used by the build or the game.

    animator.cpp:137-154   ``setAnimTime``: ``_time = fmod(time, seq_len)``, ``+ seq_len`` when negative
    bbblitz3d.cpp:562-572  ``LoadAnimMesh`` leaves ``_time`` = 0 (``animate(1, 0, 0, 0)``)
    game.bb:2186-2190      ``Animate2``

The pose itself (key sampling, slerp, bone matrices) is tests/skin_pose.py in doubles; the C++ is compared with that.
"""
import math
import struct

SEQ_LEN = 305          # the ANIM chunk of mental.b3d (docs/ASSETS.md)


def f32(x):
    """Round a double to the nearest IEEE single (round half to even), as a float store does."""
    return struct.unpack('<f', struct.pack('<f', x))[0]


def f32_hex(x):
    return struct.pack('<f', x).hex()


def set_anim_time(time, seq_len=SEQ_LEN):
    """``_time = fmod(time, _seq_len); if (_time < 0) _time += _seq_len``. fmod of two floats is exact."""
    t = f32(math.fmod(time, seq_len))
    if t < 0:
        t = f32(t + seq_len)
    return t


class Animator:
    """The state of one LoadAnimMesh entity: one float."""

    def __init__(self, seq_len=SEQ_LEN):
        self.seq_len = seq_len
        self.time = 0.0                  # animate(1, 0, 0, 0)

    def set_anim_time(self, time):
        self.time = set_anim_time(time, self.seq_len)

    def anim_time(self):
        return self.time


def animate2(anim, curr, start, quit, speed):
    """game.bb:2186-2190."""
    anim.set_anim_time(f32(curr + speed))
    if anim.anim_time() > float(quit):
        anim.set_anim_time(float(start))
    if anim.anim_time() < float(start):
        anim.set_anim_time(float(quit))


# The call sites of Animate2 (game.bb line, start, quit, speed as the game computes it). `10 * enemy\speed` is a float
# product of the Int 10 and the Float field; the speeds are float literals.
def walk_speed(enemy_speed):
    return f32(10.0 * f32(enemy_speed))


CALL_SITES = (
    ('1968 walk 0.013', 0, 14, walk_speed(0.013)),
    ('1968 walk 0.035', 0, 14, walk_speed(0.035)),
    ('1968 walk 0.0166', 0, 14, walk_speed(0.0166)),
    ('1969 idle', 205, 299, f32(0.08)),
    ('1971 near', 32, 44, f32(0.2)),
    ('3397 redmist', 206, 250, f32(0.05)),
    ('3607 slow', 88, 94, f32(0.018)),
)


def sequence(start, quit, speed, ticks, first=0.0):
    """AnimTime after each of ``ticks`` calls of Animate2(obj, AnimTime(obj), start, quit, speed) on a new model."""
    anim = Animator()
    anim.time = first
    out = []
    for _ in range(ticks):
        animate2(anim, anim.anim_time(), start, quit, speed)
        out.append(anim.anim_time())
    return out
