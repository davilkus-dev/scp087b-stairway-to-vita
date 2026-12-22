#!/usr/bin/env python3
"""Independent twin of M5 step 5.4: the set pieces (the elevators, the transition, the big stairs, the illusions, both
endings) and the "SCP done" screen with the intro.

The BASIC is never copied here. The ORIGINAL text of `UpdateFloors` (game.bb:2885-5339, the whole function: the type of a
Blitz variable is fixed by its FIRST use in the function, so `angle` is a Float because ATTENTION uses `angle#` at 3033, and
that cannot be seen from a copy of one Case), of `CreateEnemy` (2002-2040), `CreateObject` (2121-2126), `Animate2`
(2186-2190), `Distance2` (5341-5346), `TeleportToFloor` (5537-5562) and of the intro (742-801), together with every `Global`,
`Const`, `Dim` and `Type` line of game.bb and the solo part of server.bb, is read at run time from
reference/original/scp087b-ee-v4.1/source/ and executed by tests/bb_interp.py with Blitz3D semantics (x86 evaluation order of
sibling operands, the `For` bound before every pass, non-short-circuit And / Or, Each and Delete, a deleted object equal to
Null). The engine commands are a MODEL WORLD shared with the C++ harness of tests/test_events_54.py (the same one as
tests/hunt_twin.py: positions and yaw as plain 32-bit float state, EntityVisible / EntityInView / ChannelPlaying answered from a
hash of the tick's `salt`), plus MouseDown(1) from the script.

The result is a TRACE: one line per Blitz command that changes something (floats as IEEE bit patterns), per Rand / Rnd call, per
sound and 2D command, plus STATE lines. The C++ side prints the same lines from the real templates of src/game/events/*_loop.h
and src/game/intro_loop.h and the real src/game/update_floors.cpp, and the two traces must be equal.

What the model does not prove: collisions, picks, visibility, the audio and the 2D drawing themselves are the engine's (M4 and
M3, tested there and on the Vita); here they are inputs. The clock of the loops (game/sequence_clock.h) and the overlay are tested
separately.

Script format (shared with the C++ harness; one command per line, floats as 8 hex digits of the IEEE-754 single):
    section <upper|lower|second>   rng <seed>   salt <n>   mouse <0|1>   keyhit <n>   playing <n>
    sound <Name> <id>   sound_arr <Name> <k> <id>   tex <name> <id>      (the ids of the Globals the events read)
    set_int <Global> <n>   set_flt <Global> <bits>   pos <e> <x> <y> <z>   rot <e> <yaw> <roll>
    floor <i> <action> <timer>      (FloorActions(i), FloorTimer(i))
    move_enemy <k> <x> <y> <z>      (the collider of the k-th live enemy, 1-based)
    tick                            (UpdateFloors once; for the C++ side the loops' passes and the resume are part of it)
    intro <0|1> (intro: run the original text of 742-801 with playIntro 0 or 1)   state
"""

import math
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_fixes_1  # noqa: E402
import bb_fixes_2  # noqa: E402
import bb_fixes_3  # noqa: E402
import bb_fixes_5  # noqa: E402
import bb_interp  # noqa: E402
import hunt_twin  # noqa: E402
from bb_interp import Interp, RNG_EFFECT, f32  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
SOURCE_DIR = ROOT / "reference/original/scp087b-ee-v4.1/source"
_vec = bb_interp._vec
bits, from_bits, hx, mix, fnv = hunt_twin.bits, hunt_twin.from_bits, hunt_twin.hx, hunt_twin.mix, hunt_twin.fnv

COLLIDER, CAMERA = 2, 3
FIRST_NEW_ID = 100
MODEL_LOGO = (960, 540)   # ImageWidth / ImageHeight(LogoImg) after ScaleImage (docs/ASSETS.md: the shipped 960 x 540)
MODEL_INTRO = (960, 540)
MODEL_DONE = (640, 480)

# The handles the model gives to what the original keeps in Globals (the C++ harness gets the same through the script).
SOUND_IDS = {
    "StoneSFX": 201, "MusicElevator": 202, "AmbientCaveSFX": 203, "RoarSFX": 204, "TransitionSFX": 205, "WaitSFX": 206,
    "DontlookSFX": 207, "DontlookSFXReverb": 208, "LightSFX": 209, "ColumnmoveSFX": 210, "ChaseSFX": 211, "Crush1SFX": 212,
    "Crush2SFX": 213, "FireOff": 214, "FireOn": 215, "MusicSecondArea": 216, "EscapeSFX": 217, "LastSecondsOfLifeSFX": 218,
    "BellEndingSFX": 219, "LightsOnSFX": 220, "EndingSFX": 221, "RadioEndingSFX": 222, "intro1SFX": 223, "intro2SFX": 224,
    "SoundSFX": 225, "SoundSFXReverb": 226,
}
SOUND_ARRAYS = {"HorrorSFX": (230, 6), "AmbientSFX": (240, 32)}   # base id, length
TEXTURES = {"mental": 301, "tex173": 302, "clothwandertex": 303, "unknownTex": 304, "brickwalltexture": 305,
            "brickwalltexture_a2": 306}
FONT_ID, FONT1_ID, LOGO_ID = 401, 402, 403

# (file, first, last, text the first line must start with): the functions the events call, besides UpdateFloors
FUNCTIONS = (
    ("game.bb", 1870, 1880, "Function min#"),
    ("game.bb", 2002, 2040, "Function CreateEnemy"),
    ("game.bb", 2121, 2126, "Function CreateObject"),
    ("game.bb", 2186, 2190, "Function Animate2("),
    ("game.bb", 5341, 5346, "Function Distance2#"),
    ("game.bb", 5537, 5562, "Function TeleportToFloor(num)"),
    ("game.bb", 2885, 5339, "Function UpdateFloors()"),
)
# The server.bb lines that declare what the solo game uses (the others are multiplayer).
SERVER_LINES = ((4, 6), (25, 27), (29, 29), (32, 32), (40, 40), (49, 49), (56, 56), (58, 58), (79, 80))
# The intro, as main-program statements run on demand (game.bb:742-801)
INTRO_FIRST, INTRO_LAST = 730, 799   # the loads (730-740) and the screen and sequence (743-799)

HARNESS_PRELUDE = ""   # nothing: every Global the events read is an original declaration


def _lines(name):
    lines = bb_fixes_1.apply(name, (SOURCE_DIR / name).read_bytes().decode("cp1252").replace("\r", "").split("\n"))
    lines = bb_fixes_3.apply(name, lines)
    return bb_fixes_2.apply(lines) if name == "game.bb" else lines  # original-plus-repair (D-180, D-181, D-182)


def load_source():
    """The original text this twin runs: every declaration of game.bb and the solo part of server.bb, the functions of
    FUNCTIONS, and the intro. Returns (lines, intro_range) with lines as (file, number, text) for Interp."""
    files = {"game.bb": _lines("game.bb"), "server.bb": _lines("server.bb")}
    out = []
    for first, last in SERVER_LINES:
        out.extend(("server.bb", n, files["server.bb"][n - 1]) for n in range(first, last + 1))
    for n in range(1, 851):
        text = files["game.bb"][n - 1]
        s = text.strip().lower()
        # declarations only; the Global lines that read options.ini or the screen are given by the prelude / the builtins
        if re.match(r"^(global|const|dim)\b", s) or s.startswith("type ") or s.startswith("field ") or s == "end type":
            out.append(("game.bb", n, text))
    for name, first, last, expect in FUNCTIONS:
        lines = files[name]
        if not lines[first - 1].startswith(expect):
            raise RuntimeError(f"{name}:{first} is not '{expect}...' (the original source changed?)")
        out.extend((name, n, lines[n - 1]) for n in range(first, last + 1))
    files["game.bb"] = bb_fixes_5.repair("game.bb", files["game.bb"])   # OB-013 (D-184): original plus repair
    intro_lo = len(out)
    out.extend(("game.bb", n, files["game.bb"][n - 1]) for n in range(INTRO_FIRST, INTRO_LAST + 1))
    intro_hi = len(out)
    for k, text in enumerate(HARNESS_PRELUDE.split("\n"), 1):
        out.append(("<harness>", k, text))
    return out


class ProgramEnd(Exception):
    pass


class EventsTwin(hunt_twin.Twin):
    """The interpreter over the original text, the model world and the trace."""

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
        self.mouse = 0
        self.keyhit_at = 0      # KeyHit(57) answers 1 on this call of the intro's wait loop
        self.keyhit_n = 0
        self.playing_polls = 0  # ChannelPlaying answers 1 for this many polls after PlaySound in the intro
        self.polls_left = {}
        self.source = load_source()
        regs = self._builtins() + self._builtins54()
        self.it = _TracingInterp(self.source, extra_builtins=regs)
        self.it.rt.new_handle()  # handle 0 is Null
        self.options = {}
        self.intro_lines = [(f, n, t) for (f, n, t) in self.source if f == "game.bb" and INTRO_FIRST <= n <= INTRO_LAST]

    # -- the commands that 5.4 adds, or traces differently from 5.2 -----------------------------------------------------
    def _builtins54(self):
        it_new = lambda name=None: self.it.rt.new_handle(name)  # noqa: E731
        out = self.out

        def turn_entity(e, p, y, r, glob=0):
            out(f"TurnEntity {e} {hx(p)} {hx(y)} {hx(r)}")

        def play_sound(s):
            ch = 0
            if s != 0:
                ch = self.next_channel
                self.next_channel += 1
                self.polls_left[ch] = self.playing_polls
            out(f"PlaySound {s} {ch}")
            return ch

        def emit_sound(s, e):
            ch = 0
            if s != 0:
                ch = self.next_channel
                self.next_channel += 1
            out(f"EmitSound {s} {e} {ch}")
            return ch

        def channel_playing(ch):
            if self.intro_mode:
                left = self.polls_left.get(ch, 0)
                if left > 0:
                    self.polls_left[ch] = left - 1
                    return 1
                return 0
            return self.oracle(ch, 0, 4)

        def load_texture(path, flags=1):
            t = it_new(path)
            out(f"LoadTexture {path} {t}")
            return t

        def create_cube(parent=0):
            c = it_new()
            out(f"CreateCube {c}")
            return c

        def key_hit(_key):
            self.keyhit_n += 1
            return 1 if self.keyhit_at and self.keyhit_n == self.keyhit_at else 0

        def set_font(f):
            out("SetFont " + ("pretext" if f == FONT_ID else "hud"))

        def draw_image(img, x, y, frame=0):
            name = self.it.handle_name(img)
            if img == LOGO_ID:
                out(f"DrawLogo {x} {y}")
            elif name and "scpdone" in name:
                out(f"DrawDone {x} {y}")
            elif name and "intro" in name:
                index = int(re.search(r"intro(\d)", name).group(1)) - 1
                out(f"DrawIntroImage {index} {x} {y}")
            else:
                out(f"DrawImage {name} {x} {y}")

        def image_size(img, which):
            name = self.it.handle_name(img)
            if img == LOGO_ID:
                return MODEL_LOGO[which]
            if name and "scpdone" in name:
                return MODEL_DONE[which]
            return MODEL_INTRO[which]

        regs = [
            ("TurnEntity%entity#pitch#yaw#roll%global=0", turn_entity),
            ("EntityFX%entity%fx", lambda e, fx: out(f"EntityFX {e} {fx}")),
            ("CameraRange%camera#near#far", lambda c, n, f: out(f"CameraRange {c} {hx(n)} {hx(f)}")),
            ("CameraFogColor%camera#red#green#blue", lambda c, r, g, b: out(f"CameraFogColor {c} {hx(r)} {hx(g)} {hx(b)}")),
            ("CameraZoom%camera#zoom", lambda c, z: out(f"CameraZoom {c} {hx(z)}")),
            ("ScaleTexture%texture#u_scale#v_scale", lambda t, u, v: out(f"ScaleTexture {t} {hx(u)} {hx(v)}")),
            ("%LoadTexture$file%flags=1", load_texture),
            ("%CreateCube%parent=0", create_cube),
            ("%PlaySound%sound", play_sound),
            ("%EmitSound%sound%entity", emit_sound),
            ("%ChannelPlaying%channel", channel_playing),
            ("LoopSound%sound", lambda s: out(f"LoopSound {s}")),
            ("%MouseDown%button", lambda b: self.mouse if b == 1 else 0),
            ("PutINIValue$file$section$key$value", lambda f, sec, k, v: out(f"PutINIValue {k} {v}")),
            ("Cls", lambda: out("Cls")),
            ("Color%red%green%blue", lambda r, g, b: out(f"Color {r} {g} {b}")),
            ("SetFont%font", set_font),
            ("Text%x%y$text%centre_x=0%centre_y=0", lambda x, y, s, cx=0, cy=0: out(f"Text {x} {y} {s} {cx}")),
            ("DrawImage%image%x%y%frame=0", draw_image),
            ("%ImageWidth%image", lambda i: image_size(i, 0)),
            ("%ImageHeight%image", lambda i: image_size(i, 1)),
            ("Flip%vwait=1", lambda v=1: out("Flip")),
            ("Delay%millisecs", lambda ms: out(f"Delay {ms}")),
            ("%KeyHit%key", key_hit),
            ("#ATan2#floata#floatb", lambda a, b: f32(f32(math.atan2(a, b)) * f32(180.0 / math.pi))),
            ("%GetINIInt$file$section$param", lambda *a: 0),
            ("#GetINIFloat$file$section$param", lambda *a: 0.0),
            ("$GetINIString$file$section$param", lambda *a: ""),
            ("%MilliSecs", lambda: 0),
            ("%CreateTimer%hertz", lambda h: 1),
            ("%Windowed3D", lambda: 0),
            ("%LoadMesh$file%parent=0", lambda name, *a: it_new(name)),
            ("%LoadImage$bmpfile", lambda name: it_new(name)),
            ("ScaleImage%image#x#y", lambda *a: None),
            ("FreeImage%image", lambda *a: None),
            ("%LoadFont$fontname%height=12%bold=0%italic=0%underline=0", lambda name, *a: it_new(name)),
            ("%LoadSound$file", lambda name: {"SFX\\intro1.ogg": SOUND_IDS["intro1SFX"],
                                              "SFX\\intro2.ogg": SOUND_IDS["intro2SFX"]}.get(name) or it_new(name)),
            ("%Load3DSound$file", lambda name: it_new(name)),
        ]
        return regs

    intro_mode = False

    # -- the trace of the base class is reused: it prints PlaySound / EmitSound itself, so those two are replaced above --
    def state_line(self):
        it = self.it
        g = it.get_global
        ints = ["PlayerFloor", "KillTimer", "DO_ANIMATION", "MUSIC_ON", "GAME_END", "CanMove", "AmbientTimer", "MatchTimer",
                "EndingFogLight", "EndingSceneMod", "DeepMusicON", "MusicChannel", "SoundChannel", "SoundChannelReverb",
                "ChaseChannel", "QUIT", "door", "door1", "door2", "btn", "btn1", "btn2", "btn3", "btn4", "btn5", "wall",
                "platform1", "platform2"]
        flts = ["BlurTimer", "MusicTimer", "Stamina", "camshake", "EndingFogRange", "SpeedLimit", "DropSpeed", "ZoomTimer"]
        parts = ["STATE"] + [str(g(n)) for n in ints] + [hx(g(n)) for n in flts]
        area, sector = g("area"), g("sector")
        parts.append("second=%d lower=%d" % (1 if area == "The Second" else 0, 1 if (sector == "Lower" and area != "The Second") else 0))

        live = it.objects("ENEMIES")

        def enemy_var(name):
            v = g(name)
            return str(v["collider"]) if v and any(v is o for o in live) else "0"   # a deleted object reads as Null

        parts.append("vars=" + ",".join(enemy_var(n) for n in ("CurrEnemy", "EnemyMental", "EnemyRedmist", "EnemyClothwander",
                                                                   "EnemyClothwander2", "EnemyClothwander3",
                                                                   "EnemyClothwander4")))
        enemies = it.objects("ENEMIES")
        parts.append(f"enemies={len(enemies)}")
        for e in enemies:
            parts.append("E:" + ",".join([str(e["obj"]), str(e["collider"]), str(e["soundemitter"]), hx(e["oldx"]),
                                          hx(e["oldz"]), str(e["dorotation"]), hx(e["playerlastx"]), hx(e["playerlastz"]),
                                          str(e["playerlastseen"]), hx(e["speed"]), hx(e["yspeed"]), hx(e["steptimer"])]))
        parts.append("O:" + ",".join(str(x["mesh"]) for x in it.objects("OBJECTS")))
        acts, timers = it.get_array("FloorActions"), it.get_array("FloorTimer")
        parts.append("floors=%08x" % fnv("".join(f"{i} {acts[i]} {timers[i]};" for i in range(211))))
        return " ".join(parts)

    # -- scripts -------------------------------------------------------------------------------------------------------
    def reset54(self, section):
        it = self.it
        it.reset()
        self.trace = []
        self.on = False
        self.pos, self.yaw, self.roll, self.anim = {}, {}, {}, {}
        self.next_channel = 1
        self.salt = 0
        self.mouse = 0
        self.keyhit_at = self.keyhit_n = 0
        self.playing_polls = 0
        self.polls_left = {}
        self.intro_mode = False
        self.floor_handles = set()
        self.floors_marked = False
        area, sector = hunt_twin.SECTIONS[section]
        it.run_main(lambda f, n: f != "<harness>" and not (f == "game.bb" and INTRO_FIRST <= n <= INTRO_LAST))
        it.set_global("PlayState", it.get_global("GAME_SOLO"))
        it.set_global("area", area)
        it.set_global("sector", sector)
        it.set_global("Brightness", 80)
        it.set_global("collider", COLLIDER)
        it.set_global("camera", CAMERA)
        it.set_global("font", FONT_ID)
        it.set_global("font1", FONT1_ID)
        it.set_global("LogoImg", LOGO_ID)
        for name, v in SOUND_IDS.items():
            if name not in ("intro1SFX", "intro2SFX"):   # main-program locals of the intro (732-733): LoadSound gives them
                it.set_global(name, v)
        for name, (base, n) in SOUND_ARRAYS.items():
            arr = it.get_array(name)
            for k in range(min(n, len(arr))):
                arr[k] = base + k
        for name, v in TEXTURES.items():
            it.set_global(name, v)
        it.set_global("MusicChannel", 11)
        it.set_global("SoundChannel", 12)
        it.set_global("ChaseChannel", 13)
        it.set_global("SoundChannelReverb", 14)
        it.rt.next_handle = FIRST_NEW_ID
        self.on = True

    def live(self, k):
        return self.it.objects("ENEMIES")[k - 1]

    def exec_line(self, line):
        """One script command. Returns nothing; the trace grows."""
        it = self.it
        w = line.split()
        c = w[0]
        if c == "section":
            self.reset54(w[1])
        elif c == "rng":
            it.seed_rnd(int(w[1]))
        elif c == "salt":
            self.salt = int(w[1])
        elif c == "mouse":
            self.mouse = int(w[1])
        elif c == "keyhit":
            self.keyhit_at = int(w[1])
            self.keyhit_n = 0
        elif c == "playing":
            self.playing_polls = int(w[1])
        elif c in ("sound", "tex"):
            pass  # already the model's ids (SOUND_IDS, TEXTURES): the script lines tell the C++ side
        elif c == "sound_arr":
            pass
        elif c == "set_int":
            it.set_global(w[1], int(w[2]))
        elif c == "set_flt":
            it.set_global(w[1], from_bits(int(w[2], 16)))
        elif c == "pos":
            self.pos[int(w[1])] = tuple(from_bits(int(x, 16)) for x in w[2:5])
        elif c == "rot":
            self.yaw[int(w[1])], self.roll[int(w[1])] = (from_bits(int(w[2], 16)), from_bits(int(w[3], 16)))
        elif c == "floor":
            it.get_array("FloorActions")[int(w[1])] = int(w[2])
            it.get_array("FloorTimer")[int(w[1])] = int(w[3])
        elif c == "move_enemy":
            self.pos[self.live(int(w[1]))["collider"]] = tuple(from_bits(int(x, 16)) for x in w[2:5])
        elif c == "tick":
            self.out("CALL UpdateFloors")
            it.call("UpdateFloors")
        elif c == "state":
            self.out(self.state_line())
        elif c == "intro":
            self.run_intro(int(w[1]))
        else:
            raise ValueError("unknown script command: " + line)

    def run(self, script_lines):
        for raw in script_lines:
            line = raw.strip()
            if line and not line.startswith("#"):
                self.exec_line(line)
        return self.trace

    # -- the intro: the original's statements 743-799, with playIntro choosing the condition of 761 --------------------
    def run_intro(self, play_intro):
        it = self.it
        self.intro_mode = True
        self.keyhit_n = 0
        it.set_global("skipintro", 0 if play_intro else 1)
        it.run_main(lambda f, n: f == "game.bb" and INTRO_FIRST <= n <= INTRO_LAST)
        self.intro_mode = False


class _TracingInterp(Interp):
    """Interp that remembers the local variables each function ended up with (a guard against a Global that the source
    assembly forgot: an undeclared name is silently a new local)."""

    def _compile_func(self, node):
        _k, vi, name, _tag, params, body = node
        fd = self.funcs[name]
        sc = bb_interp.Scope(1, fd.ret, name)
        for p in fd.params:
            sc.add_local(p.name, p.ty)
        fd.body = self.block(body, sc)
        fd.tmpl = sc.defaults[:]
        if not hasattr(self, "locals_of"):
            self.locals_of = {}
        self.locals_of[name] = {n: d[2].name if hasattr(d[2], "name") else str(d[2]) for n, d in sc.locals.items()}


def to_int(x):
    return bb_interp.to_int(x)


def player_floor_at(y):
    """game.bb:827 / 1032: PlayerFloor = (-EntityY(collider)-0.3)/2+0.1, an Int (nearest even)."""
    return to_int(f32(f32(f32(f32(-y) - f32(0.3)) / f32(2.0)) + f32(0.1)))


def fb(x):
    return "%08x" % bits(f32(x))


class Driver:
    """Runs a scenario: every line goes to the twin as it is made, and a scenario can read the twin's state to decide the next
    one (where a button is, which enemy exists). The lines are the script the C++ harness replays; the traces must be equal."""

    def __init__(self, section="upper", seed=1):
        self.twin = EventsTwin()
        self.lines = []
        self.salt = 0
        self.emit(f"section {section}")
        self.emit(f"rng {seed}")
        for name, v in SOUND_IDS.items():
            self.lines.append(f"sound {name} {v}")
        for name, (base, n) in SOUND_ARRAYS.items():
            for k in range(n):
                self.lines.append(f"sound_arr {name} {k} {base + k}")
        for name, v in TEXTURES.items():
            self.lines.append(f"tex {name} {v}")
        self.rng_py = None

    def emit(self, line):
        self.lines.append(line)
        self.twin.exec_line(line)

    def g(self, name):
        return self.twin.it.get_global(name)

    def place(self, x, y, z, camera_height=0.58):
        self.emit(f"pos {COLLIDER} {fb(x)} {fb(y)} {fb(z)}")
        self.emit(f"pos {CAMERA} {fb(x)} {fb(y + camera_height)} {fb(z)}")
        self.emit(f"set_int PlayerFloor {player_floor_at(f32(y))}")

    def place_near(self, entity, dx=0.2, dz=0.0, dy=0.0):
        x, y, z = self.twin.pos[entity]
        self.place(f32(x + dx), f32(y + dy), f32(z + dz))

    def set_floor(self, i, action, timer):
        self.emit(f"floor {i} {action} {timer}")

    def refloor(self):
        """What the main loop does every tick before UpdateFloors (game.bb:827, 1032): PlayerFloor from the collider's y."""
        pf = player_floor_at(self.twin.pos[COLLIDER][1])
        if pf != self.g("PlayerFloor"):
            self.emit(f"set_int PlayerFloor {pf}")

    MAX_TICKS = 12000   # a scenario that never ends is a bug of the scenario: stop it

    def tick(self, salt=None, state_every=0):
        self.n_ticks = getattr(self, "n_ticks", 0) + 1
        if self.n_ticks > self.MAX_TICKS:
            raise RuntimeError("scenario did not end within %d ticks (FloorTimers %s)" % (
                self.MAX_TICKS, [(i, self.timer(i)) for i in range(211) if self.timer(i)]))
        self.salt = (self.salt * 1103515245 + 12345 + 1) & 0x3FFFFFFF if salt is None else salt
        self.emit(f"salt {self.salt}")
        self.emit("tick")
        if state_every and self.twin.trace.count("CALL UpdateFloors") % state_every == 0:
            self.emit("state")

    def ticks(self, n, state_every=50):
        for _ in range(n):
            self.tick(state_every=state_every)

    def timer(self, i):
        return self.twin.it.get_array("FloorTimer")[i]

    def finish(self):
        self.emit("state")
        return self.lines, self.twin.trace


def main():
    d = Driver()
    d.set_floor(92, 45, 1)
    d.emit("set_int PlayerFloor 92")
    d.ticks(3)
    sys.stdout.write("\n".join(d.twin.trace) + "\n")


if __name__ == "__main__":
    main()
