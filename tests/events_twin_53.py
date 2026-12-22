#!/usr/bin/env python3
"""Independent twin of M5 step 5.3: the small floor events of UpdateFloors (game.bb:2885-5339).

The BASIC is never copied here. The original text of UpdateFloors, with the Cases of step 5.4 (ELEVATOR_START, ELEVATOR,
173_2, BIGSTAIRSROOM, TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2) and the multiplayer DARKNESS emptied, plus
CreateEnemy, CreateObject, Distance2, min / max and Animate2, is read at run time from
reference/original/scp087b-ee-v4.1/source/ and executed by tests/bb_interp.py with Blitz3D semantics (x86 order of sibling
operands, the For bound before every pass, non-short-circuit And / Or, Each and Delete, a deleted object equal to Null).
The engine commands are the MODEL WORLD of tests/hunt_twin.py (positions, yaw and roll as plain 32-bit float state; the
visibility, in-view and channel-playing answers from a hash of the tick's salt) with the commands this step adds, so that
the C++ harness of tests/events_harness_53.py, which runs the real templates of src/game/events/act_*.h, prints the same
trace line for line.

Script (one command per line; floats as 8 hex digits of the IEEE-754 single):
    rng <seed>                    salt <n>                    floor <PlayerFloor>
    fl <i> <FloorActions> <FloorTimer>                         set_int <Global> <n>     set_flt <Global> <bits>
    player <x> <y> <z>            camera <x> <y> <z>          (the collider's and the camera's positions)
    near <k> <dx> <dy> <dz>       the player's collider goes to the k-th live enemy's collider + (dx, dy, dz) and the
                                  camera 0.58 above it
    enemy <k> <x> <y> <z>         places the k-th live enemy's collider
    tick                          one call of UpdateFloors
    spawn <Var> <x> <y> <z> <tex> an enemy made by CreateEnemy and held by the object variable <Var>
    show <i>                      a line FT <i> <FloorActions(i)> <FloorTimer(i)>
    state                         a STATE line (the Globals the events touch, the enemies, the objects, the floors)

What it does not prove: collisions, picks, visibility, the animation sampling and the audio are the engine's (M4); here
they are inputs. The commands that need the scene (loading the spider and the radio, the brick texture) are one trace line
each.
"""

import math
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_fixes_2  # noqa: E402
import bb_fixes_3  # noqa: E402
import generation_twin as gt  # noqa: E402
import hunt_twin as ht  # noqa: E402
from bb_interp import BlitzError, Interp, RNG_EFFECT, f32  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
SOURCE_DIR = ROOT / "reference/original/scp087b-ee-v4.1/source"
bits, from_bits, hx, mix = ht.bits, ht.from_bits, ht.hx, ht.mix

UF_FIRST, UF_LAST = 2885, 5339  # Function UpdateFloors() .. End Function

# Cases that belong to step 5.4 (and the multiplayer spook that no solo map assigns): emptied, so that the twin runs what
# the C++ of this step runs.
NOT_MINE = {"ELEVATOR_START", "ELEVATOR", "173_2", "BIGSTAIRSROOM", "TRANSITION", "ILLUSIONS", "ILLUSIONS_2", "ENDING",
            "ENDING_2", "DARKNESS"}

# The sound handles: one number per name and index, the same formula in the C++ harness (the Sounds struct).
SOUND_SCALARS = ["StoneSFX", "BreathSFX", "RoarSFX", "BehindSFX", "DontlookSFX", "DontlookSFXReverb", "EyeKillerSFX",
                 "SpiderSFX", "FireOn", "FireOff", "RadioMusic", "Music", "PDExplosionSFX", "MetalSFX", "YouAreBraveSFX",
                 "loudstepsound", "SoundSFX", "SoundSFXReverb"]
SOUND_ARRAYS = {"HorrorSFX": 6, "RadioSFX": 6, "GoRightSFX": 4, "AmbientSFX": 32}
TEXTURES = {"mental": 501, "tex173": 502, "eyekiller": 503, "clothwandertex": 504, "unknownTex": 505,
            "brickwalltexture": 506, "brickwalltexture_a2": 507}
SOUND_EMITTER = 4

PRELUDE = """
Global SoundEmitter
Global CurrObject
Global CurrEnemy.ENEMIES
Global EnemyMental.ENEMIES
Global EnemyRedmist.ENEMIES
Global EnemyClothwander.ENEMIES
Global EnemyClothwander2.ENEMIES
Global EnemyClothwander3.ENEMIES
Global EnemyClothwander4.ENEMIES
Global spider, Radio
Global mental, tex173, eyekiller, clothwandertex, unknownTex, brickwalltexture, brickwalltexture_a2
Global StoneSFX, BreathSFX, RoarSFX, BehindSFX, DontlookSFX, DontlookSFXReverb, EyeKillerSFX, SpiderSFX, FireOn, FireOff
Global RadioMusic, Music, PDExplosionSFX, MetalSFX, YouAreBraveSFX, loudstepsound
Global SoundSFX, SoundSFXReverb
Global BEHAVIOUR_HOOK
Dim HorrorSFX(5), RadioSFX(5), GoRightSFX(3), AmbientSFX(31)
"""


def sound_value(name, index=0):
    """The number a sound handle gets in the model (the same formula in the C++ harness)."""
    return 1000 + (ht.fnv(name.lower()) % 997) * 64 + index


def update_floors_lines():
    """The (file, line, text) of UpdateFloors with the Cases of step 5.4 emptied (line numbers are kept)."""
    text = (SOURCE_DIR / "game.bb").read_bytes().decode("cp1252").replace("\r", "").split("\n")
    text = bb_fixes_3.apply("game.bb", text)
    if not text[UF_FIRST - 1].startswith("Function UpdateFloors()") or not text[UF_LAST - 1].startswith("End Function"):
        raise RuntimeError("game.bb: UpdateFloors is not at 2885-5339 (the original source changed?)")
    text = bb_fixes_2.apply(text)  # original-plus-repair (D-181)
    marks = []  # (line, name or None for End Select)
    for n in range(UF_FIRST, UF_LAST + 1):
        m = re.match(r"\s*Case ACT_(\w+)", text[n - 1])
        if m:
            marks.append((n, m.group(1).upper()))
        elif re.match(r"\s*End Select", text[n - 1]):
            marks.append((n, None))
    blank = set()
    for k, (n, name) in enumerate(marks):
        if name in NOT_MINE and k + 1 < len(marks):
            blank.update(range(n + 1, marks[k + 1][0]))
    return [("game.bb", n, "" if n in blank else text[n - 1]) for n in range(UF_FIRST, UF_LAST + 1)]


class EventsTwin(ht.Twin):
    """The interpreter over the original text of UpdateFloors, the model world and the trace."""

    def __init__(self):
        self.trace = []
        self.on = True
        self.salt = 0
        self.pos, self.yaw, self.roll, self.anim = {}, {}, {}, {}
        self.next_channel = 1
        self.keyhit_pass = self.keyhit_calls = self.keydown_pass = self.keydown_calls = 0
        self.floor_handles = set()
        self.floors_marked = False
        self.picked_y = 0.0
        self.ticks = 0
        regs = self._builtins() + self._more_builtins()
        lines = ht.load_lines()
        for k, t in enumerate(PRELUDE.split("\n"), 1):
            lines.append(("<harness53>", k, t))
        lines += update_floors_lines()
        self.it = Interp(lines, extra_builtins=regs + [("$GetINIString$file$section$parameter", self._ini)])
        self.it.rt.new_handle()  # handle 0 is Null
        self.options = {}

    # -- the commands this step adds ---------------------------------------------------------------------------------
    def _more_builtins(self):
        it_new = lambda: self.it.rt.new_handle()  # noqa: E731

        def turn_entity(e, p, y, r, glob=0):
            self.yaw[e] = f32(self.yaw.get(e, 0.0) + y)
            self.roll[e] = f32(self.roll.get(e, 0.0) + r)
            self.out(f"TurnEntity {e} {hx(p)} {hx(y)} {hx(r)}")

        def emit_sound(s, e):
            ch = 0
            if s != 0:
                ch = self.next_channel
                self.next_channel += 1
            self.out(f"EmitSound {s} {e} {ch}")
            return ch

        def create_cube(parent=0):
            e = it_new()
            self.out(f"CreateCube {e}")
            return e

        def load_mesh(_file, parent=0):
            e = it_new()
            self.out(f"LoadMesh {e}")
            return e

        def load_texture(_file, flags=1):
            t = it_new()
            self.out(f"LoadTexture {t}")
            return t

        def sqr(x):
            return f32(math.sqrt(x)) if x >= 0.0 else math.nan

        return [
            ("TurnEntity%entity#pitch#yaw#roll%global=0", turn_entity),
            ("EntityFX%entity%fx", lambda e, fx: self.out(f"EntityFX {e} {fx}")),
            ("%ChannelPlaying%channel", lambda ch: 0 if ch == 0 else self.oracle(ch, 0, 5)),
            ("%EmitSound%sound%entity", emit_sound),
            ("%CreateCube%parent=0", create_cube),
            ("%LoadMesh$file%parent=0", load_mesh),
            ("%LoadTexture$file%flags=1", load_texture),
            ("ScaleTexture%texture#u_scale#v_scale", lambda t, u, v: self.out(f"ScaleTexture {t} {hx(u)} {hx(v)}")),
            # bbmath.cpp:20 `(float)atan2(n,t)*rtod`: rtod is a float constant, the product a float
            ("#ATan2#floata#floatb", lambda y, x: f32(f32(math.atan2(y, x)) * f32(57.2957795130823208767981548141052))),
            ("#Abs#float", lambda x: f32(-x) if x < 0.0 else x),
            ("#Sqr#number", sqr),
        ]

    # -- running a script --------------------------------------------------------------------------------------------
    def reset53(self):
        it = self.it
        it.reset()
        self.trace = []
        self.on = False
        self.pos, self.yaw, self.roll, self.anim = {}, {}, {}, {}
        self.next_channel = 1
        self.salt = 0
        self.ticks = 0
        self.options = dict(area="The First", sector="Upper")
        it.run_main(lambda f, n: (f, n) not in gt.SEEDED_LINES and f != "<harness>")
        it.set_global("PlayState", it.get_global("GAME_SOLO"))
        it.set_global("Brightness", 80)
        it.set_global("collider", self.COLLIDER)
        it.set_global("camera", self.CAMERA)
        it.set_global("SoundEmitter", SOUND_EMITTER)
        it.set_global("MusicChannel", 11)
        it.set_global("SoundChannel", 12)
        it.set_global("ChaseChannel", 13)
        it.set_global("SoundChannelReverb", 14)
        for name, value in TEXTURES.items():
            it.set_global(name, value)
        for name in SOUND_SCALARS:
            it.set_global(name, sound_value(name))
        for name, size in SOUND_ARRAYS.items():
            arr = it.get_array(name)
            for k in range(size):
                arr[k] = sound_value(name, k)
        it.rt.next_handle = self.FIRST_NEW_ID
        self.on = True

    def _live(self, k):
        return self.it.objects("ENEMIES")[k - 1]

    def enemy_var(self, name):
        o = self.it.get_global(name)
        return o["__serial"] if (o is not None and o["__live"]) else -1

    def state_line(self):
        it = self.it
        g = it.get_global
        ints = ["PlayerFloor", "KillTimer", "GameStarted", "DO_ANIMATION", "MusicChannel", "SoundChannel",
                "SoundChannelReverb", "spider", "Radio", "door", "wall", "CurrObject"]
        parts = ["STATE"] + [str(g(n)) for n in ints] + [hx(g("BlurTimer"))]
        parts.append("vars=" + ",".join(str(self.enemy_var(n)) for n in (
            "CurrEnemy", "EnemyMental", "EnemyRedmist", "EnemyClothwander", "EnemyClothwander2", "EnemyClothwander3",
            "EnemyClothwander4")))
        enemies = it.objects("ENEMIES")
        parts.append(f"enemies={len(enemies)}")
        for e in enemies:
            parts.append("E:" + ",".join([str(e["__serial"]), str(e["obj"]), str(e["collider"]), str(e["soundemitter"]),
                                          hx(e["oldx"]), hx(e["oldz"]), str(e["dorotation"]), hx(e["playerlastx"]),
                                          hx(e["playerlastz"]), str(e["playerlastseen"]), hx(e["speed"]),
                                          hx(e["yspeed"]), hx(e["steptimer"])]))
        parts.append("O:" + ",".join(str(x["mesh"]) for x in it.objects("OBJECTS")))
        acts, timers = it.get_array("FloorActions"), it.get_array("FloorTimer")
        parts.append("floors=%08x" % ht.fnv("".join(f"{i} {acts[i]} {timers[i]};" for i in range(211))))
        parts.append("rng=%d" % it.rng)
        return " ".join(parts)

    def run(self, script_lines):
        it = self.it
        for raw in script_lines:
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            w = line.split()
            c = w[0]
            if c == "reset":
                self.reset53()
            elif c == "rng":
                it.seed_rnd(int(w[1]))
            elif c == "salt":
                self.salt = int(w[1])
            elif c == "floor":
                it.set_global("PlayerFloor", int(w[1]))
            elif c == "fl":
                it.get_array("FloorActions")[int(w[1])] = int(w[2])
                it.get_array("FloorTimer")[int(w[1])] = int(w[3])
            elif c == "set_int":
                it.set_global(w[1], int(w[2]))
            elif c == "set_flt":
                it.set_global(w[1], from_bits(int(w[2], 16)))
            elif c == "player":
                self.pos[self.COLLIDER] = tuple(from_bits(int(x, 16)) for x in w[1:4])
            elif c == "camera":
                self.pos[self.CAMERA] = tuple(from_bits(int(x, 16)) for x in w[1:4])
            elif c == "near":
                if not 1 <= int(w[1]) <= len(it.objects("ENEMIES")):
                    continue
                ex, ey, ez = self.p(self._live(int(w[1]))["collider"])
                dx, dy, dz = (from_bits(int(x, 16)) for x in w[2:5])
                px, py, pz = f32(ex + dx), f32(ey + dy), f32(ez + dz)
                self.pos[self.COLLIDER] = (px, py, pz)
                self.pos[self.CAMERA] = (px, f32(py + 0.58), pz)
            elif c == "enemy":
                if 1 <= int(w[1]) <= len(it.objects("ENEMIES")):
                    self.pos[self._live(int(w[1]))["collider"]] = tuple(from_bits(int(x, 16)) for x in w[2:5])
            elif c == "spawn":
                # set-up: an enemy made by the original CreateEnemy and held by one of the object variables
                x, y, z = (from_bits(int(v, 16)) for v in w[2:5])
                enemy = it.call("CreateEnemy", x, y, z, int(w[5]))
                it.G[it.gdecls[w[1].lower()][1]] = enemy
            elif c == "show":
                self.out(f"FT {w[1]} {it.get_array('FloorActions')[int(w[1])]} {it.get_array('FloorTimer')[int(w[1])]}")
            elif c == "tick":
                self.ticks += 1
                self.out(f"TICK {self.ticks}")
                try:
                    it.call("UpdateFloors")
                except BlitzError as exc:
                    # The original stops here ("Object does not exist"): the port skips the statement, the C++ harness
                    # reports the line it skipped and the scenario ends on both sides.
                    self.out("STOP %s" % self._stop_line(exc))
                    return self.trace
            elif c == "state":
                self.out(self.state_line())
            else:
                raise ValueError("unknown script command: " + line)
        return self.trace

    @staticmethod
    def _stop_line(exc):
        m = re.search(r"game\.bb:(\d+)", str(exc))
        return m.group(1) if m else "?"


def run_script(lines):
    t = EventsTwin()
    return t.run(lines)


def main():
    text = sys.stdin.read() if len(sys.argv) < 2 else Path(sys.argv[1]).read_text()
    sys.stdout.write("\n".join(run_script(text.splitlines())) + "\n")


if __name__ == "__main__":
    main()
