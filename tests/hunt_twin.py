#!/usr/bin/env python3
"""Independent twin of M5 step 5.2: what hunts the player (enemies, glimpses, death, restart, teleport).

The BASIC is never copied here. The original text of CreateEnemy / UpdateEnemies (game.bb:1943-2040), UpdateGlimpses
(2137-2155), Animate2 (2186-2190), Distance2 (5341-5346), RestartGame (5348-5427), Kill (5429-5535) and TeleportToFloor
(5537-5562), together with the generation functions that RestartGame calls (CreateMap, CreateGlimpses), is read at run
time from reference/original/scp087b-ee-v4.1/source/ and executed by tests/bb_interp.py with Blitz3D semantics (x86
evaluation order of sibling operands, the For bound before every pass, non-short-circuit And/Or, Each and Delete, a deleted
object equal to Null). The engine commands are a MODEL WORLD shared with the C++ harness of tests/test_hunt_loop.py:

  * positions, yaw, roll and animation time are plain 32-bit float state changed by the mutators in the simplest way that
    both languages can repeat exactly (PositionEntity sets, MoveEntity / TranslateEntity add, RotateEntity sets yaw and
    roll, PointEntity sets the yaw from the two positions, SetAnimTime stores fmod(time, 305));
  * EntityVisible, EntityInView, EntityCollided and LinePick answer from a hash of the tick's `salt` and their arguments
    (the same function on both sides): consistent inside a tick, different from tick to tick, about 62 % true.

The result is a TRACE: one line per Blitz command that changes something (arguments as IEEE bit patterns), per Rand / Rnd
call (range and result) and per sound command, plus a STATE line on request. The C++ side prints the same lines from the
real templates of src/game/enemy_loop.h and src/game/death_loop.h and the two traces must be identical.

What the model does not prove: collisions, picks, visibility and the animation sampling themselves are the engine's
(M4, tested there and on the Vita); here they are inputs.

Script format (shared with the C++ harness; one command per line, floats as 8 hex digits of the IEEE-754 single):
    rng <seed>                  section <upper|lower|second>         salt <n>
    set_int <Global> <n>        set_flt <Global> <bits>
    pos <e> <x> <y> <z>         rot <e> <yaw> <roll>                 anim <e> <time>
    new_glimpse <e>             new_object <e>                       (set-up, not traced)
    create_enemy <x> <y> <z> <tex>    speed <k> <bits>    step <k> <bits>    field <k> <name> <int>   (k = 1-based live enemy)
    delete_enemy <k>            update_enemies    update_glimpses
    kill_until_restart <hit> [<quit>]   (Kill once per tick while KillTimer > 0; the death screen's loop sees the restart key on
                                its <hit>-th pass and the quit key on its <quit>-th)
    restart                     teleport <n>                         playstate <0|1>       state
"""

import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_fixes_1  # noqa: E402
import bb_fixes_3  # noqa: E402
import bb_interp  # noqa: E402
import generation_twin as gt  # noqa: E402
from bb_interp import Interp, RNG_EFFECT, f32  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
SOURCE_DIR = ROOT / "reference/original/scp087b-ee-v4.1/source"
_vec = bb_interp._vec

# What the generation twin already loads (CreateMap, CreateFloor, CreateGlimpse(s), the types, the constants) plus what
# 5.2 reads. (file, first line, last line, text the first line must start with)
EXTRA_SEGMENTS = (
    ("game.bb", 37, 37, "Global DO_ANIMATION%"),
    ("game.bb", 424, 424, "Global up#"),
    ("game.bb", 429, 429, "Global BlurTimer#"),
    ("game.bb", 431, 432, "Global ColliderXRadius#"),
    ("game.bb", 436, 436, "Global DropSpeed#"),
    ("game.bb", 472, 472, "Global camera"),
    ("game.bb", 484, 484, "Global PlayerFloor, KillTimer%"),
    ("game.bb", 488, 488, "Global collider"),
    ("game.bb", 521, 521, "Dim MonsterStepSFX(4)"),
    ("game.bb", 546, 546, "Global DeathSFX"),
    ("game.bb", 551, 551, "Global NoSFX"),
    ("game.bb", 567, 567, "Global MUSIC_ON"),
    ("game.bb", 678, 678, "Global EndingSceneMod"),
    ("game.bb", 685, 685, "Global GameStarted"),
    ("game.bb", 692, 696, "Global IsPaused"),
    ("game.bb", 698, 701, "Global steptimer"),
    ("game.bb", 703, 704, "Global MusicTimer#"),
    ("game.bb", 708, 708, "Global DeepMusicON"),
    ("game.bb", 825, 825, "Global introtimer"),
    ("game.bb", 1943, 2040, "Function UpdateEnemies()"),
    ("game.bb", 2121, 2126, "Function CreateObject()"),
    ("game.bb", 2137, 2155, "Function UpdateGlimpses()"),
    ("game.bb", 2186, 2190, "Function Animate2("),
    ("game.bb", 5341, 5346, "Function Distance2#"),
    ("game.bb", 5348, 5427, "Function RestartGame()"),
    ("game.bb", 5429, 5535, "Function Kill()"),
    ("game.bb", 5537, 5562, "Function TeleportToFloor(num)"),
)
# Declarations the original gets from lines that call the launcher (options.ini, GraphicsWidth) and from the sound block:
# the same names and types, set by the harness. Not original text.
HARNESS_PRELUDE = """
Global Brightness
Global viewport_center_x
Global viewport_center_y
Global MusicChannel
Global SoundChannel
Global SoundChannelReverb
Global ChaseChannel
; harness helpers (not original text): what the events do to an enemy, and objects made with a given entity id
Function TestDeleteEnemy(n)
	Local c
	For en.ENEMIES = Each ENEMIES
		c = c + 1
		If c = n Then
			FreeEntity en\\collider
			FreeEntity en\\obj
			Delete en
		EndIf
	Next
End Function
Function TestAddGlimpse(ent)
	g.GLIMPSES = New GLIMPSES
	g\\obj = ent
End Function
Function TestAddObject(ent)
	o.OBJECTS = New OBJECTS
	o\\mesh = ent
End Function
"""

SECTIONS = gt.SECTIONS
M32 = 0xFFFFFFFF


def bits(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


def from_bits(u):
    return struct.unpack("<f", struct.pack("<I", u & M32))[0]


def hx(f):
    return "%08x" % bits(f)


def mix(*vals):
    """The one hash both sides use for the oracle answers (32-bit, no float)."""
    h = 0x811C9DC5
    for v in vals:
        h ^= v & M32
        h = (h * 0x01000193) & M32
        h ^= h >> 15
        h = (h * 0x2C1B3C6D) & M32
        h ^= h >> 12
        h = (h * 0x297A2D39) & M32
        h ^= h >> 15
    return h


def fnv(text):
    h = 0x811C9DC5
    for b in text.encode("latin-1"):
        h ^= b
        h = (h * 0x01000193) & M32
    return h


def load_lines():
    files = {}
    out = []
    segments = list(gt.SEGMENTS) + [s for s in EXTRA_SEGMENTS if s not in gt.SEGMENTS]
    for name, first, last, expect in segments:
        if name not in files:
            files[name] = bb_fixes_3.apply(name, bb_fixes_1.apply(
                name, (SOURCE_DIR / name).read_bytes().decode("cp1252").replace("\r", "").split("\n")))
        lines = files[name]
        if not lines[first - 1].startswith(expect):
            raise RuntimeError(f"{name}:{first} is not '{expect}...' (the original source changed?)")
        out.extend((name, n, lines[n - 1]) for n in range(first, last + 1))
    for k, text in enumerate(HARNESS_PRELUDE.split("\n"), 1):
        out.append(("<harness>", k, text))
    return out


class ProgramEnd(Exception):
    """The original's `End` statement (Kill's quit key)."""


class Twin:
    """One interpreter over the original text, the model world and the trace."""

    COLLIDER, CAMERA, FIRST_NEW_ID = 2, 3, 100

    def __init__(self):
        self.trace = []
        self.on = True
        self.salt = 0
        self.pos, self.yaw, self.roll, self.anim = {}, {}, {}, {}
        self.next_channel = 1
        self.keyhit_pass = 0  # KeyHit(1) answers 1 on this call of Kill's loop (0: never)
        self.keyhit_calls = 0
        self.keydown_pass = 0  # KeyDown(57) answers 1 on this call (0: never)
        self.keydown_calls = 0
        self.floor_handles = set()
        self.floors_marked = False
        self.picked_y = 0.0
        regs = self._builtins()
        self.it = Interp(load_lines(), extra_builtins=regs + [("$GetINIString$file$section$parameter", self._ini)])
        self.it.rt.new_handle()  # handle 0 is Null: the first handle made is 1
        self.options = {}

    # -- trace ----------------------------------------------------------------------------------------------------
    def out(self, line):
        if self.on:
            self.trace.append(line)

    def _ini(self, _file, _section, parameter):
        return self.options.get(parameter.lower(), "")

    # -- the model world -----------------------------------------------------------------------------------------
    def p(self, e):
        return self.pos.get(e, (0.0, 0.0, 0.0))

    def oracle(self, a, b, k):
        return 1 if ((mix(self.salt, a, b, k) >> 7) & 7) < 5 else 0

    def _builtins(self):
        it_new = lambda: self.it.rt.new_handle()  # noqa: E731

        def create_pivot(parent=0):
            e = it_new()
            self.out(f"CreatePivot {e}")
            return e

        def load_anim_mesh(_file, parent=0):
            e = it_new()
            self.out(f"LoadAnimMesh {e}")
            return e

        def scale_entity(e, x, y, z, glob=0):
            self.out(f"ScaleEntity {e} {hx(x)} {hx(y)} {hx(z)}")

        def position_entity(e, x, y, z, glob=0):
            self.pos[e] = (x, y, z)
            self.out(f"PositionEntity {e} {hx(x)} {hx(y)} {hx(z)}")

        def move_entity(e, x, y, z):
            px, py, pz = self.p(e)
            self.pos[e] = (f32(px + x), f32(py + y), f32(pz + z))
            self.out(f"MoveEntity {e} {hx(x)} {hx(y)} {hx(z)}")

        def translate_entity(e, x, y, z, glob=0):
            px, py, pz = self.p(e)
            self.pos[e] = (f32(px + x), f32(py + y), f32(pz + z))
            self.out(f"TranslateEntity {e} {hx(x)} {hx(y)} {hx(z)}")

        def rotate_entity(e, pitch, yaw, roll, glob=0):
            self.yaw[e], self.roll[e] = yaw, roll
            self.out(f"RotateEntity {e} {hx(pitch)} {hx(yaw)} {hx(roll)}")

        def point_entity(e, t, roll=0.0):
            ex, _ey, ez = self.p(e)
            tx, _ty, tz = self.p(t)
            self.yaw[e] = f32(f32(f32(tx - ex) * 7.0) + f32(tz - ez))
            self.out(f"PointEntity {e} {t}")

        def entity_type(e, t, rec=0):
            self.out(f"EntityType {e} {t}")

        def entity_radius(e, x, y=0.0):
            self.out(f"EntityRadius {e} {hx(x)} {hx(y)}")

        def entity_texture(e, tex, frame=0, index=0):
            self.out(f"EntityTexture {e} {tex}")

        def free_entity(e):
            if e == 0:  # bbFreeEntity of the null handle does nothing (the `FreeEntity room\sign` of floors 0 and 140)
                return
            # RestartGame's `For room.FLOORS = Each FLOORS` frees two entities per floor; the C++ host has one call for
            # the whole stack (FreeFloors), so the frees of the floors' own entities collapse into one line.
            if e in self.floor_handles:
                if not self.floors_marked:
                    self.floors_marked = True
                    self.out("FreeFloors")
                return
            self.out(f"FreeEntity {e}")

        def set_anim_time(e, t, seq=0):
            m = f32(math.fmod(t, 305.0))
            if m < 0:
                m = f32(m + 305.0)
            self.anim[e] = m
            self.out(f"SetAnimTime {e} {hx(t)}")

        def rand(a, b):
            self.it.rt.rng, v = _vec.rand(self.it.rt.rng, a, b)
            self.out(f"Rand {a} {b} {v}")
            return v

        def rnd(a, b):
            self.it.rt.rng, v = _vec.rnd(self.it.rt.rng, a, b)
            self.out(f"Rnd {hx(a)} {hx(b)} {hx(v)}")
            return v

        def play_sound(s):
            ch = 0
            if s != 0:
                ch = self.next_channel
                self.next_channel += 1
            self.out(f"PlaySound {s} {ch}")
            return ch

        def emit_sound(s, e):
            self.out(f"EmitSound {s} {e}")
            return 0

        def line_pick(x, y, z, dx, dy, dz, radius=0.0):
            hit = self.oracle(int(bits(x) >> 8), int(bits(y) >> 8), 77)
            if hit:
                self.picked_y = f32((mix(self.salt, 99) & 0xFFFF) / 65536.0 * 4.0 - 2.0)
            self.out(f"LinePick {hx(x)} {hx(y)} {hx(z)} {hx(dx)} {hx(dy)} {hx(dz)} {hit}")
            return hit

        def key_hit(_key):
            self.keyhit_calls += 1
            return 1 if self.keyhit_pass and self.keyhit_calls == self.keyhit_pass else 0

        def key_down(_key):
            self.keydown_calls += 1
            return 1 if self.keydown_pass and self.keydown_calls == self.keydown_pass else 0

        def end():
            raise ProgramEnd()

        regs = [
            ("%CreatePivot%parent=0", create_pivot),
            ("%LoadAnimMesh$file%parent=0", load_anim_mesh),
            ("ScaleEntity%entity#x_scale#y_scale#z_scale%global=0", scale_entity),
            ("PositionEntity%entity#x#y#z%global=0", position_entity),
            ("#EntityX%entity%global=0", lambda e, g=0: self.p(e)[0]),
            ("#EntityY%entity%global=0", lambda e, g=0: self.p(e)[1]),
            ("#EntityZ%entity%global=0", lambda e, g=0: self.p(e)[2]),
            ("#EntityYaw%entity%global=0", lambda e, g=0: self.yaw.get(e, 0.0)),
            ("#EntityRoll%entity%global=0", lambda e, g=0: self.roll.get(e, 0.0)),
            ("RotateEntity%entity#pitch#yaw#roll%global=0", rotate_entity),
            ("MoveEntity%entity#x#y#z", move_entity),
            ("TranslateEntity%entity#x#y#z%global=0", translate_entity),
            ("PointEntity%entity%target#roll=0", point_entity),
            ("EntityType%entity%collision_type%recursive=0", entity_type),
            ("EntityRadius%entity#x_radius#y_radius=0", entity_radius),
            ("EntityTexture%entity%texture%frame=0%index=0", entity_texture),
            ("FreeEntity%entity", free_entity),
            ("%EntityVisible%src_entity%dest_entity", lambda a, b: self.oracle(a, b, 1)),
            ("%EntityInView%entity%camera", lambda e, c: self.oracle(e, c, 2)),
            ("%EntityCollided%entity%type", lambda e, t: self.oracle(e, t, 3)),
            ("SetAnimTime%entity#time%anim_seq=0", set_anim_time),
            ("#AnimTime%entity", lambda e: self.anim.get(e, 0.0)),
            ("%LinePick#x#y#z#dx#dy#dz#radius=0", line_pick),
            ("#PickedY", lambda: self.picked_y),
            ("UpdateWorld#elapsed_time=1", lambda t=1.0: self.out("UpdateWorld")),
            ("AmbientLight#red#green#blue", lambda r, g, b: self.out(f"AmbientLight {hx(r)} {hx(g)} {hx(b)}")),
            ("CameraFogRange%camera#near#far", lambda c, n, f: self.out(f"CameraFogRange {c} {hx(n)} {hx(f)}")),
            ("%PlaySound%sound", play_sound),
            ("StopChannel%channel", lambda c: self.out(f"StopChannel {c}")),
            ("ChannelVolume%channel#volume", lambda c, v: self.out(f"ChannelVolume {c} {hx(v)}")),
            ("%EmitSound%sound%entity", emit_sound),
            ("UpdateBlur#power", lambda p: self.out(f"UpdateBlur {hx(p)}")),
            ("RenderWorld#tween=1", lambda t=1.0: self.out("RenderWorld")),
            ("%KeyHit%key", key_hit),
            ("%KeyDown%key", key_down),
            ("MoveMouse%x%y", lambda x, y: None),
            ("Flip%vwait=1", lambda v=1: None),
            ("Delay%millisecs", lambda ms: None),
            ("%GraphicsWidth", lambda: 960),
            ("%GraphicsHeight", lambda: 544),
            ("%LoadSound$file", lambda name: self.it.rt.new_handle(name)),
            ("%Load3DSound$file", lambda name: self.it.rt.new_handle(name)),
            ("#Sqr#number", lambda x: f32(math.sqrt(x)) if x >= 0.0 else math.nan),  # bbmath.cpp: sqrt in float
            ("DebugLog$text", lambda s: None),  # Kill's DebugLog "PICKED!" (the multiplayer respawn): no effect
            ("End", end),
            ("%Rand%from%to=1", rand, RNG_EFFECT),
            ("#Rnd#from#to=0", rnd, RNG_EFFECT),
        ]
        return regs

    # -- running a script ----------------------------------------------------------------------------------------
    def reset(self, section):
        it = self.it
        it.reset()
        self.trace = []
        self.on = False
        self.pos, self.yaw, self.roll, self.anim = {}, {}, {}, {}
        self.next_channel = 1
        self.salt = 0
        self.keyhit_pass = 0
        self.keyhit_calls = 0
        self.keydown_pass = 0
        self.keydown_calls = 0
        self.floor_handles = set()
        self.floors_marked = False
        area, sector = SECTIONS[section]
        self.options = dict(area=area, sector=sector)
        it.run_main(lambda f, n: (f, n) not in gt.SEEDED_LINES and f != "<harness>")  # declarations, initial values
        it.set_global("PlayState", it.get_global("GAME_SOLO"))
        it.set_global("area", area)
        it.set_global("sector", sector)
        it.set_global("Brightness", 80)
        it.set_global("collider", self.COLLIDER)
        it.set_global("camera", self.CAMERA)
        it.set_global("DeathSFX", 70)
        it.set_global("NoSFX", 71)
        for i in range(4):
            it.get_array("MonsterStepSFX")[i] = 60 + i
        it.set_global("MusicChannel", 11)
        it.set_global("SoundChannel", 12)
        it.set_global("ChaseChannel", 13)
        it.set_global("SoundChannelReverb", 14)
        it.rt.next_handle = self.FIRST_NEW_ID

    def _live(self, k):
        live = self.it.objects("ENEMIES")
        return live[k - 1]

    def _snap_floors(self):
        self.floor_handles = set()
        for f in self.it.objects("FLOORS"):
            self.floor_handles.add(f["mesh"])
            if f["sign"]:
                self.floor_handles.add(f["sign"])
        self.floors_marked = False

    def state_line(self):
        it = self.it
        g = it.get_global
        ints = ["PlayerFloor", "KillTimer", "GameStarted", "IsPaused", "PauseTimer", "PauseBool", "GAME_END", "steptimer",
                "breathtimer", "crouchtimer", "IsCrouched", "introtimer", "DeepMusicON", "MUSIC_ON", "EndingSceneMod",
                "DO_ANIMATION"]
        flts = ["BlurTimer", "ZoomTimer", "DropSpeed", "MusicTimer"]
        parts = ["STATE"] + [str(g(n)) for n in ints] + [hx(g(n)) for n in flts]
        enemies = it.objects("ENEMIES")
        parts.append(f"enemies={len(enemies)}")
        for e in enemies:
            parts.append("E:" + ",".join([str(e["obj"]), str(e["collider"]), str(e["soundemitter"]), hx(e["oldx"]),
                                          hx(e["oldz"]), str(e["dorotation"]), hx(e["playerlastx"]),
                                          hx(e["playerlastz"]), str(e["playerlastseen"]), hx(e["speed"]),
                                          hx(e["yspeed"]), hx(e["steptimer"])]))
        parts.append("G:" + ",".join(str(x["obj"]) for x in it.objects("GLIMPSES")))
        parts.append("O:" + ",".join(str(x["mesh"]) for x in it.objects("OBJECTS")))
        acts, timers = it.get_array("FloorActions"), it.get_array("FloorTimer")
        parts.append("floors=%08x" % fnv("".join(f"{i} {acts[i]} {timers[i]};" for i in range(211))))
        return " ".join(parts)

    def map_digests(self):
        """The two digests the CreateMap / CreateGlimpses hooks print: the RNG state after each and a hash of what it made."""
        it = self.it
        acts, timers = it.get_array("FloorActions"), it.get_array("FloorTimer")
        # MapString is left out: the original only ever APPENDS to it (set to "" once at load, game.bb:24), so after a
        # restart it holds both maps' strings; nothing in the solo game reads it (multiplayer sends it), and the port's plan
        # holds one map's string.
        text = "".join(f"act {i} {acts[i]} {timers[i]}\n" for i in range(211))
        return fnv(text)

    def run(self, script_lines):
        it = self.it
        section = "upper"
        glimpse_args = []
        created_map = {"rng": None}
        textures = None

        def before_map(_a):
            self._saved = (self.on, it.rt.next_handle)
            self.on = False

        def after_map(_a, _r):
            self.on, it.rt.next_handle = self._saved
            self.out("CreateMap rng=%d digest=%08x" % (it.rng, self.map_digests()))

        def before_glimpses(_a):
            self._saved_g = (self.on, it.rt.next_handle)
            self.on = False
            glimpse_args.clear()

        def before_glimpse(args):
            nx, ny, nz, texture = args
            glimpse_args.append("%.9g %.9g %.9g %d" % (nx, ny, nz, textures.index(texture)))

        def after_glimpses(_a, _r):
            self.on, it.rt.next_handle = self._saved_g
            self.out("CreateGlimpses rng=%d digest=%08x n=%d" % (it.rng, fnv("".join(x + "\n" for x in glimpse_args)),
                                                                len(glimpse_args)))

        hooked = False
        for raw in script_lines:
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            w = line.split()
            c = w[0]
            if c == "section":
                section = w[1]
                self.reset(section)
                textures = it.get_array("GlimpseTextures")[:4]
                if not hooked:
                    it.hook("CreateMap", before_map, after_map)
                    it.hook("CreateGlimpses", before_glimpses, after_glimpses)
                    it.hook("CreateGlimpse", before_glimpse)
                    hooked = True
                self.on = True
            elif c == "rng":
                it.seed_rnd(int(w[1]))
            elif c == "salt":
                self.salt = int(w[1])
            elif c == "set_int":
                it.set_global(w[1], int(w[2]))
            elif c == "set_flt":
                it.set_global(w[1], from_bits(int(w[2], 16)))
            elif c == "pos":
                self.pos[int(w[1])] = tuple(from_bits(int(x, 16)) for x in w[2:5])
            elif c == "rot":
                self.yaw[int(w[1])], self.roll[int(w[1])] = (from_bits(int(w[2], 16)), from_bits(int(w[3], 16)))
            elif c == "anim":
                self.anim[int(w[1])] = from_bits(int(w[2], 16))
            elif c == "new_glimpse":
                it.call("TestAddGlimpse", int(w[1]))
            elif c == "new_object":
                it.call("TestAddObject", int(w[1]))
            elif c == "premap":
                # set-up: the original CreateMap and CreateGlimpses (so that RestartGame has floors to free), not traced
                saved = self.on
                self.on = False
                it.call("CreateMap", 210)
                it.call("CreateGlimpses")
                self.on = saved
                it.rt.next_handle = self.FIRST_NEW_ID
                # deterministic ids for what the C++ side makes by hand: the glimpse sprites (1000 + k)
                for k, gl in enumerate(it.objects("GLIMPSES")):
                    gl["obj"] = 1000 + k
            elif c == "create_enemy":
                x, y, z = (from_bits(int(v, 16)) for v in w[1:4])
                self.out("CALL CreateEnemy")
                it.call("CreateEnemy", x, y, z, int(w[4]))
            elif c == "speed":
                self._live(int(w[1]))["speed"] = from_bits(int(w[2], 16))
            elif c == "step":
                self._live(int(w[1]))["steptimer"] = from_bits(int(w[2], 16))
            elif c == "field":
                self._live(int(w[1]))[w[2]] = int(w[3])
            elif c == "delete_enemy":
                self.out(f"CALL DeleteEnemy {w[1]}")
                it.call("TestDeleteEnemy", int(w[1]))
            elif c == "update_enemies":
                self.out("CALL UpdateEnemies")
                it.call("UpdateEnemies")
            elif c == "update_glimpses":
                self.out("CALL UpdateGlimpses")
                it.call("UpdateGlimpses")
            elif c == "kill_until_restart":
                self.keyhit_pass = int(w[1])
                self.keyhit_calls = 0
                self.keydown_pass = int(w[2]) if len(w) > 2 else 0
                self.keydown_calls = 0
                self._snap_floors()
                n = 0
                while it.get_global("KillTimer") > 0 and n < 1000:
                    self.out("CALL Kill")
                    try:
                        it.call("Kill")
                    except ProgramEnd:
                        self.out("END")
                        break
                    n += 1
            elif c == "restart":
                self._snap_floors()
                self.out("CALL RestartGame")
                it.call("RestartGame")
            elif c == "teleport":
                self.out(f"CALL TeleportToFloor {w[1]}")
                it.call("TeleportToFloor", int(w[1]))
            elif c == "playstate":
                it.set_global("PlayState", it.get_global("GAME_SERVER") if w[1] == "1" else it.get_global("GAME_SOLO"))
            elif c == "state":
                self.out(self.state_line())
            else:
                raise ValueError("unknown script command: " + line)
        return self.trace


def run_script(lines):
    return Twin().run(lines)


def main():
    text = sys.stdin.read() if len(sys.argv) < 2 else Path(sys.argv[1]).read_text()
    sys.stdout.write("\n".join(run_script(text.splitlines())) + "\n")


if __name__ == "__main__":
    main()
